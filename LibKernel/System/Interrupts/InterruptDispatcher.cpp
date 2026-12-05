#include <System/Interrupts/InterruptDispatcher.h>
#include <System/Interrupts/InterruptArchitecture.h>
#include <System/Interrupts/KernelPanic.h>
#include <System/Synchronization/IrqSpinLock.h>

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
	if (vector >= 32 && vector < 0xFF)
		Kernel::System::Interrupts::InterruptArchitecture::AcknowledgeInterrupt();
	return status;
}
