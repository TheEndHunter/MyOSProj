#include <System/Synchronization/KernelWorkQueue.h>

#include <System/Processes/ThreadManager.h>
#include <System/Synchronization/IrqSpinLock.h>
#include <System/Synchronization/Preemption.h>

namespace
{
	using Kernel::System::Processes::KernelEvent;
	using Kernel::System::Processes::KernelThreadId;
	using Kernel::System::Processes::ThreadManager;
	using Kernel::System::Processes::ThreadManagerStatus;
	using Kernel::System::Synchronization::KernelWorkCallback;
	using Kernel::System::Synchronization::KernelWorkHandle;
	using Kernel::System::Synchronization::KernelWorkItemState;
	using Kernel::System::Synchronization::KernelWorkOwnerId;
	using Kernel::System::Synchronization::KernelWorkPriority;
	using Kernel::System::Synchronization::KernelWorkQueue;
	using Kernel::System::Synchronization::KernelWorkQueueStatus;
	using Kernel::System::Synchronization::KernelWorkResult;
	using Kernel::System::Synchronization::KernelWorkQueueStatistics;
#if defined(_DEBUG)
	using Kernel::System::Synchronization::KernelWorkQueueWaitHook;
#endif
	using Kernel::System::Synchronization::ScopedIrqSpinLock;

	enum class QueueLifecycle : UINT8
	{
		Uninitialized,
		Starting,
		Running,
		Stopping,
		Quiescent
	};

	struct WorkRecord
	{
		KernelWorkOwnerId Owner = 0;
		KernelWorkCallback Callback = nullptr;
		VOID_PTR Context = nullptr;
		UINT64 Sequence = 0;
		UINT32 Generation = 0;
		KernelWorkPriority Priority = KernelWorkPriority::Normal;
		KernelWorkItemState State = KernelWorkItemState::Pending;
		KernelWorkQueueStatus Result = KernelWorkQueueStatus::Success;
		UINTN CompletionWaiters = 0;
		BOOLEAN Allocated = FALSE;
	};

	struct WorkerContext
	{
		UINTN Index = 0;
	};

	constexpr UINTN MaximumThreads = KernelWorkQueue::WorkerCount;
	constexpr UINT32 MaximumGeneration = static_cast<UINT32>(-1);

	WorkRecord WorkRecords[KernelWorkQueue::Capacity]{};
	WorkerContext WorkerContexts[MaximumThreads]{};
	KernelThreadId WorkerIds[MaximumThreads]{};
	UINTN LiveWorkers = 0;
	UINTN IdleWorkers = 0;
	UINTN RunningWork = 0;
	UINT64 NextSequence = 1;
	QueueLifecycle Lifecycle = QueueLifecycle::Uninitialized;
	volatile long WorkerFailure = static_cast<long>(KernelWorkQueueStatus::Success);
	Kernel::System::Synchronization::SpinLock WorkLock;
	KernelEvent WorkAvailableEvent;
	KernelEvent CompletionEvents[KernelWorkQueue::Capacity];
	KernelEvent QuiescenceEvent;
#if defined(_DEBUG)
	KernelWorkQueueWaitHook WaitRegistrationHook = nullptr;
	VOID_PTR WaitRegistrationHookContext = nullptr;
#endif

	KernelWorkQueueStatus TranslateThreadStatus(ThreadManagerStatus status)
	{
		switch (status)
		{
		case ThreadManagerStatus::Success:
			return KernelWorkQueueStatus::Success;
		case ThreadManagerStatus::NotInitialized:
			return KernelWorkQueueStatus::NotInitialized;
		case ThreadManagerStatus::UnsupportedArchitecture:
			return KernelWorkQueueStatus::UnsupportedArchitecture;
		case ThreadManagerStatus::TimedOut:
			return KernelWorkQueueStatus::TimedOut;
		case ThreadManagerStatus::InvalidExecutionContext:
		case ThreadManagerStatus::InterruptContext:
			return KernelWorkQueueStatus::InvalidExecutionContext;
		default:
			return KernelWorkQueueStatus::SynchronizationFailure;
		}
	}

	BOOLEAN IsTerminal(KernelWorkItemState state)
	{
		return state == KernelWorkItemState::Completed || state == KernelWorkItemState::Cancelled ||
			state == KernelWorkItemState::Failed;
	}

	void ClearRecord(WorkRecord& record)
	{
		const UINT32 generation = record.Generation;
		record = {};
		record.Generation = generation;
	}

	UINTN FindFreeSlot()
	{
		for (UINTN index = 0; index < KernelWorkQueue::Capacity; ++index)
		{
			if (!WorkRecords[index].Allocated && WorkRecords[index].Generation != MaximumGeneration)
				return index;
		}
		return KernelWorkQueue::Capacity;
	}

	UINTN FindRecord(KernelWorkHandle handle)
	{
		if (handle.Slot >= KernelWorkQueue::Capacity || handle.Generation == 0)
			return KernelWorkQueue::Capacity;
		const WorkRecord& record = WorkRecords[handle.Slot];
		return record.Allocated && record.Generation == handle.Generation
			? handle.Slot : KernelWorkQueue::Capacity;
	}

	UINTN CountAllocated(KernelWorkPriority priority, BOOLEAN filterPriority)
	{
		UINTN count = 0;
		for (const WorkRecord& record : WorkRecords)
			if (record.Allocated && (!filterPriority || record.Priority == priority))
				++count;
		return count;
	}

	UINTN FindNextPending()
	{
		UINTN selected = KernelWorkQueue::Capacity;
		for (UINTN index = 0; index < KernelWorkQueue::Capacity; ++index)
		{
			const WorkRecord& candidate = WorkRecords[index];
			if (!candidate.Allocated || candidate.State != KernelWorkItemState::Pending)
				continue;
			if (selected == KernelWorkQueue::Capacity)
			{
				selected = index;
				continue;
			}
			const WorkRecord& current = WorkRecords[selected];
			if ((candidate.Priority == KernelWorkPriority::Recovery &&
				current.Priority != KernelWorkPriority::Recovery) ||
				(candidate.Priority == current.Priority && candidate.Sequence < current.Sequence))
				selected = index;
		}
		return selected;
	}

	KernelWorkQueueStatus SignalEvent(KernelEvent& event)
	{
		return TranslateThreadStatus(ThreadManager::SignalEvent(event));
	}

	void SetWorkerFailure(KernelWorkQueueStatus status)
	{
		if (status == KernelWorkQueueStatus::Success)
			return;
		Kernel::System::Synchronization::Preemption::CompareExchange(
			&WorkerFailure, static_cast<long>(status), static_cast<long>(KernelWorkQueueStatus::Success));
	}

	KernelWorkQueueStatus GetWorkerFailure()
	{
		return static_cast<KernelWorkQueueStatus>(
			Kernel::System::Synchronization::Preemption::Load(&WorkerFailure));
	}

	void KernelWorkQueueWorkerEntry(VOID_PTR argument)
	{
		const auto* workerContext = static_cast<const WorkerContext*>(argument);
		if (workerContext == nullptr || workerContext->Index >= MaximumThreads)
		{
			SetWorkerFailure(KernelWorkQueueStatus::InvalidParameters);
			return;
		}

		for (;;)
		{
			UINTN selected = KernelWorkQueue::Capacity;
			KernelWorkCallback callback = nullptr;
			VOID_PTR context = nullptr;
			KernelWorkHandle handle{};
			BOOLEAN requestShutdown = FALSE;
			BOOLEAN waitForStartup = FALSE;
			{
				ScopedIrqSpinLock lock(WorkLock);
				if (!lock.Acquired())
				{
					SetWorkerFailure(KernelWorkQueueStatus::SynchronizationFailure);
					return;
				}

				if (Lifecycle == QueueLifecycle::Stopping)
				{
					if (LiveWorkers != 0)
						--LiveWorkers;
					if (LiveWorkers == 0)
					{
						Lifecycle = QueueLifecycle::Quiescent;
						if (SignalEvent(QuiescenceEvent) != KernelWorkQueueStatus::Success)
							SetWorkerFailure(KernelWorkQueueStatus::SynchronizationFailure);
					}
					return;
				}

				if (Lifecycle == QueueLifecycle::Starting)
					waitForStartup = TRUE;
				else if (Lifecycle != QueueLifecycle::Running)
				{
					SetWorkerFailure(KernelWorkQueueStatus::InvalidState);
					requestShutdown = TRUE;
				}
				else
				{
					selected = FindNextPending();
					if (selected == KernelWorkQueue::Capacity)
					{
						const KernelWorkQueueStatus resetStatus = TranslateThreadStatus(
							ThreadManager::ResetEvent(WorkAvailableEvent));
						if (resetStatus != KernelWorkQueueStatus::Success)
						{
							SetWorkerFailure(resetStatus);
							requestShutdown = TRUE;
						}
						else
							++IdleWorkers;
					}
					else
					{
						WorkRecord& record = WorkRecords[selected];
						record.State = KernelWorkItemState::Running;
						++RunningWork;
						callback = record.Callback;
						context = record.Context;
						handle.Slot = static_cast<UINT32>(selected);
						handle.Generation = record.Generation;
					}
				}
			}
			if (requestShutdown)
			{
				const KernelWorkQueueStatus shutdownStatus = KernelWorkQueue::RequestShutdown();
				if (shutdownStatus != KernelWorkQueueStatus::Success)
					SetWorkerFailure(shutdownStatus);
				continue;
			}
			if (waitForStartup)
			{
				const ThreadManagerStatus waitStatus = ThreadManager::WaitForEvent(WorkAvailableEvent);
				if (waitStatus != ThreadManagerStatus::Success)
				{
					SetWorkerFailure(TranslateThreadStatus(waitStatus));
					const KernelWorkQueueStatus shutdownStatus = KernelWorkQueue::RequestShutdown();
					if (shutdownStatus != KernelWorkQueueStatus::Success)
						SetWorkerFailure(shutdownStatus);
				}
				continue;
			}

			if (selected == KernelWorkQueue::Capacity)
			{
				const ThreadManagerStatus waitStatus = ThreadManager::WaitForEvent(WorkAvailableEvent);
				BOOLEAN idleAccountingFailed = FALSE;
				{
					ScopedIrqSpinLock lock(WorkLock);
					if (!lock.Acquired())
					{
						SetWorkerFailure(KernelWorkQueueStatus::SynchronizationFailure);
						return;
					}
					if (IdleWorkers == 0)
					{
						idleAccountingFailed = TRUE;
						SetWorkerFailure(KernelWorkQueueStatus::InvalidState);
					}
					else
						--IdleWorkers;
				}
				if (idleAccountingFailed)
				{
					const KernelWorkQueueStatus shutdownStatus = KernelWorkQueue::RequestShutdown();
					if (shutdownStatus != KernelWorkQueueStatus::Success)
						SetWorkerFailure(shutdownStatus);
					continue;
				}
				if (waitStatus != ThreadManagerStatus::Success)
				{
					SetWorkerFailure(TranslateThreadStatus(waitStatus));
					const KernelWorkQueueStatus shutdownStatus = KernelWorkQueue::RequestShutdown();
					if (shutdownStatus != KernelWorkQueueStatus::Success)
						SetWorkerFailure(shutdownStatus);
				}
				continue;
			}

			const KernelWorkQueueStatus callbackStatus = callback(context);
			BOOLEAN requestShutdownAfterCallback = FALSE;
			{
				ScopedIrqSpinLock lock(WorkLock);
				if (!lock.Acquired())
				{
					SetWorkerFailure(KernelWorkQueueStatus::SynchronizationFailure);
					const KernelWorkQueueStatus shutdownStatus = KernelWorkQueue::RequestShutdown();
					if (shutdownStatus != KernelWorkQueueStatus::Success)
						SetWorkerFailure(shutdownStatus);
					return;
				}
				const UINTN recordIndex = FindRecord(handle);
				if (recordIndex == KernelWorkQueue::Capacity ||
					WorkRecords[recordIndex].State != KernelWorkItemState::Running || RunningWork == 0)
				{
					SetWorkerFailure(KernelWorkQueueStatus::InvalidState);
					if (recordIndex != KernelWorkQueue::Capacity &&
						!IsTerminal(WorkRecords[recordIndex].State))
					{
						WorkRecord& record = WorkRecords[recordIndex];
						record.State = KernelWorkItemState::Failed;
						record.Result = KernelWorkQueueStatus::InvalidState;
						if (SignalEvent(CompletionEvents[recordIndex]) != KernelWorkQueueStatus::Success)
							SetWorkerFailure(KernelWorkQueueStatus::SynchronizationFailure);
					}
					if (RunningWork != 0)
						--RunningWork;
					requestShutdownAfterCallback = TRUE;
				}
				else
				{
					WorkRecord& record = WorkRecords[recordIndex];
					record.Result = callbackStatus;
					record.State = callbackStatus == KernelWorkQueueStatus::Success
						? KernelWorkItemState::Completed : KernelWorkItemState::Failed;
					--RunningWork;
					if (SignalEvent(CompletionEvents[recordIndex]) != KernelWorkQueueStatus::Success)
					{
						SetWorkerFailure(KernelWorkQueueStatus::SynchronizationFailure);
						requestShutdownAfterCallback = TRUE;
					}
					if (Lifecycle == QueueLifecycle::Stopping &&
						SignalEvent(WorkAvailableEvent) != KernelWorkQueueStatus::Success)
					{
						requestShutdownAfterCallback = TRUE;
						SetWorkerFailure(KernelWorkQueueStatus::SynchronizationFailure);
					}
				}
			}
			if (requestShutdownAfterCallback)
			{
				const KernelWorkQueueStatus shutdownStatus = KernelWorkQueue::RequestShutdown();
				if (shutdownStatus != KernelWorkQueueStatus::Success)
					SetWorkerFailure(shutdownStatus);
			}
		}
	}

	KernelWorkQueueStatus SubmitInternal(KernelWorkOwnerId owner, KernelWorkPriority priority,
		KernelWorkCallback callback, VOID_PTR context, KernelWorkHandle* handle)
	{
		if (handle != nullptr)
			*handle = {};
		if (owner == 0 || callback == nullptr || handle == nullptr ||
			(priority != KernelWorkPriority::Normal && priority != KernelWorkPriority::Recovery))
			return KernelWorkQueueStatus::InvalidParameters;

		ScopedIrqSpinLock lock(WorkLock);
		if (!lock.Acquired())
			return KernelWorkQueueStatus::SynchronizationFailure;
		if (Lifecycle == QueueLifecycle::Uninitialized || Lifecycle == QueueLifecycle::Starting)
			return KernelWorkQueueStatus::NotInitialized;
		if (Lifecycle != QueueLifecycle::Running)
			return KernelWorkQueueStatus::QueueStopping;
		if (priority == KernelWorkPriority::Normal &&
			CountAllocated(KernelWorkPriority::Normal, TRUE) >=
			KernelWorkQueue::Capacity - KernelWorkQueue::ReservedRecoveryCapacity)
			return KernelWorkQueueStatus::ReservedCapacity;

		const UINTN slot = FindFreeSlot();
		if (slot == KernelWorkQueue::Capacity)
			return KernelWorkQueueStatus::QueueFull;
		if (NextSequence == 0)
			return KernelWorkQueueStatus::SequenceExhausted;
		const KernelWorkQueueStatus completionResetStatus = TranslateThreadStatus(
			ThreadManager::ResetEvent(CompletionEvents[slot]));
		if (completionResetStatus != KernelWorkQueueStatus::Success)
			return completionResetStatus;

		WorkRecord& record = WorkRecords[slot];
		++record.Generation;
		record.Owner = owner;
		record.Callback = callback;
		record.Context = context;
		record.Sequence = NextSequence++;
		record.Priority = priority;
		record.State = KernelWorkItemState::Pending;
		record.Result = KernelWorkQueueStatus::Success;
		record.Allocated = TRUE;
		handle->Slot = static_cast<UINT32>(slot);
		handle->Generation = record.Generation;

		const KernelWorkQueueStatus signalStatus = SignalEvent(WorkAvailableEvent);
		if (signalStatus != KernelWorkQueueStatus::Success)
		{
			ClearRecord(record);
			*handle = {};
			return signalStatus;
		}
		return KernelWorkQueueStatus::Success;
	}
}

namespace Kernel::System::Synchronization
{
	KernelWorkQueueStatus KernelWorkQueue::Initialize()
	{
#if !defined(KERNEL_ARCH_X64) && !defined(KERNEL_ARCH_ARM64)
		return KernelWorkQueueStatus::UnsupportedArchitecture;
#else
		{
			ScopedIrqSpinLock lock(WorkLock);
			if (!lock.Acquired())
				return KernelWorkQueueStatus::SynchronizationFailure;
			if (Lifecycle != QueueLifecycle::Uninitialized)
				return KernelWorkQueueStatus::AlreadyInitialized;
			const KernelWorkQueueStatus workReset = TranslateThreadStatus(
				ThreadManager::ResetEvent(WorkAvailableEvent));
			const KernelWorkQueueStatus quiescenceReset = TranslateThreadStatus(
				ThreadManager::ResetEvent(QuiescenceEvent));
			if (workReset != KernelWorkQueueStatus::Success ||
				quiescenceReset != KernelWorkQueueStatus::Success)
				return workReset != KernelWorkQueueStatus::Success ? workReset :
				quiescenceReset;
			for (KernelEvent& completionEvent : CompletionEvents)
			{
				const KernelWorkQueueStatus completionReset = TranslateThreadStatus(
					ThreadManager::ResetEvent(completionEvent));
				if (completionReset != KernelWorkQueueStatus::Success)
					return completionReset;
			}
			Lifecycle = QueueLifecycle::Starting;
			LiveWorkers = 0;
			IdleWorkers = 0;
			RunningWork = 0;
			NextSequence = 1;
			Kernel::System::Synchronization::Preemption::Store(&WorkerFailure,
				static_cast<long>(KernelWorkQueueStatus::Success));
			for (UINTN index = 0; index < MaximumThreads; ++index)
				WorkerIds[index] = 0;
		}

		for (UINTN index = 0; index < MaximumThreads; ++index)
		{
			WorkerContexts[index].Index = index;
			KernelThreadId workerId = 0;
			const ThreadManagerStatus createStatus = ThreadManager::CreateKernelThread(
				&KernelWorkQueueWorkerEntry, &WorkerContexts[index], &workerId);
			if (createStatus != ThreadManagerStatus::Success)
			{
				if (workerId != 0 && ThreadManager::Release(workerId) != ThreadManagerStatus::Success)
					SetWorkerFailure(KernelWorkQueueStatus::ThreadFailure);
				{
					ScopedIrqSpinLock lock(WorkLock);
					if (!lock.Acquired())
						return KernelWorkQueueStatus::SynchronizationFailure;
					Lifecycle = QueueLifecycle::Stopping;
					if (LiveWorkers == 0)
					{
						Lifecycle = QueueLifecycle::Quiescent;
						SignalEvent(QuiescenceEvent);
					}
					SignalEvent(WorkAvailableEvent);
				}
				return KernelWorkQueueStatus::ThreadFailure;
			}
			ScopedIrqSpinLock lock(WorkLock);
			if (!lock.Acquired())
				return KernelWorkQueueStatus::SynchronizationFailure;
			WorkerIds[index] = workerId;
			++LiveWorkers;
		}

		ScopedIrqSpinLock lock(WorkLock);
		if (!lock.Acquired())
			return KernelWorkQueueStatus::SynchronizationFailure;
		Lifecycle = QueueLifecycle::Running;
		const KernelWorkQueueStatus startupSignalStatus = SignalEvent(WorkAvailableEvent);
		if (startupSignalStatus != KernelWorkQueueStatus::Success)
		{
			SetWorkerFailure(startupSignalStatus);
			Lifecycle = QueueLifecycle::Stopping;
			return startupSignalStatus;
		}
		return KernelWorkQueueStatus::Success;
#endif
	}

	KernelWorkQueueStatus KernelWorkQueue::Submit(KernelWorkOwnerId owner,
		KernelWorkPriority priority, KernelWorkCallback callback, VOID_PTR context,
		KernelWorkHandle* handle)
	{
		if (handle != nullptr)
			*handle = {};
		if (!Preemption::CanAllocate())
			return KernelWorkQueueStatus::InvalidExecutionContext;
		return SubmitInternal(owner, priority, callback, context, handle);
	}

	KernelWorkQueueStatus KernelWorkQueue::SubmitFromInterrupt(KernelWorkOwnerId owner,
		KernelWorkPriority priority, KernelWorkCallback callback, VOID_PTR context,
		KernelWorkHandle* handle)
	{
		if (handle != nullptr)
			*handle = {};
		const Preemption::State state = Preemption::GetState();
		if (!state.AccountingValid || state.Context != Preemption::ExecutionContext::MaskableInterrupt ||
			state.InterruptNesting == 0)
			return KernelWorkQueueStatus::InvalidExecutionContext;
		return SubmitInternal(owner, priority, callback, context, handle);
	}

	KernelWorkQueueStatus KernelWorkQueue::Query(KernelWorkOwnerId owner,
		KernelWorkHandle handle, KernelWorkResult* result)
	{
		if (owner == 0 || result == nullptr)
			return KernelWorkQueueStatus::InvalidParameters;
		ScopedIrqSpinLock lock(WorkLock);
		if (!lock.Acquired())
			return KernelWorkQueueStatus::SynchronizationFailure;
		if (Lifecycle == QueueLifecycle::Uninitialized)
			return KernelWorkQueueStatus::NotInitialized;
		const UINTN slot = FindRecord(handle);
		if (slot == KernelWorkQueue::Capacity)
			return KernelWorkQueueStatus::InvalidHandle;
		const WorkRecord& record = WorkRecords[slot];
		if (record.Owner != owner)
			return KernelWorkQueueStatus::InvalidOwner;
		result->State = record.State;
		result->Status = record.Result;
		return KernelWorkQueueStatus::Success;
	}

	KernelWorkQueueStatus KernelWorkQueue::WaitForCompletion(KernelWorkOwnerId owner,
		KernelWorkHandle handle, UINT64 deadlineTicks, KernelWorkResult* result)
	{
		if (owner == 0 || result == nullptr)
			return KernelWorkQueueStatus::InvalidParameters;
		for (;;)
		{
			UINTN slot = KernelWorkQueue::Capacity;
			KernelEvent* completionEvent = nullptr;
#if defined(_DEBUG)
			KernelWorkQueueWaitHook waitHook = nullptr;
			VOID_PTR waitHookContext = nullptr;
#endif
			{
				ScopedIrqSpinLock lock(WorkLock);
				if (!lock.Acquired())
					return KernelWorkQueueStatus::SynchronizationFailure;
				if (Lifecycle == QueueLifecycle::Uninitialized)
					return KernelWorkQueueStatus::NotInitialized;
				slot = FindRecord(handle);
				if (slot == KernelWorkQueue::Capacity)
					return KernelWorkQueueStatus::InvalidHandle;
				WorkRecord& record = WorkRecords[slot];
				if (record.Owner != owner)
					return KernelWorkQueueStatus::InvalidOwner;
				result->State = record.State;
				result->Status = record.Result;
				if (IsTerminal(record.State))
					return KernelWorkQueueStatus::Success;
				if (record.CompletionWaiters == static_cast<UINTN>(-1))
					return KernelWorkQueueStatus::Busy;
				++record.CompletionWaiters;
				completionEvent = &CompletionEvents[slot];
#if defined(_DEBUG)
				waitHook = WaitRegistrationHook;
				waitHookContext = WaitRegistrationHookContext;
				WaitRegistrationHook = nullptr;
				WaitRegistrationHookContext = nullptr;
#endif
			}
#if defined(_DEBUG)
			if (waitHook != nullptr)
				waitHook(waitHookContext);
#endif
			const KernelWorkQueueStatus waitStatus = TranslateThreadStatus(
				ThreadManager::WaitForEventUntil(*completionEvent, deadlineTicks));
			{
				ScopedIrqSpinLock lock(WorkLock);
				if (!lock.Acquired())
					return KernelWorkQueueStatus::SynchronizationFailure;
				const UINTN currentSlot = FindRecord(handle);
				if (currentSlot == KernelWorkQueue::Capacity)
					return KernelWorkQueueStatus::InvalidHandle;
				WorkRecord& record = WorkRecords[currentSlot];
				if (record.Owner != owner)
					return KernelWorkQueueStatus::InvalidOwner;
				if (record.CompletionWaiters == 0)
					return KernelWorkQueueStatus::InvalidState;
				--record.CompletionWaiters;
				result->State = record.State;
				result->Status = record.Result;
				if (IsTerminal(record.State))
					return KernelWorkQueueStatus::Success;
				if (waitStatus != KernelWorkQueueStatus::Success)
					return waitStatus;
			}
		}
	}

#if defined(_DEBUG)
	KernelWorkQueueStatus KernelWorkQueue::SetWaitRegistrationHookForTesting(
		KernelWorkQueueWaitHook hook, VOID_PTR context)
	{
		ScopedIrqSpinLock lock(WorkLock);
		if (!lock.Acquired())
			return KernelWorkQueueStatus::SynchronizationFailure;
		if (Lifecycle != QueueLifecycle::Running)
			return KernelWorkQueueStatus::InvalidState;
		WaitRegistrationHook = hook;
		WaitRegistrationHookContext = context;
		return KernelWorkQueueStatus::Success;
	}
#endif

	KernelWorkQueueStatus KernelWorkQueue::Cancel(KernelWorkOwnerId owner, KernelWorkHandle handle)
	{
		if (owner == 0)
			return KernelWorkQueueStatus::InvalidParameters;
		ScopedIrqSpinLock lock(WorkLock);
		if (!lock.Acquired())
			return KernelWorkQueueStatus::SynchronizationFailure;
		if (Lifecycle == QueueLifecycle::Uninitialized)
			return KernelWorkQueueStatus::NotInitialized;
		const UINTN slot = FindRecord(handle);
		if (slot == KernelWorkQueue::Capacity)
			return KernelWorkQueueStatus::InvalidHandle;
		WorkRecord& record = WorkRecords[slot];
		if (record.Owner != owner)
			return KernelWorkQueueStatus::InvalidOwner;
		if (record.State == KernelWorkItemState::Running)
			return KernelWorkQueueStatus::Busy;
		if (record.State != KernelWorkItemState::Pending)
			return KernelWorkQueueStatus::InvalidState;
		record.State = KernelWorkItemState::Cancelled;
		record.Result = KernelWorkQueueStatus::Cancelled;
		return SignalEvent(CompletionEvents[slot]);
	}

	KernelWorkQueueStatus KernelWorkQueue::CancelOwner(KernelWorkOwnerId owner,
		UINTN* cancelledCount)
	{
		if (owner == 0 || cancelledCount == nullptr)
			return KernelWorkQueueStatus::InvalidParameters;
		*cancelledCount = 0;
		ScopedIrqSpinLock lock(WorkLock);
		if (!lock.Acquired())
			return KernelWorkQueueStatus::SynchronizationFailure;
		if (Lifecycle == QueueLifecycle::Uninitialized)
			return KernelWorkQueueStatus::NotInitialized;
		KernelWorkQueueStatus signalStatus = KernelWorkQueueStatus::Success;
		for (UINTN index = 0; index < KernelWorkQueue::Capacity; ++index)
		{
			WorkRecord& record = WorkRecords[index];
			if (record.Allocated && record.Owner == owner && record.State == KernelWorkItemState::Pending)
			{
				record.State = KernelWorkItemState::Cancelled;
				record.Result = KernelWorkQueueStatus::Cancelled;
				++*cancelledCount;
				const KernelWorkQueueStatus currentSignalStatus = SignalEvent(CompletionEvents[index]);
				if (signalStatus == KernelWorkQueueStatus::Success &&
					currentSignalStatus != KernelWorkQueueStatus::Success)
					signalStatus = currentSignalStatus;
			}
		}
		return signalStatus;
	}

	KernelWorkQueueStatus KernelWorkQueue::Release(KernelWorkOwnerId owner, KernelWorkHandle handle)
	{
		if (owner == 0)
			return KernelWorkQueueStatus::InvalidParameters;
		ScopedIrqSpinLock lock(WorkLock);
		if (!lock.Acquired())
			return KernelWorkQueueStatus::SynchronizationFailure;
		if (Lifecycle == QueueLifecycle::Uninitialized)
			return KernelWorkQueueStatus::NotInitialized;
		const UINTN slot = FindRecord(handle);
		if (slot == KernelWorkQueue::Capacity)
			return KernelWorkQueueStatus::InvalidHandle;
		WorkRecord& record = WorkRecords[slot];
		if (record.Owner != owner)
			return KernelWorkQueueStatus::InvalidOwner;
		if (!IsTerminal(record.State) || record.CompletionWaiters != 0)
			return KernelWorkQueueStatus::Busy;
		ClearRecord(record);
		return KernelWorkQueueStatus::Success;
	}

	KernelWorkQueueStatus KernelWorkQueue::RequestShutdown()
	{
		ScopedIrqSpinLock lock(WorkLock);
		if (!lock.Acquired())
			return KernelWorkQueueStatus::SynchronizationFailure;
		if (Lifecycle == QueueLifecycle::Uninitialized)
			return KernelWorkQueueStatus::NotInitialized;
		if (Lifecycle != QueueLifecycle::Quiescent)
			Lifecycle = QueueLifecycle::Stopping;
		KernelWorkQueueStatus completionStatus = KernelWorkQueueStatus::Success;
		for (UINTN index = 0; index < KernelWorkQueue::Capacity; ++index)
		{
			WorkRecord& record = WorkRecords[index];
			if (record.Allocated && record.State == KernelWorkItemState::Pending)
			{
				record.State = KernelWorkItemState::Cancelled;
				record.Result = KernelWorkQueueStatus::Cancelled;
				const KernelWorkQueueStatus currentSignalStatus = SignalEvent(CompletionEvents[index]);
				if (completionStatus == KernelWorkQueueStatus::Success &&
					currentSignalStatus != KernelWorkQueueStatus::Success)
					completionStatus = currentSignalStatus;
			}
		}
		KernelWorkQueueStatus quiescenceStatus = KernelWorkQueueStatus::Success;
		if (LiveWorkers == 0)
		{
			Lifecycle = QueueLifecycle::Quiescent;
			quiescenceStatus = SignalEvent(QuiescenceEvent);
			if (quiescenceStatus != KernelWorkQueueStatus::Success)
				SetWorkerFailure(KernelWorkQueueStatus::SynchronizationFailure);
		}
		const KernelWorkQueueStatus workStatus = SignalEvent(WorkAvailableEvent);
		return completionStatus != KernelWorkQueueStatus::Success ? completionStatus :
			workStatus != KernelWorkQueueStatus::Success ? workStatus : quiescenceStatus;
	}

	KernelWorkQueueStatus KernelWorkQueue::WaitForQuiescence(UINT64 deadlineTicks)
	{
		for (;;)
		{
			{
				ScopedIrqSpinLock lock(WorkLock);
				if (!lock.Acquired())
					return KernelWorkQueueStatus::SynchronizationFailure;
				if (Lifecycle == QueueLifecycle::Uninitialized)
					return KernelWorkQueueStatus::NotInitialized;
				if (Lifecycle == QueueLifecycle::Running || Lifecycle == QueueLifecycle::Starting)
					return KernelWorkQueueStatus::InvalidState;
				if (LiveWorkers == 0)
					return GetWorkerFailure();
				const KernelWorkQueueStatus resetStatus = TranslateThreadStatus(
					ThreadManager::ResetEvent(QuiescenceEvent));
				if (resetStatus != KernelWorkQueueStatus::Success)
					return resetStatus;
			}
			const KernelWorkQueueStatus waitStatus = TranslateThreadStatus(
				ThreadManager::WaitForEventUntil(QuiescenceEvent, deadlineTicks));
			if (waitStatus != KernelWorkQueueStatus::Success)
				return waitStatus;
		}
	}

	KernelWorkQueueStatus KernelWorkQueue::FinalizeShutdown()
	{
		KernelThreadId workerIds[MaximumThreads]{};
		{
			ScopedIrqSpinLock lock(WorkLock);
			if (!lock.Acquired())
				return KernelWorkQueueStatus::SynchronizationFailure;
			if (Lifecycle == QueueLifecycle::Uninitialized)
				return KernelWorkQueueStatus::NotInitialized;
			if (Lifecycle != QueueLifecycle::Quiescent || LiveWorkers != 0 || RunningWork != 0)
				return KernelWorkQueueStatus::Busy;
			if (CountAllocated(KernelWorkPriority::Normal, FALSE) != 0)
				return KernelWorkQueueStatus::Busy;
			for (UINTN index = 0; index < MaximumThreads; ++index)
				workerIds[index] = WorkerIds[index];
		}

		for (UINTN index = 0; index < MaximumThreads; ++index)
		{
			if (workerIds[index] == 0)
				continue;
			const ThreadManagerStatus joinStatus = ThreadManager::Join(workerIds[index]);
			if (joinStatus != ThreadManagerStatus::Success)
				return joinStatus == ThreadManagerStatus::InvalidState
				? KernelWorkQueueStatus::InvalidExecutionContext : KernelWorkQueueStatus::ThreadFailure;
			const ThreadManagerStatus releaseStatus = ThreadManager::Release(workerIds[index]);
			if (releaseStatus != ThreadManagerStatus::Success)
				return KernelWorkQueueStatus::ThreadFailure;
			ScopedIrqSpinLock lock(WorkLock);
			if (!lock.Acquired())
				return KernelWorkQueueStatus::SynchronizationFailure;
			WorkerIds[index] = 0;
		}

		ScopedIrqSpinLock lock(WorkLock);
		if (!lock.Acquired())
			return KernelWorkQueueStatus::SynchronizationFailure;
		const KernelWorkQueueStatus workReset = TranslateThreadStatus(
			ThreadManager::ResetEvent(WorkAvailableEvent));
		const KernelWorkQueueStatus quiescenceReset = TranslateThreadStatus(
			ThreadManager::ResetEvent(QuiescenceEvent));
		if (workReset != KernelWorkQueueStatus::Success ||
			quiescenceReset != KernelWorkQueueStatus::Success)
			return KernelWorkQueueStatus::SynchronizationFailure;
		for (KernelEvent& completionEvent : CompletionEvents)
		{
			if (TranslateThreadStatus(ThreadManager::ResetEvent(completionEvent)) !=
				KernelWorkQueueStatus::Success)
				return KernelWorkQueueStatus::SynchronizationFailure;
		}
		Lifecycle = QueueLifecycle::Uninitialized;
		LiveWorkers = 0;
		IdleWorkers = 0;
		RunningWork = 0;
		NextSequence = 1;
	#if defined(_DEBUG)
		WaitRegistrationHook = nullptr;
		WaitRegistrationHookContext = nullptr;
	#endif
		return KernelWorkQueueStatus::Success;
	}

	KernelWorkQueueStatus KernelWorkQueue::GetStatistics(KernelWorkQueueStatistics* statistics)
	{
		if (statistics == nullptr)
			return KernelWorkQueueStatus::InvalidParameters;
		ScopedIrqSpinLock lock(WorkLock);
		if (!lock.Acquired())
			return KernelWorkQueueStatus::SynchronizationFailure;
		if (Lifecycle == QueueLifecycle::Uninitialized)
			return KernelWorkQueueStatus::NotInitialized;
		statistics->PendingCount = 0;
		statistics->RunningCount = RunningWork;
		statistics->AllocatedCount = 0;
		statistics->NormalAllocatedCount = 0;
		statistics->LiveWorkerCount = LiveWorkers;
		statistics->IdleWorkerCount = IdleWorkers;
		statistics->Stopping = Lifecycle == QueueLifecycle::Stopping || Lifecycle == QueueLifecycle::Quiescent;
		statistics->Quiescent = Lifecycle == QueueLifecycle::Quiescent;
		statistics->FailureStatus = GetWorkerFailure();
		for (const WorkRecord& record : WorkRecords)
		{
			if (!record.Allocated)
				continue;
			++statistics->AllocatedCount;
			if (record.Priority == KernelWorkPriority::Normal)
				++statistics->NormalAllocatedCount;
			if (record.State == KernelWorkItemState::Pending)
				++statistics->PendingCount;
		}
		return KernelWorkQueueStatus::Success;
	}
}