#include <System/Interrupts/InterruptDispatcher.h>
#include <System/Interrupts/InterruptArchitecture.h>
#include <System/Interrupts/KernelPanic.h>
#include <System/Processes/SyscallDispatcher.h>
#include <System/Processes/ThreadManager.h>
#include <System/Synchronization/IrqSpinLock.h>
#include <System/Synchronization/Preemption.h>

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
	VOID_PTR interruptFrame
#if defined(KERNEL_ARCH_X64)
	, VOID_PTR extendedState
#endif
	)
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
	if (vector == Kernel::System::Interrupts::LocalTimerInterruptVector)
		Kernel::System::Processes::ThreadManager::ScheduleFromInterrupt(interruptFrame,
			extendedState);
#endif
	return status;
}
