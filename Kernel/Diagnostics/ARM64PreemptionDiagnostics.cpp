#include "ARM64PreemptionDiagnostics.h"

#if defined(_DEBUG) && defined(KERNEL_ARCH_ARM64)
#include <KTest/KTest.h>
#include <System/Interrupts/InterruptArchitecture.h>
#include <System/Processes/ThreadManager.h>

namespace Kernel::System::Diagnostics
{
using Kernel::System::KTest::WriteResult;

namespace
{
struct Arm64TimerPreemptionDiagnosticState
{
	volatile BOOLEAN PeerStarted = FALSE;
	volatile BOOLEAN FirstThreadObservedPeer = FALSE;
	volatile BOOLEAN FirstThreadTimedOut = FALSE;
	volatile UINT64 FirstThreadProgress = 0;
	volatile UINT64 PeerProgress = 0;
};

struct Arm64DeferredPreemptionDiagnosticState
{
	volatile BOOLEAN PeerReady = FALSE;
	volatile BOOLEAN LockHeld = FALSE;
	volatile BOOLEAN LockEverHeld = FALSE;
	volatile BOOLEAN HolderDone = FALSE;
	volatile BOOLEAN HolderTimingPassed = FALSE;
	volatile BOOLEAN PeerTimedOut = FALSE;
	volatile UINT64 PeerProgress = 0;
	volatile UINT64 ProgressWhileHeld = 0;
	volatile UINT64 ProgressAfterRelease = 0;
};

Arm64DeferredPreemptionDiagnosticState g_arm64DeferredPreemptionDiagnosticState{};
Kernel::System::Processes::KernelThreadId g_arm64DeferredPreemptionThreadIds[2]{};

BOOLEAN WaitForArm64DiagnosticTimerTicks(UINT64 durationTicks)
{
	UINT64 startTicks = 0;
	if (Kernel::System::Interrupts::InterruptArchitecture::ReadLocalTimerTicks(&startTicks) !=
		Kernel::System::Interrupts::InterruptArchitectureStatus::Success)
		return FALSE;

	UINT64 currentTicks = startTicks;
	for (UINTN spin = 0; spin < 100000000; ++spin)
	{
		if (Kernel::System::Interrupts::InterruptArchitecture::ReadLocalTimerTicks(&currentTicks) !=
			Kernel::System::Interrupts::InterruptArchitectureStatus::Success)
			return FALSE;
		if (currentTicks >= startTicks && currentTicks - startTicks >= durationTicks)
			return TRUE;
	}
	return FALSE;
}

void Arm64TimerPreemptionFirstThreadEntry(VOID_PTR argument)
{
	auto* state = static_cast<Arm64TimerPreemptionDiagnosticState*>(argument);
	if (state == nullptr)
		return;
	UINT64 startTicks = 0;
	if (Kernel::System::Interrupts::InterruptArchitecture::ReadLocalTimerTicks(&startTicks) !=
		Kernel::System::Interrupts::InterruptArchitectureStatus::Success)
	{
		state->FirstThreadTimedOut = TRUE;
		return;
	}
	UINT64 currentTicks = startTicks;
	for (UINTN spin = 0; spin < 100000000; ++spin)
	{
		++state->FirstThreadProgress;
		if (state->PeerStarted)
		{
			state->FirstThreadObservedPeer = TRUE;
			return;
		}
		if (Kernel::System::Interrupts::InterruptArchitecture::ReadLocalTimerTicks(&currentTicks) !=
			Kernel::System::Interrupts::InterruptArchitectureStatus::Success ||
			(currentTicks >= startTicks && currentTicks - startTicks >= 30))
		{
			state->FirstThreadTimedOut = TRUE;
			return;
		}
	}
	state->FirstThreadTimedOut = TRUE;
}

void Arm64TimerPreemptionPeerThreadEntry(VOID_PTR argument)
{
	auto* state = static_cast<Arm64TimerPreemptionDiagnosticState*>(argument);
	if (state == nullptr)
		return;
	++state->PeerProgress;
	state->PeerStarted = TRUE;
}

void Arm64DeferredPreemptionLockWait(VOID_PTR argument)
{
	auto* state = static_cast<Arm64DeferredPreemptionDiagnosticState*>(argument);
	if (state == nullptr)
		return;
	state->LockHeld = TRUE;
	state->LockEverHeld = TRUE;
	state->HolderTimingPassed = WaitForArm64DiagnosticTimerTicks(3);
	state->ProgressWhileHeld = state->PeerProgress;
	state->LockHeld = FALSE;
}

void Arm64DeferredPreemptionHolderEntry(VOID_PTR argument)
{
	auto* state = static_cast<Arm64DeferredPreemptionDiagnosticState*>(argument);
	if (state == nullptr)
		return;
	for (UINTN spin = 0; spin < 100000000 && !state->PeerReady; ++spin)
		;
	if (!state->PeerReady)
	{
		state->HolderDone = TRUE;
		return;
	}

	const auto lockStatus = Kernel::System::Processes::ThreadManager::RunWithSpinLockForTesting(
		&Arm64DeferredPreemptionLockWait, state);
	if (lockStatus != Kernel::System::Processes::ThreadManagerStatus::Success)
	{
		state->HolderDone = TRUE;
		return;
	}

	UINT64 startTicks = 0;
	UINT64 currentTicks = 0;
	if (Kernel::System::Interrupts::InterruptArchitecture::ReadLocalTimerTicks(&startTicks) ==
		Kernel::System::Interrupts::InterruptArchitectureStatus::Success)
	{
		for (UINTN spin = 0; spin < 100000000 && state->PeerProgress == 0; ++spin)
		{
			if (Kernel::System::Interrupts::InterruptArchitecture::ReadLocalTimerTicks(&currentTicks) !=
				Kernel::System::Interrupts::InterruptArchitectureStatus::Success ||
				(currentTicks >= startTicks && currentTicks - startTicks >= 5))
				break;
		}
	}
	state->ProgressAfterRelease = state->PeerProgress;
	state->HolderDone = TRUE;
}

void Arm64DeferredPreemptionPeerEntry(VOID_PTR argument)
{
	auto* state = static_cast<Arm64DeferredPreemptionDiagnosticState*>(argument);
	if (state == nullptr)
		return;
	state->PeerReady = TRUE;
	for (UINTN spin = 0; spin < 100000000 && !state->HolderDone; ++spin)
	{
		if (state->LockEverHeld && !state->LockHeld)
			++state->PeerProgress;
	}
	if (!state->HolderDone)
		state->PeerTimedOut = TRUE;
}
}

BOOLEAN RunArm64TimerPreemptionDiagnostics(Console& console, BOOLEAN timerAvailable)
{
	using Kernel::System::Processes::KernelThreadId;
	using Kernel::System::Processes::KernelThreadInformation;
	using Kernel::System::Processes::KernelThreadState;
	using Kernel::System::Processes::ThreadManager;
	using Kernel::System::Processes::ThreadManagerStatus;
	if (!timerAvailable)
	{
		WriteResult(console, u8"ARM64 timer preemption interrupts CPU-bound thread", u8"SKIP (timer unavailable)");
		return FALSE;
	}
	Arm64TimerPreemptionDiagnosticState state{};
	KernelThreadId threadIds[2]{};
	const ThreadManagerStatus firstCreateStatus = ThreadManager::CreateKernelThread(
		&Arm64TimerPreemptionFirstThreadEntry, &state, &threadIds[0]);
	const ThreadManagerStatus peerCreateStatus = firstCreateStatus == ThreadManagerStatus::Success
		? ThreadManager::CreateKernelThread(&Arm64TimerPreemptionPeerThreadEntry, &state, &threadIds[1]) : firstCreateStatus;
	const ThreadManagerStatus runStatus = firstCreateStatus == ThreadManagerStatus::Success
		? ThreadManager::Run() : firstCreateStatus;
	BOOLEAN releasePassed = TRUE;
	for (UINTN index = 0; index < 2; ++index)
	{
		if (threadIds[index] == 0)
		{
			releasePassed = FALSE;
			continue;
		}
		KernelThreadInformation information{};
		const ThreadManagerStatus informationStatus = ThreadManager::GetInformation(threadIds[index], &information);
		const ThreadManagerStatus releaseStatus = informationStatus == ThreadManagerStatus::Success &&
			information.State == KernelThreadState::Terminated
			? ThreadManager::Release(threadIds[index]) : ThreadManagerStatus::InvalidState;
		releasePassed = releasePassed && releaseStatus == ThreadManagerStatus::Success;
	}
	const BOOLEAN passed = firstCreateStatus == ThreadManagerStatus::Success &&
		peerCreateStatus == ThreadManagerStatus::Success && runStatus == ThreadManagerStatus::Success &&
		state.FirstThreadProgress != 0 && state.PeerProgress == 1 && state.FirstThreadObservedPeer &&
		!state.FirstThreadTimedOut && releasePassed;
	WriteResult(console, u8"ARM64 timer preemption interrupts CPU-bound thread", passed ? u8"PASS" : u8"FAIL");
	return passed;
}

BOOLEAN RunArm64DeferredPreemptionDiagnostics(Console& console, BOOLEAN timerAvailable)
{
	using Kernel::System::Processes::KernelThreadInformation;
	using Kernel::System::Processes::KernelThreadState;
	using Kernel::System::Processes::ThreadManager;
	using Kernel::System::Processes::ThreadManagerStatus;
	Arm64DeferredPreemptionDiagnosticState& state = g_arm64DeferredPreemptionDiagnosticState;
	if (!timerAvailable)
	{
		WriteResult(console, u8"ARM64 reschedule is deferred while a spinlock is held and honored after release",
			u8"SKIP (timer unavailable)");
		return FALSE;
	}

	const ThreadManagerStatus createStatus = ThreadManager::CreateKernelThread(
		&Arm64DeferredPreemptionHolderEntry, &state, &g_arm64DeferredPreemptionThreadIds[0]);
	const ThreadManagerStatus peerCreateStatus = createStatus == ThreadManagerStatus::Success
		? ThreadManager::CreateKernelThread(&Arm64DeferredPreemptionPeerEntry,
			&state, &g_arm64DeferredPreemptionThreadIds[1]) : createStatus;
	const ThreadManagerStatus runStatus = createStatus == ThreadManagerStatus::Success
		? ThreadManager::Run() : createStatus;
	BOOLEAN releasePassed = TRUE;
	for (UINTN index = 0; index < 2; ++index)
	{
		KernelThreadInformation information{};
		const ThreadManagerStatus informationStatus = g_arm64DeferredPreemptionThreadIds[index] != 0
			? ThreadManager::GetInformation(g_arm64DeferredPreemptionThreadIds[index], &information)
			: ThreadManagerStatus::InvalidThread;
		const ThreadManagerStatus releaseStatus = informationStatus == ThreadManagerStatus::Success &&
			information.State == KernelThreadState::Terminated
			? ThreadManager::Release(g_arm64DeferredPreemptionThreadIds[index]) : ThreadManagerStatus::InvalidState;
		releasePassed = releasePassed && releaseStatus == ThreadManagerStatus::Success;
	}
	const BOOLEAN passed = createStatus == ThreadManagerStatus::Success &&
		peerCreateStatus == ThreadManagerStatus::Success && runStatus == ThreadManagerStatus::Success &&
		releasePassed && state.HolderTimingPassed && state.ProgressWhileHeld == 0 &&
		state.ProgressAfterRelease != 0 && !state.PeerTimedOut;
	WriteResult(console, u8"ARM64 reschedule is deferred while a spinlock is held and honored after release",
		passed ? u8"PASS" : u8"FAIL");
	return passed;
}
}
#endif
