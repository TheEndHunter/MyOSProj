#include "X64PreemptionDiagnostics.h"

#if defined(_DEBUG) && defined(KERNEL_ARCH_X64)
#include <KTest/KTest.h>
#include <System/Interrupts/InterruptArchitecture.h>
#include <System/Processes/ThreadManager.h>
#include "ExtendedStateDiagnostics.h"

extern "C" UINT32 CDECL RunAsyncRegisterDiagnostic(VOID_PTR state, UINTN threadIndex);
extern "C" UINT64 CDECL ReadCpuFlagsX64();

namespace Kernel::System::Diagnostics
{
using Kernel::System::KTest::WriteDiagnosticHex64;
using Kernel::System::KTest::WriteDiagnosticText;
using Kernel::System::KTest::WriteResult;

namespace
{
struct AsyncRegisterDiagnosticState
{
	volatile UINT64 Counts[2]{};
	UINT64 RegisterResults[2]{};
	UINT64 SavedFlags[2]{};
	UINT64 PeerProgressAtFinish[2]{};
	UINT64 StackResults[2]{};
	UINT64 InitialFlags[2]{};
	volatile UINT64 Ready[2]{};
	UINT64 BarrierResults[2]{};
};

static_assert(__builtin_offsetof(AsyncRegisterDiagnosticState, RegisterResults) == 16);
static_assert(__builtin_offsetof(AsyncRegisterDiagnosticState, SavedFlags) == 32);
static_assert(__builtin_offsetof(AsyncRegisterDiagnosticState, PeerProgressAtFinish) == 48);
static_assert(__builtin_offsetof(AsyncRegisterDiagnosticState, StackResults) == 64);
static_assert(__builtin_offsetof(AsyncRegisterDiagnosticState, InitialFlags) == 80);
static_assert(__builtin_offsetof(AsyncRegisterDiagnosticState, Ready) == 96);
static_assert(__builtin_offsetof(AsyncRegisterDiagnosticState, BarrierResults) == 112);

struct AsyncRegisterDiagnosticThreadArgument
{
	AsyncRegisterDiagnosticState* State = nullptr;
	UINTN ThreadIndex = 0;
};

struct DeferredPreemptionDiagnosticState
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

BOOLEAN WaitForAsyncDiagnosticTimerTicks(UINT64 durationTicks)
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

void AsyncRegisterDiagnosticEntry(VOID_PTR argument)
{
	auto* threadArgument = static_cast<AsyncRegisterDiagnosticThreadArgument*>(argument);
	if (threadArgument == nullptr || threadArgument->State == nullptr || threadArgument->ThreadIndex > 1)
		return;
	threadArgument->State->InitialFlags[threadArgument->ThreadIndex] = ReadCpuFlagsX64();
	RunAsyncRegisterDiagnostic(threadArgument->State, threadArgument->ThreadIndex);
}

void DeferredPreemptionLockWait(VOID_PTR argument)
{
	auto* state = static_cast<DeferredPreemptionDiagnosticState*>(argument);
	if (state == nullptr)
		return;
	state->LockHeld = TRUE;
	state->LockEverHeld = TRUE;
	state->HolderTimingPassed = WaitForAsyncDiagnosticTimerTicks(3);
	state->ProgressWhileHeld = state->PeerProgress;
	state->LockHeld = FALSE;
}

void DeferredPreemptionHolderDiagnosticEntry(VOID_PTR argument)
{
	auto* state = static_cast<DeferredPreemptionDiagnosticState*>(argument);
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
		&DeferredPreemptionLockWait, state);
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

void DeferredPreemptionPeerDiagnosticEntry(VOID_PTR argument)
{
	auto* state = static_cast<DeferredPreemptionDiagnosticState*>(argument);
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

BOOLEAN RunX64AsyncPreemptionDiagnostics(Console& console)
{
	using Kernel::System::Processes::KernelThreadId;
	using Kernel::System::Processes::KernelThreadInformation;
	using Kernel::System::Processes::KernelThreadState;
	using Kernel::System::Processes::ThreadManager;
	using Kernel::System::Processes::ThreadManagerStatus;

	AsyncRegisterDiagnosticState registerState{};
	AsyncRegisterDiagnosticThreadArgument registerArguments[2] =
	{
		{ &registerState, 0 },{ &registerState, 1 }
	};
	KernelThreadId registerThreadIds[2]{};
	const ThreadManagerStatus registerCreateStatus = ThreadManager::CreateKernelThread(
		&AsyncRegisterDiagnosticEntry, &registerArguments[0], &registerThreadIds[0]);
	const ThreadManagerStatus registerSecondCreateStatus = registerCreateStatus == ThreadManagerStatus::Success
		? ThreadManager::CreateKernelThread(&AsyncRegisterDiagnosticEntry,
			&registerArguments[1], &registerThreadIds[1]) : registerCreateStatus;
	const ThreadManagerStatus registerRunStatus = registerCreateStatus == ThreadManagerStatus::Success
		? ThreadManager::Run() : registerCreateStatus;
	BOOLEAN registerReleasePassed = TRUE;
	for (UINTN index = 0; index < 2; ++index)
	{
		KernelThreadInformation information{};
		const ThreadManagerStatus informationStatus = registerThreadIds[index] != 0
			? ThreadManager::GetInformation(registerThreadIds[index], &information)
			: ThreadManagerStatus::InvalidThread;
		const ThreadManagerStatus releaseStatus = informationStatus == ThreadManagerStatus::Success &&
			information.State == KernelThreadState::Terminated
			? ThreadManager::Release(registerThreadIds[index]) : ThreadManagerStatus::InvalidState;
		registerReleasePassed = registerReleasePassed && releaseStatus == ThreadManagerStatus::Success;
	}
	const BOOLEAN registerAndStackStatePassed = registerCreateStatus == ThreadManagerStatus::Success &&
		registerSecondCreateStatus == ThreadManagerStatus::Success && registerRunStatus == ThreadManagerStatus::Success &&
		registerReleasePassed && registerState.Counts[0] != 0 && registerState.Counts[1] != 0 &&
		registerState.PeerProgressAtFinish[0] != 0 && registerState.PeerProgressAtFinish[1] != 0 &&
		registerState.Ready[0] == 1 && registerState.Ready[1] == 1 &&
		registerState.BarrierResults[0] == 1 && registerState.BarrierResults[1] == 1 &&
		registerState.RegisterResults[0] == 1 && registerState.RegisterResults[1] == 1 &&
		registerState.StackResults[0] == 1 && registerState.StackResults[1] == 1 &&
		(registerState.InitialFlags[0] & (1ULL << 9)) != 0 &&
		(registerState.InitialFlags[1] & (1ULL << 9)) != 0 &&
		(registerState.SavedFlags[0] & ((1ULL << 0) | (1ULL << 10))) == ((1ULL << 0) | (1ULL << 10)) &&
		(registerState.SavedFlags[1] & ((1ULL << 0) | (1ULL << 10))) == ((1ULL << 0) | (1ULL << 10));
	WriteResult(console, u8"timer preemption preserves GPRs, RFLAGS, and stack state while both CPU-bound threads progress",
		registerAndStackStatePassed ? u8"PASS" : u8"FAIL");
	if (!registerAndStackStatePassed)
	{
		WriteDiagnosticText(console, u8"[KTEST detail] async register run/status=");
		WriteDiagnosticHex64(console, static_cast<UINT64>(registerRunStatus));
		WriteDiagnosticText(console, u8" counts=");
		WriteDiagnosticHex64(console, registerState.Counts[0]);
		WriteDiagnosticText(console, u8"/");
		WriteDiagnosticHex64(console, registerState.Counts[1]);
		WriteDiagnosticText(console, u8" peers=");
		WriteDiagnosticHex64(console, registerState.PeerProgressAtFinish[0]);
		WriteDiagnosticText(console, u8"/");
		WriteDiagnosticHex64(console, registerState.PeerProgressAtFinish[1]);
		WriteDiagnosticText(console, u8" ready=");
		WriteDiagnosticHex64(console, registerState.Ready[0]);
		WriteDiagnosticText(console, u8"/");
		WriteDiagnosticHex64(console, registerState.Ready[1]);
		WriteDiagnosticText(console, u8" barrier=");
		WriteDiagnosticHex64(console, registerState.BarrierResults[0]);
		WriteDiagnosticText(console, u8"/");
		WriteDiagnosticHex64(console, registerState.BarrierResults[1]);
		WriteDiagnosticText(console, u8" results=");
		WriteDiagnosticHex64(console, registerState.RegisterResults[0]);
		WriteDiagnosticText(console, u8"/");
		WriteDiagnosticHex64(console, registerState.RegisterResults[1]);
		WriteDiagnosticText(console, u8" flags=");
		WriteDiagnosticHex64(console, registerState.SavedFlags[0]);
		WriteDiagnosticText(console, u8"/");
		WriteDiagnosticHex64(console, registerState.SavedFlags[1]);
		WriteDiagnosticText(console, u8" stacks=");
		WriteDiagnosticHex64(console, registerState.StackResults[0]);
		WriteDiagnosticText(console, u8"/");
		WriteDiagnosticHex64(console, registerState.StackResults[1]);
		WriteDiagnosticText(console, u8" initial-flags=");
		WriteDiagnosticHex64(console, registerState.InitialFlags[0]);
		WriteDiagnosticText(console, u8"/");
		WriteDiagnosticHex64(console, registerState.InitialFlags[1]);
		WriteDiagnosticText(console, u8"\r\n");
	}

	const BOOLEAN extendedStatePassed = RunAsyncExtendedStateDiagnostics(console);

	DeferredPreemptionDiagnosticState deferredState{};
	KernelThreadId deferredThreadIds[2]{};
	const ThreadManagerStatus deferredCreateStatus = ThreadManager::CreateKernelThread(
		&DeferredPreemptionHolderDiagnosticEntry, &deferredState, &deferredThreadIds[0]);
	const ThreadManagerStatus deferredSecondCreateStatus = deferredCreateStatus == ThreadManagerStatus::Success
		? ThreadManager::CreateKernelThread(&DeferredPreemptionPeerDiagnosticEntry,
			&deferredState, &deferredThreadIds[1]) : deferredCreateStatus;
	const ThreadManagerStatus deferredRunStatus = deferredCreateStatus == ThreadManagerStatus::Success
		? ThreadManager::Run() : deferredCreateStatus;
	BOOLEAN deferredReleasePassed = TRUE;
	for (UINTN index = 0; index < 2; ++index)
	{
		KernelThreadInformation information{};
		const ThreadManagerStatus informationStatus = deferredThreadIds[index] != 0
			? ThreadManager::GetInformation(deferredThreadIds[index], &information)
			: ThreadManagerStatus::InvalidThread;
		const ThreadManagerStatus releaseStatus = informationStatus == ThreadManagerStatus::Success &&
			information.State == KernelThreadState::Terminated
			? ThreadManager::Release(deferredThreadIds[index]) : ThreadManagerStatus::InvalidState;
		deferredReleasePassed = deferredReleasePassed && releaseStatus == ThreadManagerStatus::Success;
	}
	const BOOLEAN deferredPreemptionPassed = deferredCreateStatus == ThreadManagerStatus::Success &&
		deferredSecondCreateStatus == ThreadManagerStatus::Success && deferredRunStatus == ThreadManagerStatus::Success &&
		deferredReleasePassed && deferredState.HolderTimingPassed && deferredState.ProgressWhileHeld == 0 &&
		deferredState.ProgressAfterRelease != 0 && !deferredState.PeerTimedOut;
	WriteResult(console, u8"reschedule is deferred while a spinlock is held and honored after release",
		deferredPreemptionPassed ? u8"PASS" : u8"FAIL");
	if (!deferredPreemptionPassed)
	{
		WriteDiagnosticText(console, u8"[KTEST detail] deferred run/status=");
		WriteDiagnosticHex64(console, static_cast<UINT64>(deferredRunStatus));
		WriteDiagnosticText(console, u8" holder-ticks=");
		WriteDiagnosticHex64(console, deferredState.HolderTimingPassed);
		WriteDiagnosticText(console, u8" progress-held/after=");
		WriteDiagnosticHex64(console, deferredState.ProgressWhileHeld);
		WriteDiagnosticText(console, u8"/");
		WriteDiagnosticHex64(console, deferredState.ProgressAfterRelease);
		WriteDiagnosticText(console, u8" timeout=");
		WriteDiagnosticHex64(console, deferredState.PeerTimedOut);
		WriteDiagnosticText(console, u8"\r\n");
	}

	const BOOLEAN accountingPassed = ThreadManager::VerifyPreemptionAccountingForTesting();
	WriteResult(console, u8"nested preemption-disable and interrupt-nesting accounting",
		accountingPassed ? u8"PASS" : u8"FAIL");
	const BOOLEAN executionContextPassed = ThreadManager::VerifyExecutionContextForTesting();
	WriteResult(console, u8"execution-context classification and dispatch restrictions",
		executionContextPassed ? u8"PASS" : u8"FAIL");

	return registerAndStackStatePassed && extendedStatePassed && deferredPreemptionPassed &&
		accountingPassed && executionContextPassed;
}
}
#endif
