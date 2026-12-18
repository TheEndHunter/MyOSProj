#include <System/Interrupts/InterruptDispatcher.h>
#include <System/Interrupts/InterruptArchitecture.h>
#include <System/Interrupts/ExceptionDispatcher.h>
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
#if defined(KERNEL_ARCH_X64)
extern "C" UINT64 CDECL ReadControlRegister2();
#endif

namespace
{
	struct HandlerEntry
	{
		Kernel::System::Interrupts::InterruptHandler Handler = nullptr;
		VOID_PTR Context = nullptr;
		Kernel::System::Interrupts::InterruptSourceDescriptor Source{};
		BOOLEAN HasSource = FALSE;
		UINTN ActiveInvocations = 0;
		BOOLEAN Removing = FALSE;
		BOOLEAN RemovalClaimed = FALSE;
	};

	void ResetHandlerEntry(HandlerEntry& entry)
	{
		entry.Handler = nullptr;
		entry.Context = nullptr;
		entry.Source.Controller = Kernel::System::Interrupts::InterruptControllerType::Unknown;
		entry.Source.HardwareId = 0;
		entry.Source.Vector = 0;
		entry.Source.Trigger = Kernel::System::Interrupts::InterruptTriggerMode::Edge;
		entry.Source.Polarity = Kernel::System::Interrupts::InterruptPolarity::ActiveHigh;
		entry.Source.Maskable = FALSE;
		entry.Source.AffinityMask = 0;
		entry.Source.DeviceOwner = 0;
		entry.Source.Delivery = Kernel::System::Interrupts::InterruptDeliveryType::LegacyVector;
		entry.Source.PrepareCompletion = nullptr;
		entry.Source.CompletionContext = nullptr;
		entry.HasSource = FALSE;
		entry.ActiveInvocations = 0;
		entry.Removing = FALSE;
		entry.RemovalClaimed = FALSE;
	}

	HandlerEntry Handlers[Kernel::System::Interrupts::InterruptDispatcher::VectorCount]{};
	BOOLEAN IsInitialized = FALSE;
	Kernel::System::Synchronization::SpinLock HandlerLock;
	UINT64 UnhandledHardwareInterruptCount = 0;

	using HandlerLockGuard = Kernel::System::Synchronization::ScopedIrqSpinLock;

	BOOLEAN IsReservedVector(UINTN vector)
	{
#if defined(KERNEL_ARCH_X64)
		return vector < 32 ||
			vector == Kernel::System::Interrupts::LocalTimerInterruptVector ||
			vector == Kernel::System::Processes::SyscallInterruptVector || vector == 0xFF;
#elif defined(KERNEL_ARCH_ARM64)
		return vector < Kernel::System::Interrupts::InterruptDispatcher::VectorCount &&
			Kernel::System::Interrupts::InterruptArchitecture::IsLocalTimerInterrupt(
				static_cast<UINT32>(vector));
#else
		static_cast<void>(vector);
		return FALSE;
#endif
	}

	Kernel::System::Interrupts::InterruptArchitectureStatus MaskInterruptSourceOperation(
		UINT32 hardwareId, VOID_PTR)
	{
		return Kernel::System::Interrupts::InterruptArchitecture::MaskInterruptSource(hardwareId);
	}

	Kernel::System::Interrupts::InterruptArchitectureStatus CompleteInterruptOperation(
		UINT32 hardwareId, UINT32 acknowledgeToken, VOID_PTR)
	{
		Kernel::System::Interrupts::InterruptArchitecture::AcknowledgeInterrupt(
			hardwareId, acknowledgeToken);
		return Kernel::System::Interrupts::InterruptArchitectureStatus::Success;
	}

	Kernel::System::Interrupts::InterruptArchitectureStatus UnmaskInterruptSourceOperation(
		UINT32 hardwareId, VOID_PTR)
	{
		return Kernel::System::Interrupts::InterruptArchitecture::UnmaskInterruptSource(hardwareId);
	}

	Kernel::System::Interrupts::InterruptArchitectureStatus ConfigureInterruptSourceOperation(
		const Kernel::System::Interrupts::InterruptSourceDescriptor& source, VOID_PTR)
	{
		return Kernel::System::Interrupts::InterruptArchitecture::ConfigureInterruptSource(source);
	}

	Kernel::System::Interrupts::InterruptArchitectureStatus AcknowledgeInterruptOperation(
		UINT32* hardwareId, UINT32* acknowledgeToken, VOID_PTR)
	{
		return Kernel::System::Interrupts::InterruptArchitecture::ReadPendingInterrupt(
			hardwareId, acknowledgeToken);
	}

	Kernel::System::Interrupts::InterruptArchitectureStatus QueryInterruptSourceOperation(
		UINT32 hardwareId, BOOLEAN* enabled, VOID_PTR)
	{
		return Kernel::System::Interrupts::InterruptArchitecture::QueryInterruptSource(hardwareId, enabled);
	}

	const Kernel::System::Interrupts::InterruptControllerOperations NativeControllerOperations =
	{
		&MaskInterruptSourceOperation,
		&UnmaskInterruptSourceOperation,
		&ConfigureInterruptSourceOperation,
		&AcknowledgeInterruptOperation,
		&CompleteInterruptOperation,
		&QueryInterruptSourceOperation,
		nullptr
	};

	class SourceDispatchLease
	{
		UINTN Vector = 0;
		BOOLEAN IsHeld = FALSE;

	public:
		SourceDispatchLease() = default;
		SourceDispatchLease(const SourceDispatchLease&) = delete;
		SourceDispatchLease& operator=(const SourceDispatchLease&) = delete;

		Kernel::System::Interrupts::InterruptStatus Acquire(UINTN vector,
			Kernel::System::Interrupts::InterruptSourceDescriptor* source)
		{
			if (IsHeld)
				return Kernel::System::Interrupts::InterruptStatus::InvalidParameters;
			const auto status = Kernel::System::Interrupts::InterruptDispatcher::
				AcquireSourceForDispatch(vector, source);
			if (status == Kernel::System::Interrupts::InterruptStatus::Success)
			{
				Vector = vector;
				IsHeld = TRUE;
			}
			return status;
		}

		~SourceDispatchLease()
		{
			if (IsHeld && Kernel::System::Interrupts::InterruptDispatcher::
				ReleaseSourceForDispatch(Vector) !=
					Kernel::System::Interrupts::InterruptStatus::Success)
			{
#if defined(KERNEL_ARCH_ARM64)
				CpuHaltForever();
#elif defined(KERNEL_ARCH_X64)
				Kernel::System::Interrupts::PanicUnhandledInterrupt(Vector);
#endif
			}
		}
	};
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
			ResetHandlerEntry(Handlers[vector]);
		UnhandledHardwareInterruptCount = 0;
		IsInitialized = TRUE;
		return InterruptStatus::Success;
	}

	InterruptStatus InterruptDispatcher::RegisterHandler(UINTN vector, InterruptHandler handler, VOID_PTR context)
	{
		if (!IsInitialized) return InterruptStatus::NotInitialized;
		if (vector >= VectorCount || handler == nullptr) return InterruptStatus::InvalidParameters;
		if (!Preemption::CanAllocate()) return InterruptStatus::InvalidExecutionContext;
		if (IsReservedVector(vector))
			return InterruptStatus::ReservedVector;

		HandlerLockGuard lock(HandlerLock);
		if (!lock.Acquired()) return InterruptStatus::UnsupportedArchitecture;
		if (Handlers[vector].Handler != nullptr || Handlers[vector].Removing)
			return InterruptStatus::HandlerAlreadyRegistered;
		HandlerEntry& entry = Handlers[vector];
		ResetHandlerEntry(entry);
		entry.Handler = handler;
		entry.Context = context;
		entry.Source.Controller = InterruptArchitecture::GetControllerType();
		entry.Source.HardwareId = static_cast<UINT32>(vector);
		entry.Source.Vector = static_cast<UINT8>(vector);
		entry.Source.Maskable = TRUE;
		entry.Source.AffinityMask = 1;
		entry.HasSource = TRUE;
		return InterruptStatus::Success;
	}

	InterruptStatus InterruptDispatcher::RegisterSourceHandler(InterruptSourceDescriptor* source,
		InterruptHandler handler, VOID_PTR context)
	{
		if (!IsInitialized) return InterruptStatus::NotInitialized;
		if (source == nullptr || handler == nullptr ||
			source->AffinityMask == 0 || !source->Maskable ||
			source->Controller != InterruptArchitecture::GetControllerType() ||
			(source->Trigger != InterruptTriggerMode::Edge &&
				source->Trigger != InterruptTriggerMode::Level) ||
			(source->Polarity != InterruptPolarity::ActiveHigh &&
				source->Polarity != InterruptPolarity::ActiveLow) ||
			(source->Trigger == InterruptTriggerMode::Level && source->PrepareCompletion == nullptr))
			return InterruptStatus::InvalidParameters;
		if (source->Delivery == InterruptDeliveryType::IoApicGsi)
		{
#if defined(KERNEL_ARCH_X64)
			if (source->Controller != InterruptControllerType::XApic &&
				source->Controller != InterruptControllerType::X2Apic)
				return InterruptStatus::InvalidParameters;
			if (source->AffinityMask != 1)
				return InterruptStatus::UnsupportedArchitecture;
			const auto supportStatus = InterruptArchitecture::IsInterruptSourceSupported(
				source->HardwareId);
			if (supportStatus != InterruptArchitectureStatus::Success)
				return supportStatus == InterruptArchitectureStatus::InvalidParameters
					? InterruptStatus::InvalidParameters : InterruptStatus::UnsupportedArchitecture;
#else
			return InterruptStatus::UnsupportedArchitecture;
#endif
		}
		else if (source->Delivery == InterruptDeliveryType::GicSpi)
		{
#if defined(KERNEL_ARCH_ARM64)
			if (source->Controller != InterruptControllerType::ArmGicV2 &&
				source->Controller != InterruptControllerType::ArmGicV3)
				return InterruptStatus::InvalidParameters;
			if (source->HardwareId < 32 || source->HardwareId >= 1020 ||
				source->Polarity != InterruptPolarity::ActiveHigh)
				return InterruptStatus::InvalidParameters;
			if (source->AffinityMask != 1)
				return InterruptStatus::UnsupportedArchitecture;
			const auto supportStatus = InterruptArchitecture::IsInterruptSourceSupported(
				source->HardwareId);
			if (supportStatus != InterruptArchitectureStatus::Success)
				return supportStatus == InterruptArchitectureStatus::InvalidParameters
					? InterruptStatus::InvalidParameters : InterruptStatus::UnsupportedArchitecture;
#else
			return InterruptStatus::UnsupportedArchitecture;
#endif
		}
		else if (source->Delivery == InterruptDeliveryType::GicSgi)
		{
#if defined(KERNEL_ARCH_ARM64)
			if (source->HardwareId >= 16 || source->Trigger != InterruptTriggerMode::Edge ||
				source->Polarity != InterruptPolarity::ActiveHigh || source->AffinityMask != 1)
				return InterruptStatus::InvalidParameters;
#else
			return InterruptStatus::UnsupportedArchitecture;
#endif
		}
		else if (source->Delivery == InterruptDeliveryType::GicPpi)
		{
#if defined(KERNEL_ARCH_ARM64)
			if (source->HardwareId < 16 || source->HardwareId >= 32 ||
				InterruptArchitecture::IsLocalTimerInterrupt(source->HardwareId))
				return InterruptStatus::InvalidParameters;
#else
			return InterruptStatus::UnsupportedArchitecture;
#endif
		}
		else if (source->Delivery == InterruptDeliveryType::Msi)
		{
#if defined(KERNEL_ARCH_X64)
			if ((source->Controller != InterruptControllerType::XApic &&
				source->Controller != InterruptControllerType::X2Apic) || source->AffinityMask != 1)
				return InterruptStatus::UnsupportedArchitecture;
#endif
		}
		if (!Preemption::CanAllocate()) return InterruptStatus::InvalidExecutionContext;

		HandlerLockGuard lock(HandlerLock);
		if (!lock.Acquired()) return InterruptStatus::UnsupportedArchitecture;
		for (const auto& entry : Handlers)
			if (entry.HasSource && entry.Source.Controller == source->Controller &&
				entry.Source.HardwareId == source->HardwareId)
				return InterruptStatus::SourceAlreadyRegistered;

		for (INT32 candidate = 47; candidate >= 32; --candidate)
		{
			const UINTN vector = static_cast<UINTN>(candidate);
			if (Handlers[vector].Handler != nullptr || Handlers[vector].Removing || IsReservedVector(vector))
				continue;
			source->Vector = static_cast<UINT8>(vector);
			HandlerEntry& entry = Handlers[vector];
			ResetHandlerEntry(entry);
			entry.Handler = handler;
			entry.Context = context;
			entry.Source.Controller = source->Controller;
			entry.Source.HardwareId = source->HardwareId;
			entry.Source.Vector = source->Vector;
			entry.Source.Trigger = source->Trigger;
			entry.Source.Polarity = source->Polarity;
			entry.Source.Maskable = source->Maskable;
			entry.Source.AffinityMask = source->AffinityMask;
			entry.Source.DeviceOwner = source->DeviceOwner;
			entry.Source.Delivery = source->Delivery;
			entry.Source.PrepareCompletion = source->PrepareCompletion;
			entry.Source.CompletionContext = source->CompletionContext;
			entry.HasSource = TRUE;
			return InterruptStatus::Success;
		}
		return InterruptStatus::NoVectorAvailable;
	}

	InterruptStatus InterruptDispatcher::UnregisterHandler(UINTN vector)
	{
		if (!IsInitialized) return InterruptStatus::NotInitialized;
		if (vector >= VectorCount) return InterruptStatus::InvalidParameters;
		if (!Preemption::CanBlock()) return InterruptStatus::InvalidExecutionContext;
		if (IsReservedVector(vector))
			return InterruptStatus::ReservedVector;
		constexpr UINTN SourceQuiescencePollLimit = 1000000;
		InterruptSourceDescriptor sourceToQuiesce{};
		InterruptHandler registeredHandler = nullptr;
		VOID_PTR registeredContext = nullptr;
		BOOLEAN hasSource = FALSE;
		BOOLEAN requiresQuiescence = FALSE;
		{
			HandlerLockGuard lock(HandlerLock);
			if (!lock.Acquired()) return InterruptStatus::UnsupportedArchitecture;
			HandlerEntry& entry = Handlers[vector];
			if (entry.Removing || entry.RemovalClaimed)
				return InterruptStatus::HandlerRemovalInProgress;
			if (entry.Handler == nullptr)
				return InterruptStatus::HandlerNotRegistered;
			entry.RemovalClaimed = TRUE;
			registeredHandler = entry.Handler;
			registeredContext = entry.Context;
			hasSource = entry.HasSource;
			if (entry.HasSource)
				sourceToQuiesce = entry.Source;
			if (entry.HasSource && (entry.Source.Delivery == InterruptDeliveryType::IoApicGsi ||
				entry.Source.Delivery == InterruptDeliveryType::GicSpi))
			{
				sourceToQuiesce = entry.Source;
				requiresQuiescence = TRUE;
			}
		}
		const auto entryMatchesRemoval = [&](const HandlerEntry& entry)
		{
			return entry.RemovalClaimed && entry.Handler == registeredHandler &&
				entry.Context == registeredContext && entry.HasSource == hasSource &&
				(!hasSource || (entry.Source.Controller == sourceToQuiesce.Controller &&
					entry.Source.HardwareId == sourceToQuiesce.HardwareId &&
					entry.Source.Vector == sourceToQuiesce.Vector &&
					entry.Source.Delivery == sourceToQuiesce.Delivery));
		};
		const auto releaseRemovalClaim = [&]()
		{
			HandlerLockGuard lock(HandlerLock);
			if (!lock.Acquired()) return FALSE;
			HandlerEntry& entry = Handlers[vector];
			const BOOLEAN matches = entryMatchesRemoval(entry);
			if (matches)
				entry.RemovalClaimed = FALSE;
			return matches;
		};
		BOOLEAN sourceConfigured = FALSE;
		if (requiresQuiescence)
		{
			if (InterruptArchitecture::IsInterruptSourceConfigured(sourceToQuiesce.HardwareId,
				&sourceConfigured) != InterruptArchitectureStatus::Success)
			{
				if (!releaseRemovalClaim()) return InterruptStatus::UnsupportedArchitecture;
				return InterruptStatus::SourceMaskFailed;
			}
			if (sourceConfigured && InterruptArchitecture::MaskInterruptSource(
				sourceToQuiesce.HardwareId) != InterruptArchitectureStatus::Success)
			{
				if (!releaseRemovalClaim()) return InterruptStatus::UnsupportedArchitecture;
				return InterruptStatus::SourceMaskFailed;
			}
		}
		for (UINTN poll = 0; poll < SourceQuiescencePollLimit; ++poll)
		{
			BOOLEAN activeInvocation = FALSE;
			{
				HandlerLockGuard lock(HandlerLock);
				if (!lock.Acquired()) return InterruptStatus::UnsupportedArchitecture;
				const HandlerEntry& entry = Handlers[vector];
				if (!entryMatchesRemoval(entry))
					return InterruptStatus::HandlerRemovalInProgress;
				activeInvocation = entry.ActiveInvocations != 0;
			}
			if (activeInvocation)
				continue;
			if (sourceConfigured)
			{
				BOOLEAN inFlight = TRUE;
				if (InterruptArchitecture::IsInterruptSourceInFlight(sourceToQuiesce.HardwareId,
					sourceToQuiesce.Vector, &inFlight) != InterruptArchitectureStatus::Success)
				{
					if (!releaseRemovalClaim()) return InterruptStatus::UnsupportedArchitecture;
					return InterruptStatus::SourceInFlight;
				}
				if (inFlight)
					continue;
			}
			{
				HandlerLockGuard lock(HandlerLock);
				if (!lock.Acquired()) return InterruptStatus::UnsupportedArchitecture;
				HandlerEntry& entry = Handlers[vector];
				if (!entryMatchesRemoval(entry))
					return InterruptStatus::HandlerRemovalInProgress;
				if (entry.ActiveInvocations != 0)
					continue;
				ResetHandlerEntry(entry);
				return InterruptStatus::Success;
			}
		}
		if (!releaseRemovalClaim()) return InterruptStatus::UnsupportedArchitecture;
		return InterruptStatus::SourceInFlight;
	}

	BOOLEAN InterruptDispatcher::FindVectorForHardwareSource(UINT32 hardwareId, UINTN* vector)
	{
		if (vector == nullptr || !IsInitialized)
			return FALSE;
		HandlerLockGuard lock(HandlerLock);
		if (!lock.Acquired())
			return FALSE;
		for (UINTN index = 0; index < VectorCount; ++index)
			if (Handlers[index].HasSource && !Handlers[index].Removing &&
				Handlers[index].Source.Controller == InterruptArchitecture::GetControllerType() &&
				Handlers[index].Source.HardwareId == hardwareId)
			{
				*vector = index;
				return TRUE;
			}
		return FALSE;
	}

	InterruptStatus InterruptDispatcher::AcquireSourceForDispatch(UINTN vector,
		InterruptSourceDescriptor* source)
	{
		if (vector >= VectorCount || source == nullptr || !IsInitialized)
			return InterruptStatus::InvalidParameters;
		HandlerLockGuard lock(HandlerLock);
		if (!lock.Acquired())
			return InterruptStatus::UnsupportedArchitecture;
		HandlerEntry& entry = Handlers[vector];
		if (!entry.HasSource || entry.Handler == nullptr || entry.Removing)
			return InterruptStatus::NoHandler;
		++entry.ActiveInvocations;
		*source = entry.Source;
		return InterruptStatus::Success;
	}

	InterruptStatus InterruptDispatcher::ReleaseSourceForDispatch(UINTN vector)
	{
		if (vector >= VectorCount || !IsInitialized)
			return InterruptStatus::InvalidParameters;
		HandlerLockGuard lock(HandlerLock);
		if (!lock.Acquired())
			return InterruptStatus::UnsupportedArchitecture;
		HandlerEntry& entry = Handlers[vector];
		if (!entry.HasSource || entry.ActiveInvocations == 0)
			return InterruptStatus::InvalidParameters;
		--entry.ActiveInvocations;
		return InterruptStatus::Success;
	}

	BOOLEAN InterruptDispatcher::GetSourceDescriptor(UINTN vector, InterruptSourceDescriptor* source)
	{
		if (vector >= VectorCount || source == nullptr || !IsInitialized)
			return FALSE;
		HandlerLockGuard lock(HandlerLock);
		if (!lock.Acquired() || !Handlers[vector].HasSource || Handlers[vector].Removing)
			return FALSE;
		*source = Handlers[vector].Source;
		return TRUE;
	}

	VOID InterruptDispatcher::RecordUnhandledHardwareInterrupt()
	{
		HandlerLockGuard lock(HandlerLock);
		if (lock.Acquired())
			++UnhandledHardwareInterruptCount;
	}

	UINT64 InterruptDispatcher::GetUnhandledHardwareInterruptCount()
	{
		HandlerLockGuard lock(HandlerLock);
		return lock.Acquired() ? UnhandledHardwareInterruptCount : 0;
	}

	InterruptStatus InterruptDispatcher::Dispatch(UINTN vector, VOID_PTR interruptFrame)
	{
		if (!IsInitialized) return InterruptStatus::NotInitialized;
		if (vector >= VectorCount) return InterruptStatus::InvalidParameters;
		const Preemption::State executionState = Preemption::GetState();
		if (!executionState.AccountingValid ||
			(executionState.Context != Preemption::ExecutionContext::PassiveThread &&
				executionState.Context != Preemption::ExecutionContext::MaskableInterrupt))
			return InterruptStatus::InvalidExecutionContext;
		HandlerEntry entry{};
		{
			HandlerLockGuard lock(HandlerLock);
			if (!lock.Acquired()) return InterruptStatus::UnsupportedArchitecture;
			HandlerEntry& registered = Handlers[vector];
			if (registered.Handler == nullptr)
				return InterruptStatus::NoHandler;
			if (registered.Removing)
				return InterruptStatus::HandlerRemovalInProgress;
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
#if defined(KERNEL_ARCH_X64)
	using Kernel::System::Synchronization::Preemption::ExecutionContext;
	using Kernel::System::Synchronization::Preemption::ExecutionContextScope;
	auto* frame = static_cast<Kernel::System::Interrupts::TrapFrameX64*>(interruptFrame);
	if (frame == nullptr)
		Kernel::System::Interrupts::PanicUnhandledInterrupt(vector);
	const UINT64 faultAddress = vector == 14 ? ReadControlRegister2() : 0;
	const auto classification = Kernel::System::Interrupts::ExceptionDispatcher::ClassifyX64(
		*frame, faultAddress, vector == 14);
	if (classification.Disposition == Kernel::System::Interrupts::TrapDisposition::Spurious)
		return Kernel::System::Interrupts::InterruptStatus::Success;
	if (classification.Disposition == Kernel::System::Interrupts::TrapDisposition::Emergency ||
		classification.Disposition == Kernel::System::Interrupts::TrapDisposition::SynchronousException)
	{
		const ExecutionContext context = classification.Disposition ==
			Kernel::System::Interrupts::TrapDisposition::Emergency
			? ExecutionContext::Emergency : ExecutionContext::SynchronousFault;
		ExecutionContextScope contextScope(context, frame->Flags);
		if (!contextScope.Active())
			Kernel::System::Interrupts::PanicUnhandledInterrupt(vector);
#if defined(_DEBUG)
		if (classification.Class == Kernel::System::Interrupts::ExceptionClass::Breakpoint &&
			Kernel::System::Interrupts::ExceptionDispatcher::TryRecoverX64BreakpointForTesting(*frame))
			return Kernel::System::Interrupts::InterruptStatus::Success;
#endif
		if (classification.Class == Kernel::System::Interrupts::ExceptionClass::NonMaskableInterrupt)
			Kernel::System::Interrupts::PanicUnhandledInterrupt(vector);
		Kernel::System::Interrupts::PanicException(*frame,
			classification.FaultAddress, classification.FaultAddressValid);
	}

	if (classification.Disposition == Kernel::System::Interrupts::TrapDisposition::SystemCall)
	{
		ExecutionContextScope contextScope(ExecutionContext::Syscall, frame->Flags);
		if (!contextScope.Active())
			Kernel::System::Interrupts::PanicUnhandledInterrupt(vector);
		Kernel::System::Interrupts::PanicUnhandledInterrupt(vector);
	}
	if (classification.Disposition != Kernel::System::Interrupts::TrapDisposition::MaskableInterrupt)
		Kernel::System::Interrupts::PanicUnhandledInterrupt(vector);
	const ExecutionContext context = ExecutionContext::MaskableInterrupt;
	Kernel::System::Interrupts::InterruptStatus status =
		Kernel::System::Interrupts::InterruptStatus::InvalidParameters;
	BOOLEAN scheduleAfterInterrupt = FALSE;
	SourceDispatchLease sourceLease;
	{
		ExecutionContextScope contextScope(context, frame == nullptr ? 0 : frame->Flags);
		if (!contextScope.Active())
			Kernel::System::Interrupts::PanicUnhandledInterrupt(vector);
		const BOOLEAN hardwareDelivery = Kernel::System::Interrupts::InterruptArchitecture::
			IsInterruptInService(static_cast<UINT32>(vector));
		if (!hardwareDelivery)
		{
			if (vector == Kernel::System::Interrupts::LocalTimerInterruptVector)
				return Kernel::System::Interrupts::InterruptStatus::Success;
			Kernel::System::Interrupts::InterruptSourceDescriptor softwareSource{};
			if (Kernel::System::Interrupts::InterruptDispatcher::GetSourceDescriptor(vector,
				&softwareSource) && softwareSource.Delivery ==
				Kernel::System::Interrupts::InterruptDeliveryType::LegacyVector)
				return Kernel::System::Interrupts::InterruptDispatcher::Dispatch(vector, interruptFrame);
			return Kernel::System::Interrupts::InterruptStatus::Success;
		}
		Kernel::System::Interrupts::InterruptSourceDescriptor source{};
		if (vector == Kernel::System::Interrupts::LocalTimerInterruptVector)
		{
			scheduleAfterInterrupt = Kernel::System::Interrupts::InterruptArchitecture::
				DispatchLocalTimerInterrupt();
			Kernel::System::Interrupts::InterruptArchitecture::AcknowledgeInterrupt();
			if (!scheduleAfterInterrupt)
				Kernel::System::Interrupts::PanicUnhandledInterrupt(vector);
		}
		else
		{
			const auto leaseStatus = sourceLease.Acquire(vector, &source);
			if (leaseStatus == Kernel::System::Interrupts::InterruptStatus::Success)
			{
				status = Kernel::System::Interrupts::InterruptDispatcher::Dispatch(vector, interruptFrame);
				const BOOLEAN handlerSucceeded = status ==
					Kernel::System::Interrupts::InterruptStatus::Success;
				BOOLEAN sourceCleared = TRUE;
				if (handlerSucceeded && source.Trigger ==
					Kernel::System::Interrupts::InterruptTriggerMode::Level)
					sourceCleared = source.PrepareCompletion(source.HardwareId,
						source.CompletionContext);
				if (!handlerSucceeded || !sourceCleared)
					Kernel::System::Interrupts::InterruptDispatcher::RecordUnhandledHardwareInterrupt();
				const auto completionPlan = Kernel::System::Interrupts::BuildInterruptCompletionPlan(
					&source, TRUE, handlerSucceeded, sourceCleared, FALSE);
				const auto completionStatus = Kernel::System::Interrupts::ApplyInterruptCompletionPlan(
					completionPlan, source.HardwareId, 0, NativeControllerOperations);
				if (completionStatus !=
					Kernel::System::Interrupts::InterruptArchitectureStatus::Success)
					Kernel::System::Interrupts::PanicUnhandledInterrupt(vector);
			}
			else if (leaseStatus == Kernel::System::Interrupts::InterruptStatus::NoHandler)
			{
				Kernel::System::Interrupts::InterruptDispatcher::RecordUnhandledHardwareInterrupt();
				Kernel::System::Interrupts::PanicUnhandledInterrupt(vector);
			}
			else
				Kernel::System::Interrupts::PanicUnhandledInterrupt(vector);
		}
	}
	if (scheduleAfterInterrupt)
		Kernel::System::Processes::ThreadManager::ScheduleFromInterrupt(interruptFrame);
	return status;
#else
	const auto status = Kernel::System::Interrupts::InterruptDispatcher::Dispatch(vector, interruptFrame);
	if (vector >= 32 && vector < 0xFF)
		Kernel::System::Interrupts::InterruptArchitecture::AcknowledgeInterrupt();
	return status;
#endif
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
	using Kernel::System::Synchronization::Preemption::ExecutionContext;
	using Kernel::System::Synchronization::Preemption::ExecutionContextScope;
	if (frame == nullptr)
		CpuHaltForever();

	const TrapClassification classification = ExceptionDispatcher::ClassifyArm64(*frame);
	if (classification.Disposition == TrapDisposition::Emergency)
	{
		ExecutionContextScope contextScope(ExecutionContext::Emergency, frame->SavedProgramStatus);
		PanicArm64Exception(*frame);
	}

	if (classification.Disposition == TrapDisposition::MaskableInterrupt)
	{
		BOOLEAN scheduleAfterInterrupt = FALSE;
		{
			ExecutionContextScope contextScope(ExecutionContext::MaskableInterrupt,
				frame->SavedProgramStatus);
			if (!contextScope.Active())
				PanicUnhandledArm64Interrupt(0xFFFFFFFF);
			UINT32 interruptId = 0;
			UINT32 acknowledgeToken = 0;
			if (InterruptArchitecture::ReadPendingInterrupt(&interruptId, &acknowledgeToken) !=
				InterruptArchitectureStatus::Success)
				PanicUnhandledArm64Interrupt(0xFFFFFFFF);
			if (IsGicSpecialInterruptId(interruptId))
				return;
			if (!IsValidGicPhysicalInterruptId(interruptId))
				PanicUnhandledArm64Interrupt(interruptId);

			InterruptStatus status = InterruptStatus::Success;
			InterruptSourceDescriptor source{};
			BOOLEAN sourceKnown = FALSE;
			BOOLEAN sourceCleared = TRUE;
			BOOLEAN handlerSucceeded = TRUE;
			SourceDispatchLease sourceLease;
			if (InterruptArchitecture::IsLocalTimerInterrupt(interruptId))
			{
				source.Controller = InterruptArchitecture::GetControllerType();
				source.HardwareId = interruptId;
				source.Vector = static_cast<UINT8>(interruptId);
				source.Maskable = TRUE;
				source.Delivery = InterruptDeliveryType::LocalTimer;
				sourceKnown = TRUE;
				scheduleAfterInterrupt = InterruptArchitecture::DispatchLocalTimerInterrupt();
			}
			else
			{
				UINTN vector = 0;
				if (InterruptDispatcher::FindVectorForHardwareSource(interruptId, &vector))
				{
					const auto leaseStatus = sourceLease.Acquire(vector, &source);
					if (leaseStatus == InterruptStatus::UnsupportedArchitecture ||
						leaseStatus == InterruptStatus::InvalidParameters)
						PanicUnhandledArm64Interrupt(interruptId);
					if (leaseStatus == InterruptStatus::Success)
					{
						sourceKnown = TRUE;
						status = InterruptDispatcher::Dispatch(vector, frame);
						handlerSucceeded = status == InterruptStatus::Success;
						if (handlerSucceeded && source.Trigger == InterruptTriggerMode::Level)
							sourceCleared = source.PrepareCompletion(source.HardwareId,
								source.CompletionContext);
					}
					else
						status = InterruptStatus::NoHandler;
				}
				else
				{
					status = InterruptStatus::NoHandler;
					handlerSucceeded = FALSE;
				}
			}
			if (status != InterruptStatus::Success)
				InterruptDispatcher::RecordUnhandledHardwareInterrupt();
			const auto completionPlan = BuildInterruptCompletionPlan(sourceKnown ? &source : nullptr,
				sourceKnown, handlerSucceeded, sourceCleared, FALSE);
			const auto completionStatus = ApplyInterruptCompletionPlan(completionPlan,
				interruptId, acknowledgeToken, NativeControllerOperations);
			if (completionStatus != InterruptArchitectureStatus::Success)
				PanicUnhandledArm64Interrupt(interruptId);
		}
		if (scheduleAfterInterrupt)
			Kernel::System::Processes::ThreadManager::ScheduleFromInterrupt(frame);
		return;
	}

	if (classification.Disposition != TrapDisposition::SynchronousException &&
		classification.Disposition != TrapDisposition::SystemCall)
		PanicArm64Exception(*frame);
	ExecutionContextScope contextScope(classification.Disposition == TrapDisposition::SystemCall
		? ExecutionContext::Syscall : ExecutionContext::SynchronousFault,
		frame->SavedProgramStatus);
	if (!contextScope.Active())
		PanicArm64Exception(*frame);

#if defined(_DEBUG)
	if (classification.Class == ExceptionClass::Breakpoint &&
		ExceptionDispatcher::TryRecoverArm64BreakpointForTesting(*frame))
		return;
#endif

	if (classification.Class == ExceptionClass::SupervisorCall && frame->ExceptionVector == 4 &&
		(frame->ExceptionSyndrome & 0xFFFF) == 0x51 &&
		Kernel::System::Interrupts::ValidateArm64DiagnosticFrame(*frame))
	{
		Arm64ExceptionDiagnosticDispatchPassed = 1;
		return;
	}

	PanicArm64Exception(*frame);
}
#endif
