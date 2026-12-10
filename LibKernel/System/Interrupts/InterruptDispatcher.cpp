#include <System/Interrupts/InterruptDispatcher.h>
#include <System/Interrupts/InterruptArchitecture.h>
#include <System/Interrupts/KernelPanic.h>
#include <System/Processes/SyscallDispatcher.h>
#include <System/Processes/ThreadManager.h>
#include <System/Synchronization/IrqSpinLock.h>
#include <System/Synchronization/Preemption.h>
#if defined(KERNEL_ARCH_ARM64)
#include <System/Interrupts/TrapFrameARM64.h>
#include <System/IO/KernelSerial.h>
extern "C" [[noreturn]] void CDECL CpuHaltForever();
extern "C" UINT64 Arm64ExceptionDiagnosticExpectedStackPointer;
extern "C" UINT64 Arm64ExceptionDiagnosticExpectedDaif;
extern "C" UINT64 Arm64ExceptionDiagnosticDispatchPassed;
extern "C" const UINT64 Arm64ExceptionDiagnosticVectorState[64];
#endif

namespace
{
	struct HandlerEntry
	{
		Kernel::System::Interrupts::InterruptHandler Handler = nullptr;
		VOID_PTR Context = nullptr;
		UINTN ActiveInvocations = 0;
		BOOLEAN Removing = FALSE;
	};

	HandlerEntry Handlers[Kernel::System::Interrupts::InterruptDispatcher::VectorCount]{};
	BOOLEAN IsInitialized = FALSE;
	Kernel::System::Synchronization::SpinLock HandlerLock;

	using HandlerLockGuard = Kernel::System::Synchronization::ScopedIrqSpinLock;
}

namespace Kernel::System::Interrupts
{
	using namespace Kernel::System::Synchronization;

#if defined(KERNEL_ARCH_ARM64)
	BOOLEAN ValidateArm64DiagnosticFrame(const TrapFrameARM64& frame)
	{
		if (frame.StackPointer != Arm64ExceptionDiagnosticExpectedStackPointer ||
			frame.FloatingPointControl != 0x01000000 || frame.FloatingPointStatus != 0x08000000 ||
			(frame.SavedProgramStatus & 0xF00003DF) !=
				(0x60000005 | (Arm64ExceptionDiagnosticExpectedDaif & 0x3C0)))
			return FALSE;
		for (UINTN index = 0; index < 31; ++index)
			if (frame.X[index] != 0x500 + index)
				return FALSE;
		for (UINTN index = 0; index < 64; ++index)
			if (frame.VectorState[index] != Arm64ExceptionDiagnosticVectorState[index])
				return FALSE;
		return TRUE;
	}
#endif

	InterruptStatus InterruptDispatcher::Initialize()
	{
		if (IsInitialized) return InterruptStatus::AlreadyInitialized;
		for (UINTN vector = 0; vector < VectorCount; ++vector)
			Handlers[vector] = {};
		IsInitialized = TRUE;
		return InterruptStatus::Success;
	}

	InterruptStatus InterruptDispatcher::RegisterHandler(UINTN vector, InterruptHandler handler, VOID_PTR context)
	{
		if (!IsInitialized) return InterruptStatus::NotInitialized;
		if (vector >= VectorCount || handler == nullptr) return InterruptStatus::InvalidParameters;
#if defined(KERNEL_ARCH_X64)
		if (vector == Kernel::System::Processes::SyscallInterruptVector)
			return InterruptStatus::ReservedVector;
#endif

		HandlerLockGuard lock(HandlerLock);
		if (!lock.Acquired()) return InterruptStatus::UnsupportedArchitecture;
		if (Handlers[vector].Handler != nullptr || Handlers[vector].Removing)
			return InterruptStatus::HandlerAlreadyRegistered;
		Handlers[vector] = { handler, context, 0, FALSE };
		return InterruptStatus::Success;
	}

	InterruptStatus InterruptDispatcher::UnregisterHandler(UINTN vector)
	{
		if (!IsInitialized) return InterruptStatus::NotInitialized;
		if (vector >= VectorCount) return InterruptStatus::InvalidParameters;
#if defined(KERNEL_ARCH_X64)
		if (vector == Kernel::System::Processes::SyscallInterruptVector)
			return InterruptStatus::ReservedVector;
#endif
		{
			HandlerLockGuard lock(HandlerLock);
			if (!lock.Acquired()) return InterruptStatus::UnsupportedArchitecture;
			HandlerEntry& entry = Handlers[vector];
			if (entry.Removing)
				return InterruptStatus::HandlerRemovalInProgress;
			if (entry.Handler == nullptr)
				return InterruptStatus::HandlerNotRegistered;
			entry.Handler = nullptr;
			entry.Removing = TRUE;
		}

		for (;;)
		{
			HandlerLockGuard lock(HandlerLock);
			if (!lock.Acquired()) return InterruptStatus::UnsupportedArchitecture;
			HandlerEntry& entry = Handlers[vector];
			if (entry.ActiveInvocations == 0)
			{
				entry = {};
				return InterruptStatus::Success;
			}
		}
	}

	InterruptStatus InterruptDispatcher::Dispatch(UINTN vector, VOID_PTR interruptFrame)
	{
		if (!IsInitialized) return InterruptStatus::NotInitialized;
		if (vector >= VectorCount) return InterruptStatus::InvalidParameters;
		HandlerEntry entry{};
		{
			HandlerLockGuard lock(HandlerLock);
			if (!lock.Acquired()) return InterruptStatus::UnsupportedArchitecture;
			HandlerEntry& registered = Handlers[vector];
			if (registered.Handler == nullptr)
				return InterruptStatus::NoHandler;
			++registered.ActiveInvocations;
			entry = registered;
		}

		const BOOLEAN isHardwareInterrupt = vector >= 32 && vector < 0xFF
#if defined(KERNEL_ARCH_X64)
			&& vector != Kernel::System::Processes::SyscallInterruptVector
#endif
			;
		if (isHardwareInterrupt)
		{
			Kernel::System::Synchronization::Preemption::InterruptScope interruptScope;
			entry.Handler(vector, interruptFrame, entry.Context);
		}
		else
			entry.Handler(vector, interruptFrame, entry.Context);
		{
			HandlerLockGuard lock(HandlerLock);
			if (!lock.Acquired()) return InterruptStatus::UnsupportedArchitecture;
			--Handlers[vector].ActiveInvocations;
		}
		return InterruptStatus::Success;
	}
}

extern "C" Kernel::System::Interrupts::InterruptStatus CDECL KernelInterruptDispatch(
	UINTN vector,
	VOID_PTR interruptFrame)
{
	if (vector < 32)
	{
#if defined(KERNEL_ARCH_X64)
		Kernel::System::Interrupts::PanicException(
			*static_cast<const Kernel::System::Interrupts::TrapFrameX64*>(interruptFrame));
#endif
	}

	const auto status = Kernel::System::Interrupts::InterruptDispatcher::Dispatch(vector, interruptFrame);
	if (vector >= 32 && vector < 0xFF
#if defined(KERNEL_ARCH_X64)
		&& vector != Kernel::System::Processes::SyscallInterruptVector
#endif
		)
		Kernel::System::Interrupts::InterruptArchitecture::AcknowledgeInterrupt();
#if defined(KERNEL_ARCH_X64)
	if (status != Kernel::System::Interrupts::InterruptStatus::Success)
		Kernel::System::Interrupts::PanicUnhandledInterrupt(vector);
	if (vector == Kernel::System::Interrupts::LocalTimerInterruptVector)
		Kernel::System::Processes::ThreadManager::ScheduleFromInterrupt(interruptFrame);
#endif
	return status;
}

#if defined(KERNEL_ARCH_ARM64)
namespace
{
	void WriteArm64PanicText(const CHAR* text)
	{
		while (*text != '\0')
		{
			const CHAR8 value = static_cast<CHAR8>(*text++);
			Kernel::System::KernelSerial::Write(&value, 1);
		}
	}

	void WriteArm64PanicHex(UINT64 value)
	{
		static constexpr CHAR Digits[] = "0123456789ABCDEF";
		for (INT32 shift = 60; shift >= 0; shift -= 4)
		{
			const CHAR8 digit = static_cast<CHAR8>(Digits[(value >> shift) & 0xF]);
			Kernel::System::KernelSerial::Write(&digit, 1);
		}
	}

	[[noreturn]] void PanicArm64Exception(const Kernel::System::Interrupts::TrapFrameARM64& frame)
	{
		WriteArm64PanicText("\r\nMYOS ARM64 EXCEPTION vector=0x");
		WriteArm64PanicHex(frame.ExceptionVector);
		WriteArm64PanicText(" ESR=0x");
		WriteArm64PanicHex(frame.ExceptionSyndrome);
		WriteArm64PanicText(" ELR=0x");
		WriteArm64PanicHex(frame.ExceptionLinkRegister);
		WriteArm64PanicText(" FAR=0x");
		WriteArm64PanicHex(frame.FaultAddress);
		WriteArm64PanicText(" SPSR=0x");
		WriteArm64PanicHex(frame.SavedProgramStatus);
		WriteArm64PanicText(" SP=0x");
		WriteArm64PanicHex(frame.StackPointer);
		WriteArm64PanicText("\r\n");
		CpuHaltForever();
	}

	[[noreturn]] void PanicUnhandledArm64Interrupt(UINT64 interruptId)
	{
		WriteArm64PanicText("\r\nMYOS ARM64 UNHANDLED GIC INTERRUPT id=0x");
		WriteArm64PanicHex(interruptId);
		WriteArm64PanicText("\r\n");
		CpuHaltForever();
	}
}

extern "C" void CDECL KernelArm64ExceptionDispatch(
	Kernel::System::Interrupts::TrapFrameARM64* frame)
{
	using namespace Kernel::System::Interrupts;
	if (frame == nullptr)
		CpuHaltForever();

	if (frame->ExceptionVector == 1 || frame->ExceptionVector == 5 ||
		frame->ExceptionVector == 9)
	{
		UINT32 interruptId = 0;
		UINT32 acknowledgeToken = 0;
		if (InterruptArchitecture::ReadPendingInterrupt(&interruptId, &acknowledgeToken) !=
			InterruptArchitectureStatus::Success)
			PanicUnhandledArm64Interrupt(0xFFFFFFFF);
		if (interruptId >= 1020)
			return;

		const UINTN dispatchVector = interruptId == 27
			? LocalTimerInterruptVector
			: static_cast<UINTN>(interruptId);
		const InterruptStatus status = InterruptDispatcher::Dispatch(dispatchVector, frame);
		InterruptArchitecture::AcknowledgeInterrupt(interruptId, acknowledgeToken);
		if (status != InterruptStatus::Success)
			PanicUnhandledArm64Interrupt(interruptId);
		if (dispatchVector == LocalTimerInterruptVector)
			Kernel::System::Processes::ThreadManager::ScheduleFromInterrupt(frame);
		return;
	}

	if (frame->ExceptionVector == 4 &&
		((frame->ExceptionSyndrome >> 26) & 0x3F) == 0x15 &&
		(frame->ExceptionSyndrome & 0xFFFF) == 0x51 &&
		Kernel::System::Interrupts::ValidateArm64DiagnosticFrame(*frame))
	{
			Arm64ExceptionDiagnosticDispatchPassed = 1;
		return;
	}

	PanicArm64Exception(*frame);
}
#endif
