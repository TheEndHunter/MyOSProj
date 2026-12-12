#include "ARM64ThreadDiagnostics.h"

#if defined(_DEBUG) && defined(KERNEL_ARCH_ARM64)
#include <KTest/KTest.h>
#include <System/Memory/VirtualMemoryManager.h>
#include <System/Processes/ThreadManager.h>
#include "SchedulerStackDiagnostics.h"

namespace Kernel::System::Diagnostics
{
using Kernel::System::KTest::WriteDiagnosticHex64;
using Kernel::System::KTest::WriteDiagnosticText;
using Kernel::System::KTest::WriteResult;

namespace
{
struct Arm64ThreadDiagnosticState
{
	UINTN EntryCount[2]{};
	UINTN ResumeCount[2]{};
	BOOLEAN PeerEnteredBeforeResume[2]{};
	Kernel::System::Processes::ThreadManagerStatus YieldStatus[2]
	{
		Kernel::System::Processes::ThreadManagerStatus::InvalidState,
		Kernel::System::Processes::ThreadManagerStatus::InvalidState
	};
};

struct Arm64ThreadDiagnosticArgument
{
	Arm64ThreadDiagnosticState* State = nullptr;
	UINTN ThreadIndex = 0;
};

void Arm64CooperativeThreadDiagnosticEntry(VOID_PTR argument)
{
	auto* threadArgument = static_cast<Arm64ThreadDiagnosticArgument*>(argument);
	if (threadArgument == nullptr || threadArgument->State == nullptr || threadArgument->ThreadIndex > 1)
		return;
	auto& state = *threadArgument->State;
	const UINTN threadIndex = threadArgument->ThreadIndex;
	++state.EntryCount[threadIndex];
	state.YieldStatus[threadIndex] = Kernel::System::Processes::ThreadManager::Yield();
	state.PeerEnteredBeforeResume[threadIndex] = state.EntryCount[threadIndex ^ 1] == 1;
	if (state.YieldStatus[threadIndex] == Kernel::System::Processes::ThreadManagerStatus::Success)
		++state.ResumeCount[threadIndex];
}
}

BOOLEAN RunArm64CooperativeThreadDiagnostics(Console& console)
{
	using Kernel::System::Processes::KernelThreadId;
	using Kernel::System::Processes::KernelThreadInformation;
	using Kernel::System::Processes::KernelThreadState;
	using Kernel::System::Processes::KernelThreadStackBoundsForTesting;
	using Kernel::System::Processes::ThreadManager;
	using Kernel::System::Processes::ThreadManagerStatus;
	const BOOLEAN schedulerStackAllocationRollbackPassed =
		RunSchedulerStackAllocationRollbackDiagnostic(console);

	const ThreadManagerStatus stackFailureArmed = ThreadManager::FailNextStackAllocationForTesting();
	KernelThreadId failedStackThreadId = 1;
	const ThreadManagerStatus stackFailureStatus = stackFailureArmed == ThreadManagerStatus::Success
		? ThreadManager::CreateKernelThread(&Arm64CooperativeThreadDiagnosticEntry, nullptr,
			&failedStackThreadId) : stackFailureArmed;
	const BOOLEAN stackFailurePassed = stackFailureArmed == ThreadManagerStatus::Success &&
		stackFailureStatus == ThreadManagerStatus::OutOfMemory && failedStackThreadId == 0;
	WriteResult(console, u8"ARM64 failed stack allocation rolls back thread state",
		stackFailurePassed ? u8"PASS" : u8"FAIL");

	const ThreadManagerStatus contextFailureArmed = ThreadManager::FailNextContextInitializationForTesting();
	KernelThreadId failedContextThreadId = 1;
	const ThreadManagerStatus contextFailureStatus = contextFailureArmed == ThreadManagerStatus::Success
		? ThreadManager::CreateKernelThread(&Arm64CooperativeThreadDiagnosticEntry, nullptr,
			&failedContextThreadId) : contextFailureArmed;
	const BOOLEAN contextFailurePassed = contextFailureArmed == ThreadManagerStatus::Success &&
		contextFailureStatus == ThreadManagerStatus::ContextFailure && failedContextThreadId == 0;
	WriteResult(console, u8"ARM64 failed context initialization releases guarded stack",
		contextFailurePassed ? u8"PASS" : u8"FAIL");

	Arm64ThreadDiagnosticState state{};
	Arm64ThreadDiagnosticArgument arguments[2] = { { &state, 0 }, { &state, 1 } };
	KernelThreadId threadIds[2]{};
	const ThreadManagerStatus firstCreateStatus = ThreadManager::CreateKernelThread(
		&Arm64CooperativeThreadDiagnosticEntry, &arguments[0], &threadIds[0]);
	const ThreadManagerStatus secondCreateStatus = firstCreateStatus == ThreadManagerStatus::Success
		? ThreadManager::CreateKernelThread(&Arm64CooperativeThreadDiagnosticEntry, &arguments[1], &threadIds[1])
		: firstCreateStatus;
	KernelThreadStackBoundsForTesting stackBounds[2]{};
	const ThreadManagerStatus firstBoundsStatus = threadIds[0] != 0
		? ThreadManager::GetStackBoundsForTesting(threadIds[0], &stackBounds[0]) : firstCreateStatus;
	const ThreadManagerStatus secondBoundsStatus = threadIds[1] != 0
		? ThreadManager::GetStackBoundsForTesting(threadIds[1], &stackBounds[1]) : secondCreateStatus;
	UINT64 translatedGuard = 0;
	const auto firstLowerGuardStatus = firstBoundsStatus == ThreadManagerStatus::Success
		? Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(stackBounds[0].StackLowerGuardAddress,
			&translatedGuard) : Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
	const auto firstUpperGuardStatus = firstBoundsStatus == ThreadManagerStatus::Success
		? Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(stackBounds[0].StackUpperGuardAddress,
			&translatedGuard) : Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
	const auto secondLowerGuardStatus = secondBoundsStatus == ThreadManagerStatus::Success
		? Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(stackBounds[1].StackLowerGuardAddress,
			&translatedGuard) : Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
	const auto secondUpperGuardStatus = secondBoundsStatus == ThreadManagerStatus::Success
		? Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(stackBounds[1].StackUpperGuardAddress,
			&translatedGuard) : Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
	const BOOLEAN guardedThreadStacksPassed = firstBoundsStatus == ThreadManagerStatus::Success &&
		secondBoundsStatus == ThreadManagerStatus::Success &&
		stackBounds[0].StackUsableBaseAddress - stackBounds[0].StackLowerGuardAddress == Kernel::Memory::VirtualMemoryPageSize &&
		stackBounds[0].StackTopAddress - stackBounds[0].StackUsableBaseAddress == 4 * Kernel::Memory::VirtualMemoryPageSize &&
		stackBounds[0].StackUpperGuardAddress == stackBounds[0].StackTopAddress &&
		stackBounds[1].StackUsableBaseAddress - stackBounds[1].StackLowerGuardAddress == Kernel::Memory::VirtualMemoryPageSize &&
		stackBounds[1].StackTopAddress - stackBounds[1].StackUsableBaseAddress == 4 * Kernel::Memory::VirtualMemoryPageSize &&
		stackBounds[1].StackUpperGuardAddress == stackBounds[1].StackTopAddress &&
		stackBounds[0].StackExecutionContextReferences == 1 && stackBounds[1].StackExecutionContextReferences == 1 &&
		firstLowerGuardStatus == Kernel::Memory::VirtualMemoryStatus::AddressNotMapped &&
		firstUpperGuardStatus == Kernel::Memory::VirtualMemoryStatus::AddressNotMapped &&
		secondLowerGuardStatus == Kernel::Memory::VirtualMemoryStatus::AddressNotMapped &&
		secondUpperGuardStatus == Kernel::Memory::VirtualMemoryStatus::AddressNotMapped &&
		HasSupervisorWritableNxKernelStack(stackBounds[0].StackUsableBaseAddress, stackBounds[0].StackTopAddress) &&
		HasSupervisorWritableNxKernelStack(stackBounds[1].StackUsableBaseAddress, stackBounds[1].StackTopAddress) &&
		GuardedStackReservationsAreDisjoint(stackBounds[0].StackLowerGuardAddress, stackBounds[0].StackUpperGuardAddress,
			stackBounds[1].StackLowerGuardAddress, stackBounds[1].StackUpperGuardAddress);
	WriteResult(console, u8"ARM64 thread stacks are distinct, guarded supervisor RW/NX mappings",
		guardedThreadStacksPassed ? u8"PASS" : u8"FAIL");
#if defined(MYOS_TEST_ARM64_GUARDED_KERNEL_STACK_FAULT)
	if (guardedThreadStacksPassed)
	{
		WriteDiagnosticText(console, u8"[M03] ARM64 lower-guard address=");
		WriteDiagnosticHex64(console, stackBounds[0].StackLowerGuardAddress);
		WriteDiagnosticText(console, u8"; triggering isolated lower thread-stack guard fault.\r\n");
		*reinterpret_cast<volatile UINT8*>(static_cast<UINTN>(stackBounds[0].StackLowerGuardAddress)) = 0xA5;
		WriteResult(console, u8"ARM64 guarded thread-stack fault probe", u8"FAIL");
	}
#endif

	const ThreadManagerStatus runStatus = firstCreateStatus == ThreadManagerStatus::Success
		? ThreadManager::Run() : firstCreateStatus;
	const BOOLEAN schedulerStackOwnershipPassed = RunSchedulerStackOwnershipDiagnostic(console);
	const BOOLEAN stacksReleasedAfterQuiescence = threadIds[0] != 0 && threadIds[1] != 0 &&
		ThreadManager::GetStackBoundsForTesting(threadIds[0], &stackBounds[0]) == ThreadManagerStatus::InvalidState &&
		ThreadManager::GetStackBoundsForTesting(threadIds[1], &stackBounds[1]) == ThreadManagerStatus::InvalidState;
	WriteResult(console, u8"ARM64 thread stacks released after context quiescence",
		stacksReleasedAfterQuiescence ? u8"PASS" : u8"FAIL");

	BOOLEAN releasePassed = TRUE;
	for (UINTN index = 0; index < 2; ++index)
	{
		KernelThreadInformation information{};
		const ThreadManagerStatus informationStatus = threadIds[index] != 0
			? ThreadManager::GetInformation(threadIds[index], &information) : ThreadManagerStatus::InvalidThread;
		const ThreadManagerStatus releaseStatus = informationStatus == ThreadManagerStatus::Success &&
			information.State == KernelThreadState::Terminated
			? ThreadManager::Release(threadIds[index]) : ThreadManagerStatus::InvalidState;
		releasePassed = releasePassed && releaseStatus == ThreadManagerStatus::Success;
	}

	const BOOLEAN passed = schedulerStackAllocationRollbackPassed && schedulerStackOwnershipPassed &&
		stackFailurePassed && contextFailurePassed && guardedThreadStacksPassed && stacksReleasedAfterQuiescence &&
		firstCreateStatus == ThreadManagerStatus::Success && secondCreateStatus == ThreadManagerStatus::Success &&
		runStatus == ThreadManagerStatus::Success && state.EntryCount[0] == 1 && state.EntryCount[1] == 1 &&
		state.ResumeCount[0] == 1 && state.ResumeCount[1] == 1 && state.PeerEnteredBeforeResume[0] &&
		state.PeerEnteredBeforeResume[1] && state.YieldStatus[0] == ThreadManagerStatus::Success &&
		state.YieldStatus[1] == ThreadManagerStatus::Success && releasePassed;
	WriteResult(console, u8"ARM64 cooperative thread create/yield/reap", passed ? u8"PASS" : u8"FAIL");
	return passed;
}
}
#endif
