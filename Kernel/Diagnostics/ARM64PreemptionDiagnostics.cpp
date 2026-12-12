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
}
#endif
