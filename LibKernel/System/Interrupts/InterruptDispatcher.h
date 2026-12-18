#pragma once

#include <TypeDefs.h>
#include <System/Interrupts/InterruptArchitecture.h>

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
		HandlerRemovalInProgress,
		NoHandler,
		UnsupportedArchitecture,
		ReservedVector,
		InvalidExecutionContext,
		SourceAlreadyRegistered,
		NoVectorAvailable,
		SourceMaskFailed,
		SourceInFlight
	};

	using InterruptHandler = void (*)(UINTN vector, VOID_PTR interruptFrame, VOID_PTR context);

	class InterruptDispatcher
	{
	public:
		static constexpr UINTN VectorCount = 256;

		static InterruptStatus Initialize();
		// Register while the source is masked; unregister waits for active callbacks.
		// A handler must not unregister itself from inside its callback.
		static InterruptStatus RegisterHandler(UINTN vector, InterruptHandler handler, VOID_PTR context);
		static InterruptStatus RegisterSourceHandler(InterruptSourceDescriptor* source,
			InterruptHandler handler, VOID_PTR context);
		static InterruptStatus UnregisterHandler(UINTN vector);
		static InterruptStatus Dispatch(UINTN vector, VOID_PTR interruptFrame);
		static BOOLEAN FindVectorForHardwareSource(UINT32 hardwareId, UINTN* vector);
		static BOOLEAN GetSourceDescriptor(UINTN vector, InterruptSourceDescriptor* source);
		static InterruptStatus AcquireSourceForDispatch(UINTN vector,
			InterruptSourceDescriptor* source);
		static InterruptStatus ReleaseSourceForDispatch(UINTN vector);
		static VOID RecordUnhandledHardwareInterrupt();
		static UINT64 GetUnhandledHardwareInterruptCount();
	};
}

extern "C" Kernel::System::Interrupts::InterruptStatus CDECL KernelInterruptDispatch(
	UINTN vector,
	VOID_PTR interruptFrame);
