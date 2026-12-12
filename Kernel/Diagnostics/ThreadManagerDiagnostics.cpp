#include "ThreadManagerDiagnostics.h"

#if defined(_DEBUG)
#include <KTest/KTest.h>
#include <System/Memory/VirtualMemoryManager.h>
#include <System/Processes/ProcessManager.h>
#include <System/Processes/ThreadManager.h>
#include "ExtendedStateDiagnostics.h"
#include "SchedulerStackDiagnostics.h"

namespace Kernel::System::Diagnostics
{
using Kernel::System::KTest::WriteResult;
namespace
{
	void WriteDiagnosticText(Console& console, const CHAR8* text)
	{
		console.Write(text);
	}

	void WriteDiagnosticHex64(Console& console, UINT64 value)
	{
		static constexpr CHAR8 digits[] = u8"0123456789ABCDEF";
		WriteDiagnosticText(console, u8"0x");
		for (INT32 shift = 60; shift >= 0; shift -= 4)
			console.Write(&digits[(value >> shift) & 0xF], 1);
	}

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
	return schedulerStackRollbackPassed && yieldPassed && eventPassed && joinPassed &&
		processThreadPassed && stackFailurePassed && contextFailurePassed && capacityPassed;
}

}
#endif
