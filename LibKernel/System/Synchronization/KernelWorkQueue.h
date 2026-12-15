#pragma once

#include <TypeDefs.h>

namespace Kernel::System::Synchronization
{
	using KernelWorkOwnerId = UINT64;

	enum class KernelWorkQueueStatus : UINT8
	{
		Success,
		AlreadyInitialized,
		NotInitialized,
		UnsupportedArchitecture,
		InvalidParameters,
		InvalidHandle,
		InvalidOwner,
		InvalidState,
		InvalidExecutionContext,
		Cancelled,
		QueueFull,
		ReservedCapacity,
		QueueStopping,
		Busy,
		TimedOut,
		ThreadFailure,
		SynchronizationFailure,
		GenerationExhausted,
		SequenceExhausted
	};

	enum class KernelWorkPriority : UINT8
	{
		Normal,
		Recovery
	};

	enum class KernelWorkItemState : UINT8
	{
		Pending,
		Running,
		Completed,
		Cancelled,
		Failed
	};

	struct KernelWorkHandle
	{
		UINT32 Slot = 0;
		UINT32 Generation = 0;
	};

	struct KernelWorkResult
	{
		KernelWorkItemState State = KernelWorkItemState::Pending;
		KernelWorkQueueStatus Status = KernelWorkQueueStatus::Success;
	};

	struct KernelWorkQueueStatistics
	{
		UINTN PendingCount = 0;
		UINTN RunningCount = 0;
		UINTN AllocatedCount = 0;
		UINTN NormalAllocatedCount = 0;
		UINTN LiveWorkerCount = 0;
		UINTN IdleWorkerCount = 0;
		BOOLEAN Stopping = FALSE;
		BOOLEAN Quiescent = FALSE;
		KernelWorkQueueStatus FailureStatus = KernelWorkQueueStatus::Success;
	};

	using KernelWorkCallback = KernelWorkQueueStatus(*)(VOID_PTR context);
#if defined(_DEBUG)
	using KernelWorkQueueWaitHook = void (*)(VOID_PTR context);
#endif

	class KernelWorkQueue
	{
	public:
		static constexpr UINTN Capacity = 32;
		static constexpr UINTN ReservedRecoveryCapacity = 4;
		static constexpr UINTN WorkerCount = 2;

		// Lifecycle management is serialized by trusted kernel startup/teardown code; callers must
		// not race Initialize or FinalizeShutdown with each other or with RequestShutdown.
		static KernelWorkQueueStatus Initialize();
		// Owner IDs are trusted internal identifiers, not a user/driver security interface.
		// Callbacks run on the bounded worker pool and must not rely on prompt execution; recovery
		// capacity reserves admission and priority, not an available worker or latency guarantee.
		// A callback that blocks occupies a worker; recovery requiring independent progress needs
		// an independent execution resource.
		// Normal submission is restricted to allocation-capable passive or syscall context.
		static KernelWorkQueueStatus Submit(KernelWorkOwnerId owner, KernelWorkPriority priority,
			KernelWorkCallback callback, VOID_PTR context, KernelWorkHandle* handle);
		// Allocation-free; requires maskable interrupt context. Callbacks always run later on a worker.
		static KernelWorkQueueStatus SubmitFromInterrupt(KernelWorkOwnerId owner,
			KernelWorkPriority priority, KernelWorkCallback callback, VOID_PTR context,
			KernelWorkHandle* handle);
		// The owner must keep callback/context state alive until the item is terminal and its handle is released.
		static KernelWorkQueueStatus Query(KernelWorkOwnerId owner, KernelWorkHandle handle,
			KernelWorkResult* result);
		// deadlineTicks is absolute. Success means the item is terminal; inspect result for its outcome.
		static KernelWorkQueueStatus WaitForCompletion(KernelWorkOwnerId owner, KernelWorkHandle handle,
			UINT64 deadlineTicks, KernelWorkResult* result);
#if defined(_DEBUG)
		static KernelWorkQueueStatus SetWaitRegistrationHookForTesting(
			KernelWorkQueueWaitHook hook, VOID_PTR context);
#endif
		static KernelWorkQueueStatus Cancel(KernelWorkOwnerId owner, KernelWorkHandle handle);
		// Cancels pending items only; running callbacks must complete before owner state can be reclaimed.
		static KernelWorkQueueStatus CancelOwner(KernelWorkOwnerId owner, UINTN* cancelledCount);
		static KernelWorkQueueStatus Release(KernelWorkOwnerId owner, KernelWorkHandle handle);
		// Rejects new work and cancels pending items; running callbacks complete before quiescence.
		static KernelWorkQueueStatus RequestShutdown();
		static KernelWorkQueueStatus WaitForQuiescence(UINT64 deadlineTicks);
		static KernelWorkQueueStatus FinalizeShutdown();
		static KernelWorkQueueStatus GetStatistics(KernelWorkQueueStatistics* statistics);
	};
}