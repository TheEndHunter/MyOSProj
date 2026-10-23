#pragma once

#include <TypeDefs.h>

namespace Kernel::System::Interrupts
{
	enum class InterruptStatus : UINT8
	{
		Success,
		AlreadyInitialized,
		NotInitialized,
		InvalidParameters,
		HandlerAlreadyRegistered,
		HandlerNotRegistered,
		NoHandler
	};

	using InterruptHandler = void (*)(UINTN vector, VOID_PTR interruptFrame, VOID_PTR context);

	class InterruptDispatcher
	{
	public:
		static constexpr UINTN VectorCount = 256;

		static InterruptStatus Initialize();
		// Update handlers only while the corresponding hardware interrupt is masked.
		static InterruptStatus RegisterHandler(UINTN vector, InterruptHandler handler, VOID_PTR context);
		static InterruptStatus UnregisterHandler(UINTN vector);
		static InterruptStatus Dispatch(UINTN vector, VOID_PTR interruptFrame);
	};
}

extern "C" Kernel::System::Interrupts::InterruptStatus CDECL KernelInterruptDispatch(
	UINTN vector,
	VOID_PTR interruptFrame);
