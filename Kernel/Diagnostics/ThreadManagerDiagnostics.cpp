#include "ThreadManagerDiagnostics.h"

#if defined(_DEBUG)
#include <KTest/KTest.h>
#include <System/Architecture/CpuArchitecture.h>
#include <System/Memory/VirtualMemoryManager.h>
#include <System/Processes/ProcessManager.h>
#include <System/Processes/ThreadManager.h>
#include <System/Synchronization/KernelWorkQueue.h>
#include <System/Synchronization/Preemption.h>
#include <System/Time/KernelClock.h>
#include "ExtendedStateDiagnostics.h"
#include "SchedulerStackDiagnostics.h"

namespace Kernel::System::Diagnostics
{
using Kernel::System::KTest::WriteResult;
using Kernel::System::KTest::WriteDiagnosticHex64;
using Kernel::System::KTest::WriteDiagnosticText;
namespace
{
	struct ThreadManagerDiagnosticState
	{
		UINTN EntryCount = 0;
		UINTN ResumeCount = 0;
		Kernel::System::Processes::ThreadManagerStatus YieldStatus =
			Kernel::System::Processes::ThreadManagerStatus::InvalidState;
	};

	void CooperativeThreadDiagnosticEntry(VOID_PTR argument)
	{
		auto* state = static_cast<ThreadManagerDiagnosticState*>(argument);
		if (state == nullptr)
			return;
		++state->EntryCount;
		state->YieldStatus = Kernel::System::Processes::ThreadManager::Yield();
		++state->ResumeCount;
	}

	struct ThreadEventDiagnosticState
	{
		Kernel::System::Processes::KernelEvent* Event = nullptr;
		Kernel::System::Processes::KernelThreadId WaiterIds[2]{};
		UINTN WaiterCount = 0;
		Kernel::System::Processes::ThreadManagerStatus WaitStatus =
			Kernel::System::Processes::ThreadManagerStatus::InvalidState;
		Kernel::System::Processes::ThreadManagerStatus SignalStatus =
			Kernel::System::Processes::ThreadManagerStatus::InvalidState;
		Kernel::System::Processes::ThreadManagerStatus QueryStatus =
			Kernel::System::Processes::ThreadManagerStatus::InvalidState;
		UINTN CompletedWaits = 0;
	};

	void ThreadEventWaitDiagnosticEntry(VOID_PTR argument)
	{
		auto* state = static_cast<ThreadEventDiagnosticState*>(argument);
		if (state == nullptr || state->Event == nullptr)
			return;
		state->WaitStatus = Kernel::System::Processes::ThreadManager::WaitForEvent(*state->Event);
		if (state->WaitStatus == Kernel::System::Processes::ThreadManagerStatus::Success)
			++state->CompletedWaits;
	}

	void ThreadEventSignalDiagnosticEntry(VOID_PTR argument)
	{
		auto* state = static_cast<ThreadEventDiagnosticState*>(argument);
		if (state == nullptr || state->Event == nullptr || state->WaiterCount == 0)
			return;
		for (UINTN waiterIndex = 0; waiterIndex < state->WaiterCount; ++waiterIndex)
		{
			for (;;)
			{
				Kernel::System::Processes::KernelThreadInformation information{};
				state->QueryStatus = Kernel::System::Processes::ThreadManager::GetInformation(
					state->WaiterIds[waiterIndex], &information);
				if (state->QueryStatus != Kernel::System::Processes::ThreadManagerStatus::Success)
					return;
				if (information.State == Kernel::System::Processes::KernelThreadState::Blocked)
					break;
				state->QueryStatus = Kernel::System::Processes::ThreadManager::Yield();
				if (state->QueryStatus != Kernel::System::Processes::ThreadManagerStatus::Success)
					return;
			}
		}
		state->SignalStatus = Kernel::System::Processes::ThreadManager::SignalEvent(*state->Event);
	}

	void NoopThreadDiagnosticEntry(VOID_PTR)
	{}

	struct ProcessThreadDiagnosticState
	{
		Kernel::System::Processes::ProcessId ExpectedProcessId = 0;
		Kernel::System::Processes::ProcessId ActualProcessId = 0;
		Kernel::System::Processes::ThreadManagerStatus QueryStatus =
			Kernel::System::Processes::ThreadManagerStatus::InvalidState;
		UINT64 KernelRoot = 0;
		UINT64 ActiveRoot = 0;
	};

	void ProcessThreadDiagnosticEntry(VOID_PTR argument)
	{
		auto* state = static_cast<ProcessThreadDiagnosticState*>(argument);
		if (state == nullptr)
			return;
		state->QueryStatus = Kernel::System::Processes::ThreadManager::GetCurrentProcessId(
			&state->ActualProcessId);
		state->ActiveRoot = Kernel::Memory::VirtualMemoryManager::GetCurrentPageTableRoot();
	}

	constexpr UINTN WorkQueueGateCount = 2;
	constexpr UINTN WorkQueueCompletionWaiterCount = 4;
	constexpr UINTN WorkQueueNormalCount = 26;
	constexpr UINTN WorkQueueRecoveryCount = Kernel::System::Synchronization::KernelWorkQueue::ReservedRecoveryCapacity;
	constexpr Kernel::System::Synchronization::KernelWorkOwnerId WorkQueueGateOwner = 0x1001;
	constexpr Kernel::System::Synchronization::KernelWorkOwnerId WorkQueueNormalOwner = 0x2001;
	constexpr Kernel::System::Synchronization::KernelWorkOwnerId WorkQueueCancelOwner = 0x2002;
	constexpr Kernel::System::Synchronization::KernelWorkOwnerId WorkQueueRecoveryOwner = 0x3001;
	constexpr Kernel::System::Synchronization::KernelWorkOwnerId WorkQueueWakeOwner = 0x4001;
	constexpr Kernel::System::Synchronization::KernelWorkOwnerId WorkQueueShutdownOwner = 0x5001;

	struct WorkQueueDiagnosticState;

	struct WorkQueueGateContext
	{
		WorkQueueDiagnosticState* State = nullptr;
		UINTN Index = 0;
	};

	struct WorkQueueJobContext
	{
		WorkQueueDiagnosticState* State = nullptr;
		UINT32 Id = 0;
	};

	struct WorkQueueCompletionWaiterContext
	{
		Kernel::System::Synchronization::KernelWorkOwnerId Owner = 0;
		Kernel::System::Synchronization::KernelWorkHandle Handle{};
		Kernel::System::Synchronization::KernelWorkQueueStatus Status =
			Kernel::System::Synchronization::KernelWorkQueueStatus::InvalidState;
		Kernel::System::Synchronization::KernelWorkResult Result{};
		Kernel::System::Processes::KernelEvent Started{};
		Kernel::System::Processes::KernelEvent Finished{};
		Kernel::System::Processes::KernelThreadId ThreadId = 0;
		UINT64 DeadlineTicks = 0;
	};

	struct WorkQueueDiagnosticState
	{
		Kernel::System::Synchronization::KernelWorkQueueStatus InitializeStatus =
			Kernel::System::Synchronization::KernelWorkQueueStatus::InvalidState;
		Kernel::System::Synchronization::KernelWorkQueueStatus ShutdownRequestStatus =
			Kernel::System::Synchronization::KernelWorkQueueStatus::InvalidState;
		Kernel::System::Synchronization::KernelWorkQueueStatus QuiescenceStatus =
			Kernel::System::Synchronization::KernelWorkQueueStatus::InvalidState;
		Kernel::System::Synchronization::KernelWorkQueueStatus FinalizeStatus =
			Kernel::System::Synchronization::KernelWorkQueueStatus::InvalidState;
		Kernel::System::Processes::KernelEvent GateReady[WorkQueueGateCount]{};
		Kernel::System::Processes::KernelEvent GateRelease[WorkQueueGateCount]{};
		Kernel::System::Processes::KernelEvent CompletionHookReached{};
		Kernel::System::Processes::KernelEvent CompletionHookRelease{};
		WorkQueueGateContext GateContexts[WorkQueueGateCount]{};
		WorkQueueCompletionWaiterContext CompletionWaiters[WorkQueueCompletionWaiterCount]{};
		Kernel::System::Synchronization::KernelWorkHandle GateHandles[WorkQueueGateCount]{};
		Kernel::System::Synchronization::KernelWorkHandle NormalHandles[WorkQueueNormalCount]{};
		Kernel::System::Synchronization::KernelWorkHandle RecoveryHandles[WorkQueueRecoveryCount]{};
		Kernel::System::Synchronization::KernelWorkHandle WakeHandle{};
		Kernel::System::Synchronization::KernelWorkHandle ShutdownHandle{};
		WorkQueueJobContext NormalContexts[WorkQueueNormalCount]{};
		WorkQueueJobContext RecoveryContexts[WorkQueueRecoveryCount]{};
		WorkQueueJobContext WakeContext{};
		WorkQueueJobContext ShutdownContext{};
		volatile long CallbackContextPassed = 1;
		volatile long CallbackOperationsPassed = 1;
		volatile long OrderCount = 0;
		volatile long WorkOrder[Kernel::System::Synchronization::KernelWorkQueue::Capacity]{};
		volatile long ExecutionCounts[Kernel::System::Synchronization::KernelWorkQueue::Capacity]{};
		BOOLEAN AdmissionPassed = FALSE;
		BOOLEAN InterruptSubmissionPassed = FALSE;
		BOOLEAN CancellationPassed = FALSE;
		BOOLEAN StarvationPassed = FALSE;
		BOOLEAN PriorityAndFifoPassed = FALSE;
		BOOLEAN WakeupPassed = FALSE;
		BOOLEAN CompletionWaitersPassed = FALSE;
		BOOLEAN CompletionWaitersCleaned = FALSE;
		BOOLEAN ShutdownCancellationPassed = FALSE;
		BOOLEAN GateReleaseSignalsPassed = FALSE;
		BOOLEAN CleanupPassed = FALSE;
	};

	long IncrementDiagnosticCounter(volatile long* value)
	{
		long observed = static_cast<long>(Kernel::System::Synchronization::Preemption::Load(value));
		for (;;)
		{
			const long previous = Kernel::System::Synchronization::Preemption::CompareExchange(
				value, observed + 1, observed);
			if (previous == observed)
				return observed + 1;
			observed = static_cast<long>(Kernel::System::Synchronization::Preemption::Load(value));
		}
	}

	BOOLEAN WaitUntilWorkQueueDeadline(UINT64 deadlineTicks)
	{
		for (;;)
		{
			UINT64 currentTicks = 0;
			if (Kernel::System::Time::KernelClock::ReadMonotonicTicks(&currentTicks) !=
				Kernel::System::Time::MonotonicClockStatus::Success)
				return FALSE;
			if (currentTicks >= deadlineTicks)
				return TRUE;
			if (Kernel::System::Processes::ThreadManager::Yield() !=
				Kernel::System::Processes::ThreadManagerStatus::Success)
				return FALSE;
		}
	}

	BOOLEAN MakeWorkQueueDiagnosticDeadline(UINT64* deadlineTicks)
	{
		Kernel::System::Time::MonotonicClockReading reading{};
		return deadlineTicks != nullptr &&
			Kernel::System::Time::KernelClock::ReadMonotonicClock(&reading) ==
				Kernel::System::Time::MonotonicClockStatus::Success &&
			Kernel::System::Time::KernelClock::ComputeDeadlineTicks(reading, 5000, deadlineTicks) ==
				Kernel::System::Time::MonotonicClockStatus::Success;
	}

	BOOLEAN WorkQueueCallbackContextIsValid()
	{
		const Kernel::System::Synchronization::Preemption::State state =
			Kernel::System::Synchronization::Preemption::GetState();
		return state.AccountingValid && state.Context ==
			Kernel::System::Synchronization::Preemption::ExecutionContext::PassiveThread &&
			state.DisableDepth == 0 && state.InterruptNesting == 0;
	}

	void RecordWorkQueueCallbackContext(WorkQueueDiagnosticState& state)
	{
		if (!WorkQueueCallbackContextIsValid())
			Kernel::System::Synchronization::Preemption::Store(&state.CallbackContextPassed, 0);
	}

	void VerifyWorkQueueCallbackUnlocked(WorkQueueDiagnosticState& state)
	{
		Kernel::System::Synchronization::KernelWorkQueueStatistics statistics{};
		if (Kernel::System::Synchronization::KernelWorkQueue::GetStatistics(&statistics) !=
			Kernel::System::Synchronization::KernelWorkQueueStatus::Success)
			Kernel::System::Synchronization::Preemption::Store(&state.CallbackOperationsPassed, 0);
	}

	Kernel::System::Synchronization::KernelWorkOwnerId GetNormalWorkOwner(UINTN index)
	{
		return index >= 1 && index <= 3 ? WorkQueueCancelOwner : WorkQueueNormalOwner;
	}

	Kernel::System::Synchronization::KernelWorkQueueStatus WorkQueueGateCallback(VOID_PTR argument)
	{
		auto* context = static_cast<WorkQueueGateContext*>(argument);
		if (context == nullptr || context->State == nullptr || context->Index >= WorkQueueGateCount)
			return Kernel::System::Synchronization::KernelWorkQueueStatus::InvalidParameters;
		RecordWorkQueueCallbackContext(*context->State);
		VerifyWorkQueueCallbackUnlocked(*context->State);
		if (Kernel::System::Processes::ThreadManager::SignalEvent(
			context->State->GateReady[context->Index]) !=
			Kernel::System::Processes::ThreadManagerStatus::Success)
		{
			Kernel::System::Synchronization::Preemption::Store(
				&context->State->CallbackOperationsPassed, 0);
			return Kernel::System::Synchronization::KernelWorkQueueStatus::SynchronizationFailure;
		}
		return Kernel::System::Processes::ThreadManager::WaitForEvent(
			context->State->GateRelease[context->Index]) ==
			Kernel::System::Processes::ThreadManagerStatus::Success
			? Kernel::System::Synchronization::KernelWorkQueueStatus::Success
			: Kernel::System::Synchronization::KernelWorkQueueStatus::SynchronizationFailure;
	}

	Kernel::System::Synchronization::KernelWorkQueueStatus WorkQueueJobCallback(VOID_PTR argument)
	{
		auto* context = static_cast<WorkQueueJobContext*>(argument);
		if (context == nullptr || context->State == nullptr ||
			context->Id >= Kernel::System::Synchronization::KernelWorkQueue::Capacity)
			return Kernel::System::Synchronization::KernelWorkQueueStatus::InvalidParameters;
		WorkQueueDiagnosticState& state = *context->State;
		RecordWorkQueueCallbackContext(state);
		VerifyWorkQueueCallbackUnlocked(state);
		if (IncrementDiagnosticCounter(&state.ExecutionCounts[context->Id]) != 1)
			Kernel::System::Synchronization::Preemption::Store(&state.CallbackOperationsPassed, 0);
		const long orderIndex = IncrementDiagnosticCounter(&state.OrderCount) - 1;
		if (orderIndex < 0 || static_cast<UINTN>(orderIndex) >=
			Kernel::System::Synchronization::KernelWorkQueue::Capacity)
			Kernel::System::Synchronization::Preemption::Store(&state.CallbackOperationsPassed, 0);
		else
			state.WorkOrder[orderIndex] = static_cast<long>(context->Id);
		return Kernel::System::Synchronization::KernelWorkQueueStatus::Success;
	}

	BOOLEAN WaitForWorkQueueEvent(Kernel::System::Processes::KernelEvent& event)
	{
		UINT64 deadlineTicks = 0;
		return MakeWorkQueueDiagnosticDeadline(&deadlineTicks) &&
			Kernel::System::Processes::ThreadManager::WaitForEventUntil(event, deadlineTicks) ==
				Kernel::System::Processes::ThreadManagerStatus::Success;
	}

	BOOLEAN WaitForWorkQueueItem(Kernel::System::Synchronization::KernelWorkOwnerId owner,
		Kernel::System::Synchronization::KernelWorkHandle handle,
		Kernel::System::Synchronization::KernelWorkItemState expectedState,
		Kernel::System::Synchronization::KernelWorkQueueStatus expectedStatus)
	{
		UINT64 deadlineTicks = 0;
		Kernel::System::Synchronization::KernelWorkResult result{};
		return MakeWorkQueueDiagnosticDeadline(&deadlineTicks) &&
			Kernel::System::Synchronization::KernelWorkQueue::WaitForCompletion(
				owner, handle, deadlineTicks, &result) ==
				Kernel::System::Synchronization::KernelWorkQueueStatus::Success &&
			result.State == expectedState && result.Status == expectedStatus;
	}

	BOOLEAN WaitForKernelThreadBlocked(Kernel::System::Processes::KernelThreadId threadId)
	{
		UINT64 deadlineTicks = 0;
		if (threadId == 0 || !MakeWorkQueueDiagnosticDeadline(&deadlineTicks))
			return FALSE;
		for (;;)
		{
			Kernel::System::Processes::KernelThreadInformation information{};
			if (Kernel::System::Processes::ThreadManager::GetInformation(threadId, &information) !=
				Kernel::System::Processes::ThreadManagerStatus::Success)
				return FALSE;
			if (information.State == Kernel::System::Processes::KernelThreadState::Blocked)
				return TRUE;
			UINT64 currentTicks = 0;
			if (Kernel::System::Time::KernelClock::ReadMonotonicTicks(&currentTicks) !=
				Kernel::System::Time::MonotonicClockStatus::Success || currentTicks >= deadlineTicks ||
				Kernel::System::Processes::ThreadManager::Yield() !=
					Kernel::System::Processes::ThreadManagerStatus::Success)
				return FALSE;
		}
	}

	void WorkQueueCompletionWaitRegistrationHook(VOID_PTR argument)
	{
		auto* state = static_cast<WorkQueueDiagnosticState*>(argument);
		if (state == nullptr || Kernel::System::Processes::ThreadManager::SignalEvent(
			state->CompletionHookReached) != Kernel::System::Processes::ThreadManagerStatus::Success ||
			Kernel::System::Processes::ThreadManager::WaitForEvent(state->CompletionHookRelease) !=
				Kernel::System::Processes::ThreadManagerStatus::Success)
		{
			if (state != nullptr)
				state->CompletionWaitersPassed = FALSE;
		}
	}

	void WorkQueueCompletionWaiterEntry(VOID_PTR argument)
	{
		auto* waiter = static_cast<WorkQueueCompletionWaiterContext*>(argument);
		if (waiter == nullptr)
			return;
		if (Kernel::System::Processes::ThreadManager::SignalEvent(waiter->Started) ==
			Kernel::System::Processes::ThreadManagerStatus::Success)
			waiter->Status = Kernel::System::Synchronization::KernelWorkQueue::WaitForCompletion(
				waiter->Owner, waiter->Handle, waiter->DeadlineTicks, &waiter->Result);
		if (Kernel::System::Processes::ThreadManager::SignalEvent(waiter->Finished) !=
			Kernel::System::Processes::ThreadManagerStatus::Success)
			waiter->Status = Kernel::System::Synchronization::KernelWorkQueueStatus::SynchronizationFailure;
	}

	BOOLEAN StartWorkQueueCompletionWaiter(WorkQueueCompletionWaiterContext& waiter,
		Kernel::System::Synchronization::KernelWorkOwnerId owner,
		Kernel::System::Synchronization::KernelWorkHandle handle)
	{
		waiter.Owner = owner;
		waiter.Handle = handle;
		return MakeWorkQueueDiagnosticDeadline(&waiter.DeadlineTicks) &&
			Kernel::System::Processes::ThreadManager::CreateKernelThread(
				&WorkQueueCompletionWaiterEntry, &waiter, &waiter.ThreadId) ==
				Kernel::System::Processes::ThreadManagerStatus::Success &&
			WaitForWorkQueueEvent(waiter.Started) && WaitForKernelThreadBlocked(waiter.ThreadId);
	}

	BOOLEAN WaitForWorkQueueRecordState(Kernel::System::Synchronization::KernelWorkOwnerId owner,
		Kernel::System::Synchronization::KernelWorkHandle handle,
		Kernel::System::Synchronization::KernelWorkItemState expectedState)
	{
		UINT64 deadlineTicks = 0;
		if (!MakeWorkQueueDiagnosticDeadline(&deadlineTicks))
			return FALSE;
		for (;;)
		{
			Kernel::System::Synchronization::KernelWorkResult result{};
			if (Kernel::System::Synchronization::KernelWorkQueue::Query(owner, handle, &result) !=
				Kernel::System::Synchronization::KernelWorkQueueStatus::Success)
				return FALSE;
			if (result.State == expectedState)
				return TRUE;
			UINT64 currentTicks = 0;
			if (Kernel::System::Time::KernelClock::ReadMonotonicTicks(&currentTicks) !=
				Kernel::System::Time::MonotonicClockStatus::Success || currentTicks >= deadlineTicks ||
				Kernel::System::Processes::ThreadManager::Yield() !=
					Kernel::System::Processes::ThreadManagerStatus::Success)
				return FALSE;
		}
	}

	BOOLEAN JoinWorkQueueCompletionWaiter(WorkQueueCompletionWaiterContext& waiter,
		Kernel::System::Synchronization::KernelWorkItemState expectedState)
	{
		if (waiter.ThreadId == 0)
			return TRUE;
		const BOOLEAN finished = WaitForWorkQueueEvent(waiter.Finished);
		const BOOLEAN resultPassed = finished && waiter.Status ==
			Kernel::System::Synchronization::KernelWorkQueueStatus::Success &&
			waiter.Result.State == expectedState;
		const auto joinStatus = Kernel::System::Processes::ThreadManager::Join(waiter.ThreadId);
		if (joinStatus != Kernel::System::Processes::ThreadManagerStatus::Success)
			return FALSE;
		const auto releaseStatus = Kernel::System::Processes::ThreadManager::Release(waiter.ThreadId);
		if (releaseStatus != Kernel::System::Processes::ThreadManagerStatus::Success)
			return FALSE;
		waiter.ThreadId = 0;
		return resultPassed;
	}

	BOOLEAN RunWorkQueueCompletionWaiterDiagnostic(WorkQueueDiagnosticState& state)
	{
		using namespace Kernel::System::Synchronization;
		state.CompletionWaitersPassed = TRUE;
		BOOLEAN passed = KernelWorkQueue::SetWaitRegistrationHookForTesting(
			&WorkQueueCompletionWaitRegistrationHook, &state) == KernelWorkQueueStatus::Success &&
			StartWorkQueueCompletionWaiter(state.CompletionWaiters[0], WorkQueueGateOwner,
				state.GateHandles[0]) &&
			StartWorkQueueCompletionWaiter(state.CompletionWaiters[1], WorkQueueGateOwner,
				state.GateHandles[0]);
		Kernel::System::Time::MonotonicClockReading reading{};
		if (passed)
			passed = Kernel::System::Time::KernelClock::ReadMonotonicClock(&reading) ==
				Kernel::System::Time::MonotonicClockStatus::Success &&
				Kernel::System::Time::KernelClock::ComputeDeadlineTicks(reading, 100,
					&state.CompletionWaiters[0].DeadlineTicks) ==
				Kernel::System::Time::MonotonicClockStatus::Success;
		if (passed)
			passed = WaitForWorkQueueEvent(state.CompletionHookReached) &&
				Kernel::System::Processes::ThreadManager::SignalEvent(state.GateRelease[0]) ==
					Kernel::System::Processes::ThreadManagerStatus::Success &&
				WaitForWorkQueueRecordState(WorkQueueGateOwner, state.GateHandles[0],
					KernelWorkItemState::Completed) &&
				StartWorkQueueCompletionWaiter(state.CompletionWaiters[2], WorkQueueGateOwner,
					state.GateHandles[1]) &&
				WaitUntilWorkQueueDeadline(state.CompletionWaiters[0].DeadlineTicks);
		const auto hookReleaseStatus = Kernel::System::Processes::ThreadManager::SignalEvent(
			state.CompletionHookRelease);
		if (hookReleaseStatus != Kernel::System::Processes::ThreadManagerStatus::Success)
			passed = FALSE;
		passed = JoinWorkQueueCompletionWaiter(state.CompletionWaiters[0], KernelWorkItemState::Completed) && passed;
		passed = JoinWorkQueueCompletionWaiter(state.CompletionWaiters[1], KernelWorkItemState::Completed) && passed;
		KernelWorkQueue::SetWaitRegistrationHookForTesting(nullptr, nullptr);
		state.CompletionWaitersPassed = state.CompletionWaitersPassed && passed;
		return passed;
	}

	BOOLEAN WaitForIdleWorkQueueWorker()
	{
		UINT64 deadlineTicks = 0;
		if (!MakeWorkQueueDiagnosticDeadline(&deadlineTicks))
			return FALSE;
		for (;;)
		{
			Kernel::System::Synchronization::KernelWorkQueueStatistics statistics{};
			if (Kernel::System::Synchronization::KernelWorkQueue::GetStatistics(&statistics) !=
				Kernel::System::Synchronization::KernelWorkQueueStatus::Success)
				return FALSE;
			if (statistics.IdleWorkerCount != 0)
				return TRUE;
			UINT64 currentTicks = 0;
			if (Kernel::System::Time::KernelClock::ReadMonotonicTicks(&currentTicks) !=
				Kernel::System::Time::MonotonicClockStatus::Success || currentTicks >= deadlineTicks ||
				Kernel::System::Processes::ThreadManager::Yield() !=
					Kernel::System::Processes::ThreadManagerStatus::Success)
				return FALSE;
		}
	}

	Kernel::System::Synchronization::KernelWorkQueueStatus SubmitWorkQueueJobFromSyntheticInterrupt(
		BOOLEAN useInterruptSubmission,
		Kernel::System::Synchronization::KernelWorkOwnerId owner,
		Kernel::System::Synchronization::KernelWorkPriority priority,
		Kernel::System::Synchronization::KernelWorkCallback callback, VOID_PTR context,
		Kernel::System::Synchronization::KernelWorkHandle* handle)
	{
		using namespace Kernel::System::Synchronization;
		using Kernel::System::Architecture::CpuArchitecture;
		using Kernel::System::Architecture::CpuArchitectureStatus;
		using Kernel::System::Architecture::CpuInterruptState;
		CpuInterruptState savedInterruptState{};
		if (CpuArchitecture::SaveAndDisableInterrupts(&savedInterruptState) != CpuArchitectureStatus::Success)
			return KernelWorkQueueStatus::SynchronizationFailure;
		KernelWorkQueueStatus submitStatus = KernelWorkQueueStatus::InvalidExecutionContext;
		{
			Preemption::InterruptScope interruptScope;
			Preemption::ExecutionContextScope contextScope(
				Preemption::ExecutionContext::MaskableInterrupt, savedInterruptState.Value);
			if (contextScope.Active())
				submitStatus = useInterruptSubmission
					? KernelWorkQueue::SubmitFromInterrupt(owner, priority, callback, context, handle)
					: KernelWorkQueue::Submit(owner, priority, callback, context, handle);
		}
		return CpuArchitecture::RestoreInterrupts(savedInterruptState) == CpuArchitectureStatus::Success
			? submitStatus : KernelWorkQueueStatus::SynchronizationFailure;
	}

	BOOLEAN ReleaseWorkQueueHandle(Kernel::System::Synchronization::KernelWorkOwnerId owner,
		Kernel::System::Synchronization::KernelWorkHandle& handle)
	{
		if (handle.Generation == 0)
			return TRUE;
		Kernel::System::Synchronization::KernelWorkResult result{};
		if (Kernel::System::Synchronization::KernelWorkQueue::Query(owner, handle, &result) !=
			Kernel::System::Synchronization::KernelWorkQueueStatus::Success)
			return FALSE;
		if (result.State != Kernel::System::Synchronization::KernelWorkItemState::Completed &&
			result.State != Kernel::System::Synchronization::KernelWorkItemState::Cancelled &&
			result.State != Kernel::System::Synchronization::KernelWorkItemState::Failed)
			return FALSE;
		if (Kernel::System::Synchronization::KernelWorkQueue::Release(owner, handle) !=
			Kernel::System::Synchronization::KernelWorkQueueStatus::Success)
			return FALSE;
		handle = {};
		return TRUE;
	}

	BOOLEAN RunWorkQueueDiagnosticController(WorkQueueDiagnosticState& state)
	{
		if (state.InitializeStatus == Kernel::System::Synchronization::KernelWorkQueueStatus::Success)
		{
			state.WakeContext = { &state, static_cast<UINT32>(WorkQueueRecoveryCount + WorkQueueNormalCount) };
			Kernel::System::Synchronization::KernelWorkHandle invalidContextHandle{ 0, 1 };
			const auto interruptApiFromThread =
				Kernel::System::Synchronization::KernelWorkQueue::SubmitFromInterrupt(
					WorkQueueWakeOwner, Kernel::System::Synchronization::KernelWorkPriority::Normal,
					&WorkQueueJobCallback, &state.WakeContext, &invalidContextHandle);
			const BOOLEAN interruptHandleCleared = invalidContextHandle.Generation == 0;
			invalidContextHandle = { 0, 1 };
			const auto threadApiFromInterrupt = SubmitWorkQueueJobFromSyntheticInterrupt(FALSE,
				WorkQueueWakeOwner, Kernel::System::Synchronization::KernelWorkPriority::Normal,
				&WorkQueueJobCallback, &state.WakeContext, &invalidContextHandle);
			const BOOLEAN interruptContextValidationPassed = interruptApiFromThread ==
				Kernel::System::Synchronization::KernelWorkQueueStatus::InvalidExecutionContext &&
				interruptHandleCleared && threadApiFromInterrupt ==
				Kernel::System::Synchronization::KernelWorkQueueStatus::InvalidExecutionContext &&
				invalidContextHandle.Generation == 0;
			state.InterruptSubmissionPassed = FALSE;
			state.AdmissionPassed = interruptContextValidationPassed;
			for (UINTN index = 0; index < WorkQueueGateCount; ++index)
			{
				state.GateContexts[index] = { &state, index };
				if (Kernel::System::Synchronization::KernelWorkQueue::Submit(
					WorkQueueGateOwner, Kernel::System::Synchronization::KernelWorkPriority::Normal,
					&WorkQueueGateCallback, &state.GateContexts[index], &state.GateHandles[index]) !=
					Kernel::System::Synchronization::KernelWorkQueueStatus::Success)
					state.AdmissionPassed = FALSE;
			}
			if (state.AdmissionPassed)
				state.AdmissionPassed = WaitForWorkQueueEvent(state.GateReady[0]) &&
					WaitForWorkQueueEvent(state.GateReady[1]);

			for (UINTN index = 0; state.AdmissionPassed && index < WorkQueueNormalCount; ++index)
			{
				state.NormalContexts[index] = { &state, static_cast<UINT32>(WorkQueueRecoveryCount + index) };
				state.AdmissionPassed = Kernel::System::Synchronization::KernelWorkQueue::Submit(
					GetNormalWorkOwner(index), Kernel::System::Synchronization::KernelWorkPriority::Normal,
					&WorkQueueJobCallback, &state.NormalContexts[index], &state.NormalHandles[index]) ==
					Kernel::System::Synchronization::KernelWorkQueueStatus::Success;
			}
			for (UINTN index = 0; state.AdmissionPassed && index < WorkQueueRecoveryCount; ++index)
			{
				state.RecoveryContexts[index] = { &state, static_cast<UINT32>(index) };
				const auto submitStatus = index + 1 == WorkQueueRecoveryCount
					? SubmitWorkQueueJobFromSyntheticInterrupt(TRUE,
						WorkQueueRecoveryOwner, Kernel::System::Synchronization::KernelWorkPriority::Recovery,
						&WorkQueueJobCallback, &state.RecoveryContexts[index], &state.RecoveryHandles[index])
					: Kernel::System::Synchronization::KernelWorkQueue::Submit(
						WorkQueueRecoveryOwner, Kernel::System::Synchronization::KernelWorkPriority::Recovery,
						&WorkQueueJobCallback, &state.RecoveryContexts[index], &state.RecoveryHandles[index]);
				state.AdmissionPassed = submitStatus ==
					Kernel::System::Synchronization::KernelWorkQueueStatus::Success;
				if (index + 1 == WorkQueueRecoveryCount)
					state.InterruptSubmissionPassed = interruptContextValidationPassed && state.AdmissionPassed;
			}

			Kernel::System::Synchronization::KernelWorkHandle overflowHandle{};
			const auto normalOverflowStatus = state.AdmissionPassed
				? Kernel::System::Synchronization::KernelWorkQueue::Submit(
					WorkQueueNormalOwner, Kernel::System::Synchronization::KernelWorkPriority::Normal,
					&WorkQueueJobCallback, &state.WakeContext, &overflowHandle)
				: Kernel::System::Synchronization::KernelWorkQueueStatus::InvalidState;
			const auto recoveryOverflowStatus = state.AdmissionPassed
				? SubmitWorkQueueJobFromSyntheticInterrupt(TRUE,
					WorkQueueRecoveryOwner, Kernel::System::Synchronization::KernelWorkPriority::Recovery,
					&WorkQueueJobCallback, &state.WakeContext, &overflowHandle)
				: Kernel::System::Synchronization::KernelWorkQueueStatus::InvalidState;
			Kernel::System::Synchronization::KernelWorkQueueStatistics statistics{};
			const auto statisticsStatus = Kernel::System::Synchronization::KernelWorkQueue::GetStatistics(&statistics);
			state.StarvationPassed = state.AdmissionPassed && statisticsStatus ==
				Kernel::System::Synchronization::KernelWorkQueueStatus::Success &&
				statistics.LiveWorkerCount == WorkQueueGateCount && statistics.RunningCount == WorkQueueGateCount &&
				statistics.PendingCount == WorkQueueNormalCount + WorkQueueRecoveryCount &&
				statistics.AllocatedCount == Kernel::System::Synchronization::KernelWorkQueue::Capacity &&
				statistics.NormalAllocatedCount == Kernel::System::Synchronization::KernelWorkQueue::Capacity -
					WorkQueueRecoveryCount && statistics.IdleWorkerCount == 0;
			state.AdmissionPassed = state.AdmissionPassed && normalOverflowStatus ==
				Kernel::System::Synchronization::KernelWorkQueueStatus::ReservedCapacity &&
				recoveryOverflowStatus == Kernel::System::Synchronization::KernelWorkQueueStatus::QueueFull &&
				state.InterruptSubmissionPassed &&
				Kernel::System::Synchronization::KernelWorkQueue::Cancel(
					WorkQueueGateOwner, state.GateHandles[0]) ==
					Kernel::System::Synchronization::KernelWorkQueueStatus::Busy &&
				Kernel::System::Synchronization::KernelWorkQueue::Release(
					WorkQueueNormalOwner, state.NormalHandles[0]) ==
					Kernel::System::Synchronization::KernelWorkQueueStatus::Busy;

		Kernel::System::Synchronization::KernelWorkResult wrongOwnerResult{};
		const auto wrongOwnerStatus = state.AdmissionPassed
				? Kernel::System::Synchronization::KernelWorkQueue::Query(
					WorkQueueCancelOwner, state.GateHandles[0], &wrongOwnerResult)
				: Kernel::System::Synchronization::KernelWorkQueueStatus::InvalidState;
			state.AdmissionPassed = state.AdmissionPassed && wrongOwnerStatus ==
				Kernel::System::Synchronization::KernelWorkQueueStatus::InvalidOwner;

			UINTN ownerCancelledCount = 0;
			const auto cancelStatus = state.AdmissionPassed
				? Kernel::System::Synchronization::KernelWorkQueue::Cancel(
					WorkQueueNormalOwner, state.NormalHandles[0])
				: Kernel::System::Synchronization::KernelWorkQueueStatus::InvalidState;
			const auto cancelOwnerStatus = state.AdmissionPassed
				? Kernel::System::Synchronization::KernelWorkQueue::CancelOwner(
					WorkQueueCancelOwner, &ownerCancelledCount)
				: Kernel::System::Synchronization::KernelWorkQueueStatus::InvalidState;
			Kernel::System::Synchronization::KernelWorkResult cancelledResult{};
			const auto cancelledQueryStatus = cancelStatus ==
				Kernel::System::Synchronization::KernelWorkQueueStatus::Success
				? Kernel::System::Synchronization::KernelWorkQueue::Query(
					WorkQueueNormalOwner, state.NormalHandles[0], &cancelledResult)
				: Kernel::System::Synchronization::KernelWorkQueueStatus::InvalidState;
		state.CancellationPassed = state.AdmissionPassed && cancelStatus ==
			Kernel::System::Synchronization::KernelWorkQueueStatus::Success && cancelOwnerStatus ==
			Kernel::System::Synchronization::KernelWorkQueueStatus::Success && ownerCancelledCount == 3 &&
			cancelledQueryStatus == Kernel::System::Synchronization::KernelWorkQueueStatus::Success &&
			cancelledResult.State == Kernel::System::Synchronization::KernelWorkItemState::Cancelled &&
			cancelledResult.Status == Kernel::System::Synchronization::KernelWorkQueueStatus::Cancelled;
		for (UINTN index = 1; state.CancellationPassed && index <= 3; ++index)
		{
			Kernel::System::Synchronization::KernelWorkResult result{};
			state.CancellationPassed = Kernel::System::Synchronization::KernelWorkQueue::Query(
				WorkQueueCancelOwner, state.NormalHandles[index], &result) ==
				Kernel::System::Synchronization::KernelWorkQueueStatus::Success &&
				result.State == Kernel::System::Synchronization::KernelWorkItemState::Cancelled &&
				result.Status == Kernel::System::Synchronization::KernelWorkQueueStatus::Cancelled;
		}
		if (state.CancellationPassed)
		{
			state.CancellationPassed = ReleaseWorkQueueHandle(WorkQueueNormalOwner, state.NormalHandles[0]);
			for (UINTN index = 1; state.CancellationPassed && index <= 3; ++index)
				state.CancellationPassed = ReleaseWorkQueueHandle(
					WorkQueueCancelOwner, state.NormalHandles[index]);
		}

		if (state.AdmissionPassed && state.CancellationPassed &&
			(state.CompletionWaitersPassed = RunWorkQueueCompletionWaiterDiagnostic(state)))
		{
			BOOLEAN workItemsPassed = TRUE;
			for (UINTN index = 0; workItemsPassed && index < WorkQueueRecoveryCount; ++index)
				workItemsPassed = WaitForWorkQueueItem(WorkQueueRecoveryOwner,
					state.RecoveryHandles[index], Kernel::System::Synchronization::KernelWorkItemState::Completed,
					Kernel::System::Synchronization::KernelWorkQueueStatus::Success);
			for (UINTN index = 4; workItemsPassed && index < WorkQueueNormalCount; ++index)
				workItemsPassed = WaitForWorkQueueItem(GetNormalWorkOwner(index), state.NormalHandles[index],
					Kernel::System::Synchronization::KernelWorkItemState::Completed,
					Kernel::System::Synchronization::KernelWorkQueueStatus::Success);
			state.PriorityAndFifoPassed = workItemsPassed &&
				Kernel::System::Synchronization::Preemption::Load(&state.OrderCount) ==
					static_cast<UINT32>(WorkQueueRecoveryCount + WorkQueueNormalCount - 4);
			for (UINTN index = 0; state.PriorityAndFifoPassed && index < WorkQueueRecoveryCount; ++index)
				state.PriorityAndFifoPassed = state.WorkOrder[index] == static_cast<long>(index) &&
					Kernel::System::Synchronization::Preemption::Load(&state.ExecutionCounts[index]) == 1;
			for (UINTN index = 4; state.PriorityAndFifoPassed && index < WorkQueueNormalCount; ++index)
			{
				const UINTN orderIndex = WorkQueueRecoveryCount + index - 4;
				const UINTN workId = WorkQueueRecoveryCount + index;
				state.PriorityAndFifoPassed = state.WorkOrder[orderIndex] == static_cast<long>(workId) &&
					Kernel::System::Synchronization::Preemption::Load(&state.ExecutionCounts[workId]) == 1;
			}
			state.PriorityAndFifoPassed = state.PriorityAndFifoPassed &&
				Kernel::System::Synchronization::Preemption::Load(&state.ExecutionCounts[4]) == 0 &&
				Kernel::System::Synchronization::Preemption::Load(&state.ExecutionCounts[5]) == 0 &&
				Kernel::System::Synchronization::Preemption::Load(&state.ExecutionCounts[6]) == 0 &&
				Kernel::System::Synchronization::Preemption::Load(&state.ExecutionCounts[7]) == 0;

			Kernel::System::Synchronization::KernelWorkQueueStatistics drainedStatistics{};
			const BOOLEAN idleWorkerReady = workItemsPassed && WaitForIdleWorkQueueWorker();
			const BOOLEAN drainedQueue = Kernel::System::Synchronization::KernelWorkQueue::GetStatistics(
				&drainedStatistics) == Kernel::System::Synchronization::KernelWorkQueueStatus::Success &&
				drainedStatistics.LiveWorkerCount == WorkQueueGateCount && drainedStatistics.RunningCount == 1 &&
				drainedStatistics.PendingCount == 0 && drainedStatistics.IdleWorkerCount == 1;
			state.StarvationPassed = state.StarvationPassed && idleWorkerReady && drainedQueue;

			for (UINTN index = 0; state.PriorityAndFifoPassed && index < WorkQueueRecoveryCount; ++index)
				state.PriorityAndFifoPassed = ReleaseWorkQueueHandle(
					WorkQueueRecoveryOwner, state.RecoveryHandles[index]);
			for (UINTN index = 4; state.PriorityAndFifoPassed && index < WorkQueueNormalCount; ++index)
				state.PriorityAndFifoPassed = ReleaseWorkQueueHandle(
					GetNormalWorkOwner(index), state.NormalHandles[index]);
			state.PriorityAndFifoPassed = state.PriorityAndFifoPassed &&
				ReleaseWorkQueueHandle(WorkQueueGateOwner, state.GateHandles[0]);

			if (state.PriorityAndFifoPassed && idleWorkerReady)
			{
				const auto wakeSubmitStatus = Kernel::System::Synchronization::KernelWorkQueue::Submit(
					WorkQueueWakeOwner, Kernel::System::Synchronization::KernelWorkPriority::Normal,
					&WorkQueueJobCallback, &state.WakeContext, &state.WakeHandle);
				state.WakeupPassed = wakeSubmitStatus ==
					Kernel::System::Synchronization::KernelWorkQueueStatus::Success &&
					WaitForWorkQueueItem(WorkQueueWakeOwner, state.WakeHandle,
						Kernel::System::Synchronization::KernelWorkItemState::Completed,
						Kernel::System::Synchronization::KernelWorkQueueStatus::Success) &&
					Kernel::System::Synchronization::Preemption::Load(&state.OrderCount) ==
						static_cast<UINT32>(WorkQueueRecoveryCount + WorkQueueNormalCount - 3) &&
					state.WorkOrder[WorkQueueRecoveryCount + WorkQueueNormalCount - 4] ==
						static_cast<long>(WorkQueueRecoveryCount + WorkQueueNormalCount);
				if (state.WakeupPassed)
				{
					const UINT32 wakeId = static_cast<UINT32>(WorkQueueRecoveryCount + WorkQueueNormalCount);
					const Kernel::System::Synchronization::KernelWorkHandle staleWakeHandle = state.WakeHandle;
					state.WakeupPassed = Kernel::System::Synchronization::Preemption::Load(
						&state.ExecutionCounts[wakeId]) == 1 &&
						ReleaseWorkQueueHandle(WorkQueueWakeOwner, state.WakeHandle);
					Kernel::System::Synchronization::KernelWorkResult staleWakeResult{};
					state.WakeupPassed = state.WakeupPassed &&
						Kernel::System::Synchronization::KernelWorkQueue::Query(
							WorkQueueWakeOwner, staleWakeHandle, &staleWakeResult) ==
						Kernel::System::Synchronization::KernelWorkQueueStatus::InvalidHandle;
				}
			}

			if (state.WakeupPassed &&
				Kernel::System::Processes::ThreadManager::ResetEvent(state.GateReady[0]) ==
				Kernel::System::Processes::ThreadManagerStatus::Success &&
				Kernel::System::Processes::ThreadManager::ResetEvent(state.GateRelease[0]) ==
				Kernel::System::Processes::ThreadManagerStatus::Success)
			{
				const auto secondGateSubmitStatus = Kernel::System::Synchronization::KernelWorkQueue::Submit(
					WorkQueueGateOwner, Kernel::System::Synchronization::KernelWorkPriority::Normal,
					&WorkQueueGateCallback, &state.GateContexts[0], &state.GateHandles[0]);
				state.ShutdownCancellationPassed = secondGateSubmitStatus ==
					Kernel::System::Synchronization::KernelWorkQueueStatus::Success &&
					WaitForWorkQueueEvent(state.GateReady[0]);
				if (state.ShutdownCancellationPassed)
				{
					state.ShutdownContext = { &state, static_cast<UINT32>(WorkQueueRecoveryCount +
						WorkQueueNormalCount + 1) };
					const auto pendingSubmitStatus = Kernel::System::Synchronization::KernelWorkQueue::Submit(
						WorkQueueShutdownOwner, Kernel::System::Synchronization::KernelWorkPriority::Normal,
						&WorkQueueJobCallback, &state.ShutdownContext, &state.ShutdownHandle);
					state.ShutdownCancellationPassed = pendingSubmitStatus ==
						Kernel::System::Synchronization::KernelWorkQueueStatus::Success &&
						StartWorkQueueCompletionWaiter(state.CompletionWaiters[3], WorkQueueShutdownOwner,
							state.ShutdownHandle) &&
						Kernel::System::Synchronization::KernelWorkQueue::RequestShutdown() ==
							Kernel::System::Synchronization::KernelWorkQueueStatus::Success;
					if (state.ShutdownCancellationPassed)
					{
						Kernel::System::Synchronization::KernelWorkResult shutdownResult{};
						state.ShutdownCancellationPassed =
							Kernel::System::Synchronization::KernelWorkQueue::Query(
								WorkQueueShutdownOwner, state.ShutdownHandle, &shutdownResult) ==
								Kernel::System::Synchronization::KernelWorkQueueStatus::Success &&
							shutdownResult.State == Kernel::System::Synchronization::KernelWorkItemState::Cancelled &&
							shutdownResult.Status == Kernel::System::Synchronization::KernelWorkQueueStatus::Cancelled;
					}
				}
			}
		}
		}

		state.GateReleaseSignalsPassed = TRUE;
		for (UINTN index = 0; index < WorkQueueGateCount; ++index)
			state.GateReleaseSignalsPassed = Kernel::System::Processes::ThreadManager::SignalEvent(
				state.GateRelease[index]) == Kernel::System::Processes::ThreadManagerStatus::Success &&
				state.GateReleaseSignalsPassed;
		Kernel::System::Processes::ThreadManager::SignalEvent(state.CompletionHookRelease);
		state.ShutdownRequestStatus = Kernel::System::Synchronization::KernelWorkQueue::RequestShutdown();
		state.CompletionWaitersCleaned = TRUE;
		for (UINTN index = 0; index < WorkQueueCompletionWaiterCount; ++index)
			state.CompletionWaitersCleaned = JoinWorkQueueCompletionWaiter(
				state.CompletionWaiters[index], index == 3
					? Kernel::System::Synchronization::KernelWorkItemState::Cancelled
					: Kernel::System::Synchronization::KernelWorkItemState::Completed) &&
				state.CompletionWaitersCleaned;
		if (state.ShutdownRequestStatus == Kernel::System::Synchronization::KernelWorkQueueStatus::Success)
		{
			UINT64 deadlineTicks = 0;
			state.QuiescenceStatus = MakeWorkQueueDiagnosticDeadline(&deadlineTicks)
				? Kernel::System::Synchronization::KernelWorkQueue::WaitForQuiescence(deadlineTicks)
				: Kernel::System::Synchronization::KernelWorkQueueStatus::SynchronizationFailure;
		}

		BOOLEAN handlesReleased = state.QuiescenceStatus ==
			Kernel::System::Synchronization::KernelWorkQueueStatus::Success;
		if (handlesReleased)
		{
			for (UINTN index = 0; index < WorkQueueGateCount; ++index)
				handlesReleased = ReleaseWorkQueueHandle(WorkQueueGateOwner, state.GateHandles[index]) && handlesReleased;
			for (UINTN index = 0; index < WorkQueueNormalCount; ++index)
				handlesReleased = ReleaseWorkQueueHandle(
					GetNormalWorkOwner(index), state.NormalHandles[index]) && handlesReleased;
			for (UINTN index = 0; index < WorkQueueRecoveryCount; ++index)
				handlesReleased = ReleaseWorkQueueHandle(
					WorkQueueRecoveryOwner, state.RecoveryHandles[index]) && handlesReleased;
			handlesReleased = ReleaseWorkQueueHandle(WorkQueueWakeOwner, state.WakeHandle) && handlesReleased;
			handlesReleased = ReleaseWorkQueueHandle(WorkQueueShutdownOwner, state.ShutdownHandle) && handlesReleased;
		}
		state.FinalizeStatus = handlesReleased
			? Kernel::System::Synchronization::KernelWorkQueue::FinalizeShutdown()
			: Kernel::System::Synchronization::KernelWorkQueueStatus::Busy;
		state.CleanupPassed = state.ShutdownRequestStatus ==
			Kernel::System::Synchronization::KernelWorkQueueStatus::Success && handlesReleased &&
			state.GateReleaseSignalsPassed &&
			state.FinalizeStatus == Kernel::System::Synchronization::KernelWorkQueueStatus::Success &&
			state.CompletionWaitersCleaned;
		return state.InitializeStatus == Kernel::System::Synchronization::KernelWorkQueueStatus::Success &&
			state.AdmissionPassed && state.InterruptSubmissionPassed && state.CancellationPassed && state.StarvationPassed &&
			state.PriorityAndFifoPassed && state.WakeupPassed && state.ShutdownCancellationPassed &&
			state.CompletionWaitersPassed && state.CleanupPassed && Kernel::System::Synchronization::Preemption::Load(
				&state.CallbackContextPassed) != 0 && Kernel::System::Synchronization::Preemption::Load(
				&state.CallbackOperationsPassed) != 0;
	}

	void WorkQueueDiagnosticControllerEntry(VOID_PTR argument)
	{
		auto* state = static_cast<WorkQueueDiagnosticState*>(argument);
		if (state != nullptr)
		{
			state->InitializeStatus = Kernel::System::Synchronization::KernelWorkQueue::Initialize();
			RunWorkQueueDiagnosticController(*state);
		}
	}

	BOOLEAN RunKernelWorkQueueDiagnostics(Console& console)
	{
		WorkQueueDiagnosticState state{};
		Kernel::System::Processes::KernelThreadId controllerId = 0;
		const auto controllerCreateStatus = Kernel::System::Processes::ThreadManager::CreateKernelThread(
			&WorkQueueDiagnosticControllerEntry, &state, &controllerId);
		state.InitializeStatus = controllerCreateStatus ==
			Kernel::System::Processes::ThreadManagerStatus::Success
			? Kernel::System::Synchronization::KernelWorkQueueStatus::InvalidState
			: Kernel::System::Synchronization::KernelWorkQueueStatus::ThreadFailure;
		const auto runStatus = controllerCreateStatus ==
			Kernel::System::Processes::ThreadManagerStatus::Success
			? Kernel::System::Processes::ThreadManager::Run() : controllerCreateStatus;
		Kernel::System::Processes::KernelThreadInformation controllerInfo{};
		const auto controllerInfoStatus = controllerId != 0
			? Kernel::System::Processes::ThreadManager::GetInformation(controllerId, &controllerInfo)
			: Kernel::System::Processes::ThreadManagerStatus::InvalidThread;
		const BOOLEAN controllerTerminated = controllerInfoStatus ==
			Kernel::System::Processes::ThreadManagerStatus::Success &&
			controllerInfo.State == Kernel::System::Processes::KernelThreadState::Terminated;
		const BOOLEAN diagnosticStackMayBeReferenced =
			(controllerCreateStatus == Kernel::System::Processes::ThreadManagerStatus::Success &&
			(!controllerTerminated || (state.InitializeStatus ==
				Kernel::System::Synchronization::KernelWorkQueueStatus::Success &&
				(!state.CleanupPassed || !state.CompletionWaitersCleaned)))) ||
			state.CompletionWaiters[0].ThreadId != 0 || state.CompletionWaiters[1].ThreadId != 0 ||
			state.CompletionWaiters[2].ThreadId != 0 || state.CompletionWaiters[3].ThreadId != 0;
		if (diagnosticStackMayBeReferenced)
		{
			Kernel::System::Synchronization::KernelWorkQueueStatistics queueStatistics{};
			const auto queueStatisticsStatus =
				Kernel::System::Synchronization::KernelWorkQueue::GetStatistics(&queueStatistics);
			Kernel::System::Processes::KernelThreadInformation faultedThreadInfo{};
			const auto faultedThreadInfoStatus =
				Kernel::System::Processes::ThreadManager::GetFaultedThreadForTesting(&faultedThreadInfo);
			WriteResult(console, u8"work queue diagnostic stack state quiescence", u8"FAIL");
			WriteDiagnosticText(console, u8"[KTEST detail] work queue diagnostic run/controller/init/shutdown/quiescence/finalize/cleanup/waiters: ");
			WriteDiagnosticHex64(console, static_cast<UINT64>(runStatus));
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, static_cast<UINT64>(controllerInfoStatus));
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, static_cast<UINT64>(state.InitializeStatus));
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, static_cast<UINT64>(state.ShutdownRequestStatus));
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, static_cast<UINT64>(state.QuiescenceStatus));
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, static_cast<UINT64>(state.FinalizeStatus));
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, state.CleanupPassed ? 1 : 0);
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, state.CompletionWaitersCleaned ? 1 : 0);
			WriteDiagnosticText(console, u8" ");
			WriteDiagnosticHex64(console, static_cast<UINT64>(queueStatisticsStatus));
			WriteDiagnosticText(console, u8" workers/running/allocated/failure=");
			WriteDiagnosticHex64(console, queueStatistics.LiveWorkerCount);
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, queueStatistics.RunningCount);
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, queueStatistics.AllocatedCount);
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, static_cast<UINT64>(queueStatistics.FailureStatus));
			WriteDiagnosticText(console, u8" fault-query/id/state/status=");
			WriteDiagnosticHex64(console, static_cast<UINT64>(faultedThreadInfoStatus));
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, faultedThreadInfo.Id);
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, static_cast<UINT64>(faultedThreadInfo.State));
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, static_cast<UINT64>(faultedThreadInfo.FaultStatus));
			WriteDiagnosticText(console, u8" fault-point/prestate/current-match/async=");
			WriteDiagnosticHex64(console, static_cast<UINT64>(faultedThreadInfo.FaultPoint));
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, static_cast<UINT64>(faultedThreadInfo.StateBeforeFault));
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, faultedThreadInfo.CurrentThreadMatched ? 1 : 0);
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, faultedThreadInfo.WasInterruptPreempted ? 1 : 0);
			WriteDiagnosticText(console, u8" controller/id-state-status=");
			WriteDiagnosticHex64(console, controllerId);
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, static_cast<UINT64>(controllerInfo.State));
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, static_cast<UINT64>(controllerInfo.FaultStatus));
			WriteDiagnosticText(console, u8" stages=admit/irq/cancel/starve/order/wakeup/waiters/shutdown/callbacks=");
			WriteDiagnosticHex64(console, state.AdmissionPassed ? 1 : 0);
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, state.InterruptSubmissionPassed ? 1 : 0);
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, state.CancellationPassed ? 1 : 0);
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, state.StarvationPassed ? 1 : 0);
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, state.PriorityAndFifoPassed ? 1 : 0);
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, state.WakeupPassed ? 1 : 0);
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, state.CompletionWaitersPassed ? 1 : 0);
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, state.ShutdownCancellationPassed ? 1 : 0);
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, Kernel::System::Synchronization::Preemption::Load(
				&state.CallbackContextPassed) != 0 ? 1 : 0);
			WriteDiagnosticText(console, u8" ");
			WriteDiagnosticText(console, u8" waiters/id-state-status=");
			for (const WorkQueueCompletionWaiterContext& waiter : state.CompletionWaiters)
			{
				WriteDiagnosticHex64(console, waiter.ThreadId);
				WriteDiagnosticText(console, u8"/");
				WriteDiagnosticHex64(console, static_cast<UINT64>(waiter.Status));
				WriteDiagnosticText(console, u8"/");
				WriteDiagnosticHex64(console, static_cast<UINT64>(waiter.Result.State));
				WriteDiagnosticText(console, u8"/");
				Kernel::System::Processes::KernelThreadInformation waiterInfo{};
				const auto waiterInfoStatus = Kernel::System::Processes::ThreadManager::GetInformation(
					waiter.ThreadId, &waiterInfo);
				WriteDiagnosticHex64(console, static_cast<UINT64>(waiterInfoStatus));
				WriteDiagnosticText(console, u8"/");
				WriteDiagnosticHex64(console, static_cast<UINT64>(waiterInfo.State));
				WriteDiagnosticText(console, u8"/");
				WriteDiagnosticHex64(console, static_cast<UINT64>(waiterInfo.FaultStatus));
				WriteDiagnosticText(console, u8";");
			}
			WriteDiagnosticText(console, u8"\r\n");
			for (;;)
				Kernel::System::Architecture::CpuArchitecture::Halt();
		}
		const auto controllerReleaseStatus = controllerTerminated
			? Kernel::System::Processes::ThreadManager::Release(controllerId)
			: Kernel::System::Processes::ThreadManagerStatus::InvalidState;
		const BOOLEAN passed = controllerCreateStatus == Kernel::System::Processes::ThreadManagerStatus::Success &&
			runStatus == Kernel::System::Processes::ThreadManagerStatus::Success && controllerTerminated &&
			controllerReleaseStatus == Kernel::System::Processes::ThreadManagerStatus::Success &&
			state.InitializeStatus == Kernel::System::Synchronization::KernelWorkQueueStatus::Success &&
			state.CleanupPassed &&
			Kernel::System::Synchronization::Preemption::Load(&state.CallbackContextPassed) != 0 &&
			Kernel::System::Synchronization::Preemption::Load(&state.CallbackOperationsPassed) != 0 &&
			state.AdmissionPassed && state.InterruptSubmissionPassed && state.CancellationPassed && state.StarvationPassed &&
			state.PriorityAndFifoPassed && state.WakeupPassed && state.ShutdownCancellationPassed;
		const BOOLEAN completionWaitersPassed = state.CompletionWaitersPassed && state.CompletionWaitersCleaned;
		const BOOLEAN finalPassed = passed && completionWaitersPassed;
		WriteResult(console, u8"work queue initialization and bounded recovery admission",
			state.InitializeStatus == Kernel::System::Synchronization::KernelWorkQueueStatus::Success &&
			state.AdmissionPassed ? u8"PASS" : u8"FAIL");
		WriteResult(console, u8"work queue interrupt submission is context-gated and deferred",
			state.InterruptSubmissionPassed && Kernel::System::Synchronization::Preemption::Load(
				&state.CallbackContextPassed) != 0 ? u8"PASS" : u8"FAIL");
		WriteResult(console, u8"work queue owner isolation, cancellation, and handle release",
			state.CancellationPassed ? u8"PASS" : u8"FAIL");
		WriteResult(console, u8"work queue starvation remains bounded while workers are occupied",
			state.StarvationPassed ? u8"PASS" : u8"FAIL");
		WriteResult(console, u8"work queue recovery priority, FIFO order, and exactly-once execution",
			state.PriorityAndFifoPassed && Kernel::System::Synchronization::Preemption::Load(
				&state.CallbackOperationsPassed) != 0 ? u8"PASS" : u8"FAIL");
		WriteResult(console, u8"work queue idle-worker enqueue wakes without losing a signal",
			state.WakeupPassed ? u8"PASS" : u8"FAIL");
		WriteResult(console, u8"work queue callbacks execute in passive thread context",
			Kernel::System::Synchronization::Preemption::Load(&state.CallbackContextPassed) != 0
				? u8"PASS" : u8"FAIL");
		WriteResult(console, u8"work queue shutdown cancels pending work and reaches quiescence",
			state.ShutdownCancellationPassed && state.CleanupPassed ? u8"PASS" : u8"FAIL");
		WriteResult(console, u8"work queue completion supports multiple waiters and isolates unrelated wakeups",
			completionWaitersPassed ? u8"PASS" : u8"FAIL");
		return finalPassed;
	}
}

BOOLEAN RunThreadManagerDiagnostics(Console& console, BOOLEAN& threadExtendedStatePassed)
{
	using namespace Kernel::System::Processes;
	using Kernel::System::Processes::ThreadManager;
	using Kernel::System::Processes::ThreadManagerStatus;
	const BOOLEAN schedulerStackRollbackPassed =
		Kernel::System::Diagnostics::RunSchedulerStackAllocationRollbackDiagnostic(console);
	threadExtendedStatePassed = TRUE;
#if defined(KERNEL_ARCH_X64)
	threadExtendedStatePassed = Kernel::System::Diagnostics::RunThreadExtendedStateDiagnostics(console);
#endif

	ThreadManagerDiagnosticState firstState{}, secondState{};
	KernelThreadId firstId = 0, secondId = 0;
	const ThreadManagerStatus firstCreateStatus = ThreadManager::CreateKernelThread(
		&CooperativeThreadDiagnosticEntry, &firstState, &firstId);
	const ThreadManagerStatus secondCreateStatus = firstCreateStatus == ThreadManagerStatus::Success
		? ThreadManager::CreateKernelThread(&CooperativeThreadDiagnosticEntry, &secondState, &secondId)
		: firstCreateStatus;
	BOOLEAN guardedStacksPassed = TRUE;
#if defined(KERNEL_ARCH_X64)
	KernelThreadStackBoundsForTesting stackBounds[2]{};
	const ThreadManagerStatus firstBoundsStatus = firstId != 0
		? ThreadManager::GetStackBoundsForTesting(firstId, &stackBounds[0]) : firstCreateStatus;
	const ThreadManagerStatus secondBoundsStatus = secondId != 0
		? ThreadManager::GetStackBoundsForTesting(secondId, &stackBounds[1]) : secondCreateStatus;
	UINT64 guardTranslation = 0;
	const auto firstLowerStatus = firstBoundsStatus == ThreadManagerStatus::Success
		? Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(
			stackBounds[0].StackLowerGuardAddress, &guardTranslation)
		: Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
	const auto firstUpperStatus = firstBoundsStatus == ThreadManagerStatus::Success
		? Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(
			stackBounds[0].StackUpperGuardAddress, &guardTranslation)
		: Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
	const auto secondLowerStatus = secondBoundsStatus == ThreadManagerStatus::Success
		? Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(
			stackBounds[1].StackLowerGuardAddress, &guardTranslation)
		: Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
	const auto secondUpperStatus = secondBoundsStatus == ThreadManagerStatus::Success
		? Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(
			stackBounds[1].StackUpperGuardAddress, &guardTranslation)
		: Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
	guardedStacksPassed = firstBoundsStatus == ThreadManagerStatus::Success &&
		secondBoundsStatus == ThreadManagerStatus::Success &&
		stackBounds[0].StackUsableBaseAddress - stackBounds[0].StackLowerGuardAddress ==
			Kernel::Memory::VirtualMemoryPageSize &&
		stackBounds[1].StackUsableBaseAddress - stackBounds[1].StackLowerGuardAddress ==
			Kernel::Memory::VirtualMemoryPageSize &&
		stackBounds[0].StackTopAddress - stackBounds[0].StackUsableBaseAddress ==
			4 * Kernel::Memory::VirtualMemoryPageSize &&
		stackBounds[1].StackTopAddress - stackBounds[1].StackUsableBaseAddress ==
			4 * Kernel::Memory::VirtualMemoryPageSize &&
		stackBounds[0].StackUpperGuardAddress == stackBounds[0].StackTopAddress &&
		stackBounds[1].StackUpperGuardAddress == stackBounds[1].StackTopAddress &&
		(stackBounds[0].StackTopAddress & 15) == 0 && (stackBounds[1].StackTopAddress & 15) == 0 &&
		stackBounds[0].StackExecutionContextReferences == 1 &&
		stackBounds[1].StackExecutionContextReferences == 1 &&
		firstLowerStatus == Kernel::Memory::VirtualMemoryStatus::AddressNotMapped &&
		firstUpperStatus == Kernel::Memory::VirtualMemoryStatus::AddressNotMapped &&
		secondLowerStatus == Kernel::Memory::VirtualMemoryStatus::AddressNotMapped &&
		secondUpperStatus == Kernel::Memory::VirtualMemoryStatus::AddressNotMapped &&
		HasSupervisorWritableNxKernelStack(stackBounds[0].StackUsableBaseAddress, stackBounds[0].StackTopAddress) &&
		HasSupervisorWritableNxKernelStack(stackBounds[1].StackUsableBaseAddress, stackBounds[1].StackTopAddress) &&
		GuardedStackReservationsAreDisjoint(stackBounds[0].StackLowerGuardAddress,
			stackBounds[0].StackUpperGuardAddress, stackBounds[1].StackLowerGuardAddress,
			stackBounds[1].StackUpperGuardAddress);
	WriteResult(console, u8"thread stacks are distinct guarded supervisor RW/NX mappings",
		guardedStacksPassed ? u8"PASS" : u8"FAIL");
#if defined(MYOS_TEST_GUARDED_KERNEL_STACK_FAULT)
	if (guardedStacksPassed)
	{
		WriteDiagnosticText(console, u8"[M03] Triggering isolated lower thread-stack guard fault.\r\n");
		*reinterpret_cast<volatile UINT8*>(static_cast<UINTN>(stackBounds[0].StackLowerGuardAddress)) = 0xA5;
		WriteResult(console, u8"guarded thread-stack fault probe", u8"FAIL");
	}
#endif
#endif
	const ThreadManagerStatus runStatus = firstCreateStatus == ThreadManagerStatus::Success
		? ThreadManager::Run() : firstCreateStatus;
#if defined(KERNEL_ARCH_X64)
	const BOOLEAN stacksReleased = runStatus == ThreadManagerStatus::Success && firstId != 0 && secondId != 0 &&
		ThreadManager::GetStackBoundsForTesting(firstId, &stackBounds[0]) == ThreadManagerStatus::InvalidState &&
		ThreadManager::GetStackBoundsForTesting(secondId, &stackBounds[1]) == ThreadManagerStatus::InvalidState;
	WriteResult(console, u8"thread stacks released after context quiescence",
		stacksReleased ? u8"PASS" : u8"FAIL");
#else
	const BOOLEAN stacksReleased = runStatus == ThreadManagerStatus::Success;
#endif
	const BOOLEAN schedulerStackGuarded =
		Kernel::System::Diagnostics::RunSchedulerStackOwnershipDiagnostic(console);
	KernelThreadInformation firstInformation{}, secondInformation{};
	const ThreadManagerStatus firstInfoStatus = firstId != 0
		? ThreadManager::GetInformation(firstId, &firstInformation) : firstCreateStatus;
	const ThreadManagerStatus secondInfoStatus = secondId != 0
		? ThreadManager::GetInformation(secondId, &secondInformation) : secondCreateStatus;
	const BOOLEAN firstTerminated = firstInfoStatus == ThreadManagerStatus::Success &&
		firstInformation.State == KernelThreadState::Terminated;
	const BOOLEAN secondTerminated = secondInfoStatus == ThreadManagerStatus::Success &&
		secondInformation.State == KernelThreadState::Terminated;
	const ThreadManagerStatus firstRelease = firstTerminated ? ThreadManager::Release(firstId) :
		ThreadManagerStatus::InvalidState;
	const ThreadManagerStatus secondRelease = secondTerminated ? ThreadManager::Release(secondId) :
		ThreadManagerStatus::InvalidState;
	const BOOLEAN yieldPassed = guardedStacksPassed && stacksReleased && schedulerStackGuarded &&
		firstCreateStatus == ThreadManagerStatus::Success && secondCreateStatus == ThreadManagerStatus::Success &&
		runStatus == ThreadManagerStatus::Success && firstTerminated && secondTerminated &&
		firstState.EntryCount == 1 && firstState.ResumeCount == 1 && secondState.EntryCount == 1 &&
		secondState.ResumeCount == 1 && firstState.YieldStatus == ThreadManagerStatus::Success &&
		secondState.YieldStatus == ThreadManagerStatus::Success && firstRelease == ThreadManagerStatus::Success &&
		secondRelease == ThreadManagerStatus::Success;
	WriteResult(console, u8"thread manager cooperative create, yield, and reap",
		yieldPassed ? u8"PASS" : u8"FAIL");
	if (!yieldPassed)
	{
		WriteDiagnosticText(console, u8"[KTEST detail] create/run/statuses=");
		WriteDiagnosticHex64(console, static_cast<UINT64>(firstCreateStatus));
		WriteDiagnosticText(console, u8"/");
		WriteDiagnosticHex64(console, static_cast<UINT64>(secondCreateStatus));
		WriteDiagnosticText(console, u8"/");
		WriteDiagnosticHex64(console, static_cast<UINT64>(runStatus));
		WriteDiagnosticText(console, u8" thread-results=");
		WriteDiagnosticHex64(console, firstState.EntryCount);
		WriteDiagnosticText(console, u8"/");
		WriteDiagnosticHex64(console, firstState.ResumeCount);
		WriteDiagnosticText(console, u8"/");
		WriteDiagnosticHex64(console, static_cast<UINT64>(firstState.YieldStatus));
		WriteDiagnosticText(console, u8"/");
		WriteDiagnosticHex64(console, secondState.EntryCount);
		WriteDiagnosticText(console, u8"/");
		WriteDiagnosticHex64(console, secondState.ResumeCount);
		WriteDiagnosticText(console, u8"/");
		WriteDiagnosticHex64(console, static_cast<UINT64>(secondState.YieldStatus));
		WriteDiagnosticText(console, u8" guards=");
		WriteDiagnosticHex64(console, guardedStacksPassed);
		WriteDiagnosticText(console, u8"/");
		WriteDiagnosticHex64(console, schedulerStackGuarded);
		WriteDiagnosticText(console, u8"\r\n");
	}

	KernelEvent event{};
	ThreadEventDiagnosticState eventState{};
	eventState.Event = &event;
	eventState.WaiterCount = 2;
	KernelThreadId waiterIds[2]{}, signalerId = 0;
	const ThreadManagerStatus waiterCreate = ThreadManager::CreateKernelThread(
		&ThreadEventWaitDiagnosticEntry, &eventState, &waiterIds[0]);
	const ThreadManagerStatus secondWaiterCreate = waiterCreate == ThreadManagerStatus::Success
		? ThreadManager::CreateKernelThread(&ThreadEventWaitDiagnosticEntry, &eventState, &waiterIds[1])
		: waiterCreate;
	const ThreadManagerStatus signalerCreate = secondWaiterCreate == ThreadManagerStatus::Success
		? ThreadManager::CreateKernelThread(&ThreadEventSignalDiagnosticEntry, &eventState, &signalerId)
		: secondWaiterCreate;
	eventState.WaiterIds[0] = waiterIds[0];
	eventState.WaiterIds[1] = waiterIds[1];
	const ThreadManagerStatus eventRun = signalerCreate == ThreadManagerStatus::Success
		? ThreadManager::Run() : signalerCreate;
	KernelThreadInformation waiterInfo[2]{}, signalerInfo{};
	const ThreadManagerStatus waiterInfoStatus = waiterIds[0] ? ThreadManager::GetInformation(waiterIds[0], &waiterInfo[0]) : waiterCreate;
	const ThreadManagerStatus secondWaiterInfoStatus = waiterIds[1] ? ThreadManager::GetInformation(waiterIds[1], &waiterInfo[1]) : secondWaiterCreate;
	const ThreadManagerStatus signalerInfoStatus = signalerId ? ThreadManager::GetInformation(signalerId, &signalerInfo) : signalerCreate;
	const BOOLEAN waitersDone = waiterInfoStatus == ThreadManagerStatus::Success && waiterInfo[0].State == KernelThreadState::Terminated &&
		secondWaiterInfoStatus == ThreadManagerStatus::Success && waiterInfo[1].State == KernelThreadState::Terminated;
	const BOOLEAN signalerDone = signalerInfoStatus == ThreadManagerStatus::Success && signalerInfo.State == KernelThreadState::Terminated;
	const ThreadManagerStatus waiterRelease = waitersDone ? ThreadManager::Release(waiterIds[0]) : ThreadManagerStatus::InvalidState;
	const ThreadManagerStatus secondWaiterRelease = waitersDone ? ThreadManager::Release(waiterIds[1]) : ThreadManagerStatus::InvalidState;
	const ThreadManagerStatus signalerRelease = signalerDone ? ThreadManager::Release(signalerId) : ThreadManagerStatus::InvalidState;
	const ThreadManagerStatus resetEvent = ThreadManager::ResetEvent(event);
	KernelEvent preSignaledEvent{};
	ThreadEventDiagnosticState preSignaledState{};
	preSignaledState.Event = &preSignaledEvent;
	const ThreadManagerStatus preSignal = ThreadManager::SignalEvent(preSignaledEvent);
	KernelThreadId preSignaledId = 0;
	const ThreadManagerStatus preSignaledCreate = preSignal == ThreadManagerStatus::Success
		? ThreadManager::CreateKernelThread(&ThreadEventWaitDiagnosticEntry, &preSignaledState, &preSignaledId)
		: preSignal;
	const ThreadManagerStatus preSignaledRun = preSignaledCreate == ThreadManagerStatus::Success
		? ThreadManager::Run() : preSignaledCreate;
	const ThreadManagerStatus preSignaledRelease = preSignaledRun == ThreadManagerStatus::Success
		? ThreadManager::Release(preSignaledId) : preSignaledRun;
	const BOOLEAN eventPassed = waiterCreate == ThreadManagerStatus::Success &&
		secondWaiterCreate == ThreadManagerStatus::Success && signalerCreate == ThreadManagerStatus::Success &&
		eventRun == ThreadManagerStatus::Success && waitersDone && signalerDone &&
		eventState.QueryStatus == ThreadManagerStatus::Success && eventState.SignalStatus == ThreadManagerStatus::Success &&
		eventState.WaitStatus == ThreadManagerStatus::Success && eventState.CompletedWaits == 2 &&
		waiterRelease == ThreadManagerStatus::Success && secondWaiterRelease == ThreadManagerStatus::Success &&
		signalerRelease == ThreadManagerStatus::Success && resetEvent == ThreadManagerStatus::Success &&
		preSignaledCreate == ThreadManagerStatus::Success && preSignaledRun == ThreadManagerStatus::Success &&
		preSignaledState.WaitStatus == ThreadManagerStatus::Success && preSignaledState.CompletedWaits == 1 &&
		preSignaledRelease == ThreadManagerStatus::Success;
	WriteResult(console, u8"event wait and scheduler wakeup", eventPassed ? u8"PASS" : u8"FAIL");

	struct JoinState { KernelThreadId TargetId = 0; ThreadManagerStatus JoinStatus = ThreadManagerStatus::InvalidState;
		ThreadManagerStatus YieldStatus = ThreadManagerStatus::InvalidState; UINTN TargetCount = 0; UINTN JoinCount = 0; };
	const auto targetEntry = [](VOID_PTR argument) { auto* state = static_cast<JoinState*>(argument);
		if (state) { state->YieldStatus = ThreadManager::Yield(); ++state->TargetCount; } };
	const auto joinerEntry = [](VOID_PTR argument) { auto* state = static_cast<JoinState*>(argument);
		if (state && state->TargetId != 0) { state->JoinStatus = ThreadManager::Join(state->TargetId);
			if (state->JoinStatus == ThreadManagerStatus::Success) ++state->JoinCount; } };
	JoinState joinState{};
	KernelThreadId joinerId = 0, targetId = 0;
	const ThreadManagerStatus joinerCreate = ThreadManager::CreateKernelThread(joinerEntry, &joinState, &joinerId);
	const ThreadManagerStatus targetCreate = joinerCreate == ThreadManagerStatus::Success
		? ThreadManager::CreateKernelThread(targetEntry, &joinState, &targetId) : joinerCreate;
	joinState.TargetId = targetId;
	const ThreadManagerStatus joinRun = joinerCreate == ThreadManagerStatus::Success ? ThreadManager::Run() : joinerCreate;
	KernelThreadInformation joinerInfo{}, targetInfo{};
	const ThreadManagerStatus joinerInfoStatus = joinerId ? ThreadManager::GetInformation(joinerId, &joinerInfo) : joinerCreate;
	const ThreadManagerStatus targetInfoStatus = targetId ? ThreadManager::GetInformation(targetId, &targetInfo) : targetCreate;
	const BOOLEAN joinerDone = joinerInfoStatus == ThreadManagerStatus::Success && joinerInfo.State == KernelThreadState::Terminated;
	const BOOLEAN targetDone = targetInfoStatus == ThreadManagerStatus::Success && targetInfo.State == KernelThreadState::Terminated;
	const ThreadManagerStatus joinerRelease = joinerDone ? ThreadManager::Release(joinerId) : ThreadManagerStatus::InvalidState;
	const ThreadManagerStatus targetRelease = targetDone ? ThreadManager::Release(targetId) : ThreadManagerStatus::InvalidState;
	const BOOLEAN joinPassed = joinerCreate == ThreadManagerStatus::Success && targetCreate == ThreadManagerStatus::Success &&
		joinRun == ThreadManagerStatus::Success && joinerDone && targetDone && joinState.YieldStatus == ThreadManagerStatus::Success &&
		joinState.JoinStatus == ThreadManagerStatus::Success && joinState.TargetCount == 1 && joinState.JoinCount == 1 &&
		joinerRelease == ThreadManagerStatus::Success && targetRelease == ThreadManagerStatus::Success;
	WriteResult(console, u8"thread join waits for target completion", joinPassed ? u8"PASS" : u8"FAIL");

	const ProcessCreateRequest processRequest = { ProcessEnvironment::UserMode, SyscallAbi::NativeMyOS,
		0, 0x4D4F5341524D3634ULL, nullptr, 0 };
	ProcessId processId = 0;
	const ProcessStatus processCreate = ProcessManager::Create(processRequest, &processId);
	ProcessThreadDiagnosticState processState{};
	processState.ExpectedProcessId = processId;
	processState.KernelRoot = Kernel::Memory::VirtualMemoryManager::GetCurrentPageTableRoot();
	KernelThreadId processThreadId = 0;
	const ThreadManagerStatus processThreadCreate = processCreate == ProcessStatus::Success
		? ThreadManager::CreateKernelThreadForProcess(processId, &ProcessThreadDiagnosticEntry,
			&processState, &processThreadId) : ThreadManagerStatus::ProcessFailure;
	const ProcessStatus destroyWhileActive = processThreadCreate == ThreadManagerStatus::Success
		? ProcessManager::Destroy(processId) : processCreate;
	const ThreadManagerStatus processThreadRun = processThreadCreate == ThreadManagerStatus::Success
		? ThreadManager::Run() : processThreadCreate;
	KernelThreadInformation processThreadInfo{};
	const ThreadManagerStatus processThreadInfoStatus = processThreadId
		? ThreadManager::GetInformation(processThreadId, &processThreadInfo) : processThreadCreate;
	const BOOLEAN processThreadDone = processThreadInfoStatus == ThreadManagerStatus::Success &&
		processThreadInfo.State == KernelThreadState::Terminated;
	const ThreadManagerStatus processThreadRelease = processThreadDone
		? ThreadManager::Release(processThreadId) : ThreadManagerStatus::InvalidState;
	const ProcessStatus processDestroy = processCreate == ProcessStatus::Success
		? ProcessManager::Destroy(processId) : processCreate;
	const BOOLEAN processThreadPassed = processCreate == ProcessStatus::Success &&
		processThreadCreate == ThreadManagerStatus::Success && destroyWhileActive == ProcessStatus::ProcessHasThreads &&
		processThreadRun == ThreadManagerStatus::Success && processThreadDone &&
		processState.QueryStatus == ThreadManagerStatus::Success && processState.ActualProcessId == processId &&
		processState.ActiveRoot != 0 && processState.ActiveRoot != processState.KernelRoot &&
		Kernel::Memory::VirtualMemoryManager::GetCurrentPageTableRoot() == processState.KernelRoot &&
		processThreadRelease == ThreadManagerStatus::Success && processDestroy == ProcessStatus::Success;
	WriteResult(console, u8"process-bound thread identity and address-space restore",
		processThreadPassed ? u8"PASS" : u8"FAIL");

	const ThreadManagerStatus stackFailureArmed = ThreadManager::FailNextStackAllocationForTesting();
	KernelThreadId failedStackId = 1;
	const ThreadManagerStatus stackFailureStatus = stackFailureArmed == ThreadManagerStatus::Success
		? ThreadManager::CreateKernelThread(&NoopThreadDiagnosticEntry, nullptr, &failedStackId) : stackFailureArmed;
	const BOOLEAN stackFailurePassed = stackFailureArmed == ThreadManagerStatus::Success &&
		stackFailureStatus == ThreadManagerStatus::OutOfMemory && failedStackId == 0;
	WriteResult(console, u8"failed stack allocation rolls back thread and process ownership",
		stackFailurePassed ? u8"PASS" : u8"FAIL");
	const ThreadManagerStatus contextFailureArmed = ThreadManager::FailNextContextInitializationForTesting();
	KernelThreadId failedContextId = 1;
	const ThreadManagerStatus contextFailureStatus = contextFailureArmed == ThreadManagerStatus::Success
		? ThreadManager::CreateKernelThread(&NoopThreadDiagnosticEntry, nullptr, &failedContextId) : contextFailureArmed;
	const BOOLEAN contextFailurePassed = contextFailureArmed == ThreadManagerStatus::Success &&
		contextFailureStatus == ThreadManagerStatus::ContextFailure && failedContextId == 0;
	WriteResult(console, u8"failed thread context initialization rolls back cleanly",
		contextFailurePassed ? u8"PASS" : u8"FAIL");

	KernelThreadId capacityIds[ThreadManager::MaximumThreadCount]{};
	UINTN capacityCount = 0;
	ThreadManagerStatus capacityCreateStatus = ThreadManagerStatus::Success;
	for (; capacityCount < ThreadManager::MaximumThreadCount; ++capacityCount)
	{
		capacityCreateStatus = ThreadManager::CreateKernelThread(&NoopThreadDiagnosticEntry, nullptr,
			&capacityIds[capacityCount]);
		if (capacityCreateStatus != ThreadManagerStatus::Success)
			break;
		if ((capacityCount + 1) % 8 == 0)
		{
			WriteDiagnosticText(console, u8"[KTEST detail] capacity threads created: ");
			WriteDiagnosticHex64(console, capacityCount + 1);
			WriteDiagnosticText(console, u8"\r\n");
		}
	}
	KernelThreadId overflowId = 0;
	const ThreadManagerStatus overflowStatus = capacityCount == ThreadManager::MaximumThreadCount
		? ThreadManager::CreateKernelThread(&NoopThreadDiagnosticEntry, nullptr, &overflowId)
		: capacityCreateStatus;
	WriteDiagnosticText(console, u8"[KTEST detail] capacity scheduler starting\r\n");
	const ThreadManagerStatus capacityRunStatus = capacityCount != 0 ? ThreadManager::Run() : capacityCreateStatus;
	WriteDiagnosticText(console, u8"[KTEST detail] capacity scheduler status: ");
	WriteDiagnosticHex64(console, static_cast<UINT64>(capacityRunStatus));
	WriteDiagnosticText(console, u8"\r\n");
	BOOLEAN capacityReleasePassed = capacityRunStatus == ThreadManagerStatus::Success;
	for (UINTN index = 0; index < capacityCount; ++index)
	{
		const ThreadManagerStatus releaseStatus = capacityRunStatus == ThreadManagerStatus::Success
			? ThreadManager::Release(capacityIds[index]) : capacityRunStatus;
		capacityReleasePassed = releaseStatus == ThreadManagerStatus::Success && capacityReleasePassed;
		if ((index + 1) % 16 == 0)
			WriteDiagnosticText(console, u8"[KTEST detail] capacity threads released\r\n");
	}
	const BOOLEAN capacityPassed = capacityCount == ThreadManager::MaximumThreadCount &&
		capacityCreateStatus == ThreadManagerStatus::Success &&
		overflowStatus == ThreadManagerStatus::CapacityExceeded && overflowId == 0 && capacityReleasePassed;
	WriteResult(console, u8"thread registry capacity exhaustion and repeated reclamation",
		capacityPassed ? u8"PASS" : u8"FAIL");
	const BOOLEAN workQueuePassed = RunKernelWorkQueueDiagnostics(console);
	return schedulerStackRollbackPassed && yieldPassed && eventPassed && joinPassed &&
		processThreadPassed && stackFailurePassed && contextFailurePassed && capacityPassed && workQueuePassed;
}

}
#endif
