#include <System/Interrupts/InterruptDispatcher.h>
#include <System/Interrupts/InterruptArchitecture.h>
#include <System/Synchronization/SpinLock.h>

namespace
{
	struct HandlerEntry
	{
		Kernel::System::Interrupts::InterruptHandler Handler;
		VOID_PTR Context;
	};

	HandlerEntry Handlers[Kernel::System::Interrupts::InterruptDispatcher::VectorCount]{};
	BOOLEAN IsInitialized = FALSE;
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

	// Use a spinlock around Handler table modifications
	static SpinLock HandlerLock;

	InterruptStatus InterruptDispatcher::RegisterHandler(UINTN vector, InterruptHandler handler, VOID_PTR context)
	{
		if (!IsInitialized) return InterruptStatus::NotInitialized;
		if (vector >= VectorCount || handler == nullptr) return InterruptStatus::InvalidParameters;

		ScopedLock lock(HandlerLock);
		if (Handlers[vector].Handler != nullptr) return InterruptStatus::HandlerAlreadyRegistered;
		Handlers[vector] = { handler, context };
		return InterruptStatus::Success;
	}

	InterruptStatus InterruptDispatcher::UnregisterHandler(UINTN vector)
	{
		if (!IsInitialized) return InterruptStatus::NotInitialized;
		if (vector >= VectorCount) return InterruptStatus::InvalidParameters;
		if (Handlers[vector].Handler == nullptr) return InterruptStatus::HandlerNotRegistered;
		Handlers[vector] = {};
		return InterruptStatus::Success;
	}

	InterruptStatus InterruptDispatcher::Dispatch(UINTN vector, VOID_PTR interruptFrame)
	{
		if (!IsInitialized) return InterruptStatus::NotInitialized;
		if (vector >= VectorCount) return InterruptStatus::InvalidParameters;
		const HandlerEntry entry = Handlers[vector];
		if (entry.Handler == nullptr) return InterruptStatus::NoHandler;
		entry.Handler(vector, interruptFrame, entry.Context);
		return InterruptStatus::Success;
	}
}

extern "C" Kernel::System::Interrupts::InterruptStatus CDECL KernelInterruptDispatch(
	UINTN vector,
	VOID_PTR interruptFrame)
{
	const auto status = Kernel::System::Interrupts::InterruptDispatcher::Dispatch(vector, interruptFrame);
	Kernel::System::Interrupts::InterruptArchitecture::AcknowledgeInterrupt();
	return status;
}
