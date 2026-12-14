#include "TimedWaitDiagnostics.h"

#if defined(_DEBUG)
#include <KTest/KTest.h>
#include <System/Architecture/CpuArchitecture.h>
#include <System/Interrupts/InterruptArchitecture.h>
#include <System/Processes/ThreadManager.h>
#include <System/Time/KernelClock.h>

namespace Kernel::System::Diagnostics
{
using Kernel::System::KTest::WriteResult;
namespace
{
	BOOLEAN RunX64HpetFallbackDiagnostic(Console& console)
	{
#if defined(KERNEL_ARCH_X64)
		using Kernel::System::Architecture::CpuArchitecture;
		using Kernel::System::Architecture::CpuArchitectureStatus;
		using Kernel::System::Time::KernelClock;
		using Kernel::System::Time::MonotonicClockReading;
		using Kernel::System::Time::MonotonicClockStatus;

		UINT64 cpuTicks = 0;
		UINT64 cpuFrequencyHz = 0;
		const CpuArchitectureStatus cpuStatus = CpuArchitecture::ReadMonotonicCounter(
			&cpuTicks, &cpuFrequencyHz);
		if (cpuStatus == CpuArchitectureStatus::Success)
			return TRUE;

		MonotonicClockReading initialReading{};
		BOOLEAN hpetPassed = cpuStatus == CpuArchitectureStatus::UnsupportedArchitecture &&
			KernelClock::ReadMonotonicClock(&initialReading) == MonotonicClockStatus::Success &&
			initialReading.FrequencyHz >= 1000000ULL && initialReading.FrequencyHz <= 1000000000ULL;
		BOOLEAN counterAdvanced = FALSE;
		for (UINTN attempt = 0; hpetPassed && attempt < 1000000; ++attempt)
		{
			MonotonicClockReading currentReading{};
			if (KernelClock::ReadMonotonicClock(&currentReading) != MonotonicClockStatus::Success ||
				currentReading.FrequencyHz != initialReading.FrequencyHz)
			{
				hpetPassed = FALSE;
				break;
			}
			if (currentReading.Ticks > initialReading.Ticks)
			{
				counterAdvanced = TRUE;
				break;
			}
		}
		hpetPassed = hpetPassed && counterAdvanced;
		WriteResult(console, u8"x64 HPET fallback counter advances with validated frequency",
			hpetPassed ? u8"PASS" : u8"FAIL");
		return hpetPassed;
#else
		(void)console;
		return TRUE;
#endif
	}

	struct TimedEventSignalDiagnosticState
	{
		Kernel::System::Processes::KernelEvent* Event = nullptr;
		UINT64 DelayMilliseconds = 0;
		Kernel::System::Processes::ThreadManagerStatus SleepStatus =
			Kernel::System::Processes::ThreadManagerStatus::InvalidState;
		Kernel::System::Processes::ThreadManagerStatus SignalStatus =
			Kernel::System::Processes::ThreadManagerStatus::InvalidState;
	};

	struct TimedWaitWorkerDiagnosticState
	{
		Kernel::System::Processes::KernelEvent* Event = nullptr;
		Kernel::System::Processes::KernelThreadId ThreadId = 0;
		UINT64 DurationMilliseconds = 0;
		Kernel::System::Processes::ThreadManagerStatus WaitStatus =
			Kernel::System::Processes::ThreadManagerStatus::InvalidState;
		Kernel::System::Processes::ThreadManagerStatus SleepStatus =
			Kernel::System::Processes::ThreadManagerStatus::InvalidState;
		Kernel::System::Processes::ThreadManagerStatus WakeStatus =
			Kernel::System::Processes::ThreadManagerStatus::InvalidState;
		Kernel::System::Processes::ThreadManagerStatus QueryStatus =
			Kernel::System::Processes::ThreadManagerStatus::InvalidState;
		volatile UINTN CompletionCount = 0;
		volatile UINTN CallbackCount = 0;
	};

	void TimedEventSignalDiagnosticEntry(VOID_PTR argument)
	{
		auto* state = static_cast<TimedEventSignalDiagnosticState*>(argument);
		if (state == nullptr || state->Event == nullptr)
			return;
		state->SleepStatus = Kernel::System::Processes::ThreadManager::SleepForMilliseconds(
			state->DelayMilliseconds);
		if (state->SleepStatus == Kernel::System::Processes::ThreadManagerStatus::Success)
			state->SignalStatus = Kernel::System::Processes::ThreadManager::SignalEvent(*state->Event);
	}

	void TimedEventWaitDiagnosticEntry(VOID_PTR argument)
	{
		auto* state = static_cast<TimedWaitWorkerDiagnosticState*>(argument);
		if (state == nullptr || state->Event == nullptr)
			return;
		state->WaitStatus = Kernel::System::Processes::ThreadManager::WaitForEventFor(
			*state->Event, state->DurationMilliseconds);
		++state->CompletionCount;
	}

	void TimedSleepDiagnosticEntry(VOID_PTR argument)
	{
		auto* state = static_cast<TimedWaitWorkerDiagnosticState*>(argument);
		if (state == nullptr)
			return;
		state->SleepStatus = Kernel::System::Processes::ThreadManager::SleepForMilliseconds(
			state->DurationMilliseconds);
		++state->CompletionCount;
	}

	void TimedWaitWakeByIdDiagnosticEntry(VOID_PTR argument)
	{
		auto* state = static_cast<TimedWaitWorkerDiagnosticState*>(argument);
		if (state == nullptr || state->ThreadId == 0)
			return;
		for (;;)
		{
			Kernel::System::Processes::KernelThreadInformation information{};
			state->QueryStatus = Kernel::System::Processes::ThreadManager::GetInformation(
				state->ThreadId, &information);
			if (state->QueryStatus != Kernel::System::Processes::ThreadManagerStatus::Success)
				return;
			if (information.State == Kernel::System::Processes::KernelThreadState::Blocked)
				break;
			state->QueryStatus = Kernel::System::Processes::ThreadManager::Yield();
			if (state->QueryStatus != Kernel::System::Processes::ThreadManagerStatus::Success)
				return;
		}
		state->WakeStatus = Kernel::System::Processes::ThreadManager::Wake(state->ThreadId);
	}

	void TimedWaitContextSwitchSignalDiagnostic(VOID_PTR argument)
	{
		auto* state = static_cast<TimedWaitWorkerDiagnosticState*>(argument);
		if (state != nullptr && state->Event != nullptr)
			state->WakeStatus = Kernel::System::Processes::ThreadManager::SignalEvent(*state->Event);
	}

	void TimedWaitTimeoutSignalDiagnosticCallback(VOID_PTR context)
	{
		auto* state = static_cast<TimedWaitWorkerDiagnosticState*>(context);
		if (state == nullptr || state->Event == nullptr || state->ThreadId == 0 || state->CallbackCount != 0)
			return;
		Kernel::System::Processes::KernelThreadInformation information{};
		state->QueryStatus = Kernel::System::Processes::ThreadManager::GetInformation(
			state->ThreadId, &information);
		if (state->QueryStatus == Kernel::System::Processes::ThreadManagerStatus::Success &&
			information.State == Kernel::System::Processes::KernelThreadState::Ready)
		{
			state->WakeStatus = Kernel::System::Processes::ThreadManager::SignalEvent(*state->Event);
			state->CallbackCount = 1;
		}
	}

	void TimedWaitClockFailureArmerDiagnosticEntry(VOID_PTR argument)
	{
		auto* state = static_cast<TimedWaitWorkerDiagnosticState*>(argument);
		if (state == nullptr || state->ThreadId == 0)
			return;
		for (;;)
		{
			Kernel::System::Processes::KernelThreadInformation information{};
			state->QueryStatus = Kernel::System::Processes::ThreadManager::GetInformation(
				state->ThreadId, &information);
			if (state->QueryStatus != Kernel::System::Processes::ThreadManagerStatus::Success)
				return;
			if (information.State == Kernel::System::Processes::KernelThreadState::Blocked)
				break;
			state->QueryStatus = Kernel::System::Processes::ThreadManager::Yield();
			if (state->QueryStatus != Kernel::System::Processes::ThreadManagerStatus::Success)
				return;
		}
		state->WakeStatus = Kernel::System::Processes::ThreadManager::FailNextTimedWakeClockReadForTesting();
	}

	void TimedWaitMaskedExpiryDiagnosticEntry(VOID_PTR argument)
	{
		auto* state = static_cast<TimedWaitWorkerDiagnosticState*>(argument);
		if (state == nullptr || state->ThreadId == 0)
			return;
		for (;;)
		{
			Kernel::System::Processes::KernelThreadInformation information{};
			state->QueryStatus = Kernel::System::Processes::ThreadManager::GetInformation(
				state->ThreadId, &information);
			if (state->QueryStatus != Kernel::System::Processes::ThreadManagerStatus::Success)
				return;
			if (information.State == Kernel::System::Processes::KernelThreadState::Blocked)
				break;
			state->QueryStatus = Kernel::System::Processes::ThreadManager::Yield();
			if (state->QueryStatus != Kernel::System::Processes::ThreadManagerStatus::Success)
				return;
		}
		
		using Kernel::System::Architecture::CpuArchitecture;
		using Kernel::System::Architecture::CpuArchitectureStatus;
		using Kernel::System::Architecture::CpuInterruptState;
		CpuInterruptState savedState{};
		if (CpuArchitecture::SaveAndDisableInterrupts(&savedState) != CpuArchitectureStatus::Success)
		{
			state->SleepStatus = Kernel::System::Processes::ThreadManagerStatus::UnsupportedArchitecture;
			return;
		}
		Kernel::System::Time::MonotonicClockReading reading{};
		UINT64 deadlineTicks = 0;
		if (Kernel::System::Time::KernelClock::ReadMonotonicClock(&reading) !=
			Kernel::System::Time::MonotonicClockStatus::Success ||
			Kernel::System::Time::KernelClock::ComputeDeadlineTicks(reading, 300, &deadlineTicks) !=
			Kernel::System::Time::MonotonicClockStatus::Success)
		{
			CpuArchitecture::RestoreInterrupts(savedState);
			state->SleepStatus = Kernel::System::Processes::ThreadManagerStatus::ClockUnavailable;
			return;
		}
		UINT64 currentTicks = reading.Ticks;
		BOOLEAN expiryObserved = currentTicks >= deadlineTicks;
		while (!expiryObserved && Kernel::System::Time::KernelClock::ReadMonotonicTicks(&currentTicks) ==
			Kernel::System::Time::MonotonicClockStatus::Success)
			expiryObserved = currentTicks >= deadlineTicks;
		const CpuArchitectureStatus restoreStatus = CpuArchitecture::RestoreInterrupts(savedState);
		state->SleepStatus = restoreStatus == CpuArchitectureStatus::Success && expiryObserved
			? Kernel::System::Processes::ThreadManagerStatus::Success
			: restoreStatus == CpuArchitectureStatus::Success
				? Kernel::System::Processes::ThreadManagerStatus::ClockUnavailable
				: Kernel::System::Processes::ThreadManagerStatus::UnsupportedArchitecture;
	}


}

BOOLEAN RunTimedWaitDiagnostics(Console& console)
{
	using namespace Kernel::System::Processes;
	using Kernel::System::Processes::ThreadManager;
	using Kernel::System::Time::KernelClock;
	using Kernel::System::Time::MonotonicClockReading;
	using Kernel::System::Time::MonotonicClockStatus;
	const BOOLEAN hpetFallbackPassed = RunX64HpetFallbackDiagnostic(console);
	constexpr UINT64 maximum = ~static_cast<UINT64>(0);
	UINT64 deadlineTicks = 0;
	const MonotonicClockReading fractionalReading{ 100, 3 };
	const MonotonicClockReading wholeReading{ 100, 1000 };
	const BOOLEAN conversionPassed =
		KernelClock::ComputeDeadlineTicks(fractionalReading, 1, &deadlineTicks) ==
			MonotonicClockStatus::Success && deadlineTicks == 101 &&
		KernelClock::ComputeDeadlineTicks(wholeReading, 1001, &deadlineTicks) ==
			MonotonicClockStatus::Success && deadlineTicks == 1101 &&
		KernelClock::ComputeDeadlineTicks({ 42, 0 }, 0, &deadlineTicks) ==
			MonotonicClockStatus::Success && deadlineTicks == 42 &&
		KernelClock::ComputeDeadlineTicks({ 0, maximum }, 1001, &deadlineTicks) ==
			MonotonicClockStatus::InvalidParameters &&
		KernelClock::ComputeDeadlineTicks({ maximum, 1000 }, 1, &deadlineTicks) ==
			MonotonicClockStatus::InvalidParameters &&
		KernelClock::ComputeDeadlineTicks(fractionalReading, 1, nullptr) ==
			MonotonicClockStatus::InvalidParameters;
	WriteResult(console, u8"checked monotonic deadline conversion and overflow rejection",
		conversionPassed ? u8"PASS" : u8"FAIL");

	KernelEvent zeroDurationEvent{};
	const ThreadManagerStatus clockFaultArm = ThreadManager::FailNextWakeDeadlineClockReadForTesting();
	const ThreadManagerStatus zeroSleepStatus = ThreadManager::SleepForMilliseconds(0);
	const ThreadManagerStatus zeroEventStatus = ThreadManager::WaitForEventFor(zeroDurationEvent, 0);
	const ThreadManagerStatus zeroEventSignalStatus = ThreadManager::SignalEvent(zeroDurationEvent);
	const ThreadManagerStatus signaledPositiveEventStatus = ThreadManager::WaitForEventFor(zeroDurationEvent, 1);
	const ThreadManagerStatus zeroEventResetStatus = ThreadManager::ResetEvent(zeroDurationEvent);
	const ThreadManagerStatus clockUnavailableStatus = ThreadManager::SleepForMilliseconds(1);
	const ThreadManagerStatus timerFaultArm = ThreadManager::FailNextWakeDeadlineTimerReadForTesting();
	const ThreadManagerStatus timerUnavailableStatus = ThreadManager::SleepForMilliseconds(1);
	const ThreadManagerStatus zeroEventResignalStatus = ThreadManager::SignalEvent(zeroDurationEvent);
	const ThreadManagerStatus signaledZeroEventStatus = ThreadManager::WaitForEventFor(zeroDurationEvent, 0);
	const BOOLEAN zeroAndAvailabilityPassed = clockFaultArm == ThreadManagerStatus::Success &&
		zeroSleepStatus == ThreadManagerStatus::Success && zeroEventStatus == ThreadManagerStatus::TimedOut &&
		signaledPositiveEventStatus == ThreadManagerStatus::Success &&
		zeroEventResetStatus == ThreadManagerStatus::Success &&
		clockUnavailableStatus == ThreadManagerStatus::ClockUnavailable &&
		timerFaultArm == ThreadManagerStatus::Success &&
		timerUnavailableStatus == ThreadManagerStatus::TimerUnavailable &&
		zeroEventSignalStatus == ThreadManagerStatus::Success &&
		zeroEventResignalStatus == ThreadManagerStatus::Success &&
		signaledZeroEventStatus == ThreadManagerStatus::Success;
	WriteResult(console, u8"zero-duration operations and unavailable clock/timer status",
		zeroAndAvailabilityPassed ? u8"PASS" : u8"FAIL");

	KernelEvent boundaryEvent{};
	TimedWaitWorkerDiagnosticState boundaryState{};
	boundaryState.Event = &boundaryEvent;
	boundaryState.DurationMilliseconds = 1000;
	KernelThreadId boundaryThreadId = 0;
	const ThreadManagerStatus boundaryHookStatus = ThreadManager::SetTimedWaitContextSwitchHookForTesting(
		&TimedWaitContextSwitchSignalDiagnostic, &boundaryState);
	const ThreadManagerStatus boundaryCreateStatus = boundaryHookStatus == ThreadManagerStatus::Success
		? ThreadManager::CreateKernelThread(&TimedEventWaitDiagnosticEntry, &boundaryState, &boundaryThreadId)
		: boundaryHookStatus;
	const ThreadManagerStatus boundaryRunStatus = boundaryCreateStatus == ThreadManagerStatus::Success
		? ThreadManager::Run() : boundaryCreateStatus;
	KernelThreadInformation boundaryInformation{};
	const ThreadManagerStatus boundaryInformationStatus = boundaryThreadId != 0
		? ThreadManager::GetInformation(boundaryThreadId, &boundaryInformation) : boundaryCreateStatus;
	const ThreadManagerStatus boundaryReleaseStatus = boundaryInformationStatus == ThreadManagerStatus::Success &&
		boundaryInformation.State == KernelThreadState::Terminated
		? ThreadManager::Release(boundaryThreadId) : ThreadManagerStatus::InvalidState;
	const BOOLEAN boundaryPassed = boundaryHookStatus == ThreadManagerStatus::Success &&
		boundaryCreateStatus == ThreadManagerStatus::Success && boundaryRunStatus == ThreadManagerStatus::Success &&
		boundaryState.WakeStatus == ThreadManagerStatus::Success &&
		boundaryState.WaitStatus == ThreadManagerStatus::Success && boundaryState.CompletionCount == 1 &&
		boundaryReleaseStatus == ThreadManagerStatus::Success;
	WriteResult(console, u8"timed-wait block-to-context-switch wake boundary",
		boundaryPassed ? u8"PASS" : u8"FAIL");

	KernelEvent earlySignalEvent{};
	TimedWaitWorkerDiagnosticState earlyWaitState{};
	earlyWaitState.Event = &earlySignalEvent;
	earlyWaitState.DurationMilliseconds = 500;
	TimedEventSignalDiagnosticState earlySignalState{};
	earlySignalState.Event = &earlySignalEvent;
	earlySignalState.DelayMilliseconds = 1;
	KernelThreadId earlyWaiterId = 0, earlySignalerId = 0;
	const ThreadManagerStatus earlyWaiterCreateStatus = ThreadManager::CreateKernelThread(
		&TimedEventWaitDiagnosticEntry, &earlyWaitState, &earlyWaiterId);
	const ThreadManagerStatus earlySignalerCreateStatus = earlyWaiterCreateStatus == ThreadManagerStatus::Success
		? ThreadManager::CreateKernelThread(&TimedEventSignalDiagnosticEntry, &earlySignalState, &earlySignalerId)
		: earlyWaiterCreateStatus;
	const ThreadManagerStatus earlySignalRunStatus = earlySignalerCreateStatus == ThreadManagerStatus::Success
		? ThreadManager::Run() : earlySignalerCreateStatus;
	KernelThreadInformation earlyWaiterInformation{}, earlySignalerInformation{};
	const ThreadManagerStatus earlyWaiterInfoStatus = earlyWaiterId != 0
		? ThreadManager::GetInformation(earlyWaiterId, &earlyWaiterInformation) : earlyWaiterCreateStatus;
	const ThreadManagerStatus earlySignalerInfoStatus = earlySignalerId != 0
		? ThreadManager::GetInformation(earlySignalerId, &earlySignalerInformation) : earlySignalerCreateStatus;
	const ThreadManagerStatus earlyWaiterReleaseStatus = earlyWaiterInfoStatus == ThreadManagerStatus::Success &&
		earlyWaiterInformation.State == KernelThreadState::Terminated
		? ThreadManager::Release(earlyWaiterId) : ThreadManagerStatus::InvalidState;
	const ThreadManagerStatus earlySignalerReleaseStatus = earlySignalerInfoStatus == ThreadManagerStatus::Success &&
		earlySignalerInformation.State == KernelThreadState::Terminated
		? ThreadManager::Release(earlySignalerId) : ThreadManagerStatus::InvalidState;
	const BOOLEAN earlySignalPassed = earlyWaiterCreateStatus == ThreadManagerStatus::Success &&
		earlySignalerCreateStatus == ThreadManagerStatus::Success && earlySignalRunStatus == ThreadManagerStatus::Success &&
		earlyWaitState.WaitStatus == ThreadManagerStatus::Success && earlyWaitState.CompletionCount == 1 &&
		earlySignalState.SignalStatus == ThreadManagerStatus::Success &&
		earlyWaiterReleaseStatus == ThreadManagerStatus::Success &&
		earlySignalerReleaseStatus == ThreadManagerStatus::Success;
	WriteResult(console, u8"event signal wins before timed-wait expiry", earlySignalPassed ? u8"PASS" : u8"FAIL");

	KernelEvent timeoutEvent{};
	TimedWaitWorkerDiagnosticState timeoutState{};
	timeoutState.Event = &timeoutEvent;
	timeoutState.DurationMilliseconds = 1;
	KernelThreadId timeoutThreadId = 0;
	const auto timerRegistrationStatus = Kernel::System::Interrupts::InterruptArchitecture::RegisterLocalTimerCallback(
		&TimedWaitTimeoutSignalDiagnosticCallback, &timeoutState);
	const ThreadManagerStatus timeoutCreateStatus = timerRegistrationStatus ==
		Kernel::System::Interrupts::InterruptArchitectureStatus::Success
		? ThreadManager::CreateKernelThread(&TimedEventWaitDiagnosticEntry, &timeoutState, &timeoutThreadId)
		: ThreadManagerStatus::TimerUnavailable;
	timeoutState.ThreadId = timeoutThreadId;
	const ThreadManagerStatus timeoutRunStatus = timeoutCreateStatus == ThreadManagerStatus::Success
		? ThreadManager::Run() : timeoutCreateStatus;
	const auto timerUnregisterStatus = timerRegistrationStatus ==
		Kernel::System::Interrupts::InterruptArchitectureStatus::Success
		? Kernel::System::Interrupts::InterruptArchitecture::UnregisterLocalTimerCallback()
		: Kernel::System::Interrupts::InterruptArchitectureStatus::TimerCallbackNotRegistered;
	KernelThreadInformation timeoutInformation{};
	const ThreadManagerStatus timeoutInfoStatus = timeoutThreadId != 0
		? ThreadManager::GetInformation(timeoutThreadId, &timeoutInformation) : timeoutCreateStatus;
	const ThreadManagerStatus timeoutReleaseStatus = timeoutInfoStatus == ThreadManagerStatus::Success &&
		timeoutInformation.State == KernelThreadState::Terminated
		? ThreadManager::Release(timeoutThreadId) : ThreadManagerStatus::InvalidState;
	const BOOLEAN timeoutWinsPassed = timerRegistrationStatus ==
		Kernel::System::Interrupts::InterruptArchitectureStatus::Success &&
		timeoutCreateStatus == ThreadManagerStatus::Success && timeoutRunStatus == ThreadManagerStatus::Success &&
		timerUnregisterStatus == Kernel::System::Interrupts::InterruptArchitectureStatus::Success &&
		timeoutState.WaitStatus == ThreadManagerStatus::TimedOut && timeoutState.CompletionCount == 1 &&
		timeoutState.WakeStatus == ThreadManagerStatus::Success && timeoutState.CallbackCount == 1 &&
		timeoutReleaseStatus == ThreadManagerStatus::Success;
	WriteResult(console, u8"timeout wins before timer-boundary event signal", timeoutWinsPassed ? u8"PASS" : u8"FAIL");

	TimedWaitWorkerDiagnosticState cancelledSleepState{};
	cancelledSleepState.DurationMilliseconds = 1000;
	KernelThreadId cancelledSleepId = 0;
	const ThreadManagerStatus cancelledCreateStatus = ThreadManager::CreateKernelThread(
		&TimedSleepDiagnosticEntry, &cancelledSleepState, &cancelledSleepId);
	TimedWaitWorkerDiagnosticState wakeState{};
	wakeState.ThreadId = cancelledSleepId;
	KernelThreadId wakerThreadId = 0;
	const ThreadManagerStatus wakerCreateStatus = cancelledCreateStatus == ThreadManagerStatus::Success
		? ThreadManager::CreateKernelThread(&TimedWaitWakeByIdDiagnosticEntry, &wakeState, &wakerThreadId)
		: cancelledCreateStatus;
	const ThreadManagerStatus cancellationRunStatus = wakerCreateStatus == ThreadManagerStatus::Success
		? ThreadManager::Run() : wakerCreateStatus;
	KernelThreadInformation cancelledInformation{}, wakerInformation{};
	const ThreadManagerStatus cancelledInfoStatus = cancelledSleepId != 0
		? ThreadManager::GetInformation(cancelledSleepId, &cancelledInformation) : cancelledCreateStatus;
	const ThreadManagerStatus repeatedWakeStatus = cancelledSleepId != 0
		? ThreadManager::Wake(cancelledSleepId) : cancelledCreateStatus;
	const ThreadManagerStatus cancelledReleaseStatus = cancelledInfoStatus == ThreadManagerStatus::Success &&
		cancelledInformation.State == KernelThreadState::Terminated
		? ThreadManager::Release(cancelledSleepId) : ThreadManagerStatus::InvalidState;
	const ThreadManagerStatus wakerInfoStatus = wakerThreadId != 0
		? ThreadManager::GetInformation(wakerThreadId, &wakerInformation) : wakerCreateStatus;
	const ThreadManagerStatus wakerReleaseStatus = wakerInfoStatus == ThreadManagerStatus::Success &&
		wakerInformation.State == KernelThreadState::Terminated
		? ThreadManager::Release(wakerThreadId) : ThreadManagerStatus::InvalidState;
	const BOOLEAN wakeCancellationPassed = cancelledCreateStatus == ThreadManagerStatus::Success &&
		wakerCreateStatus == ThreadManagerStatus::Success && cancellationRunStatus == ThreadManagerStatus::Success &&
		wakeState.QueryStatus == ThreadManagerStatus::Success && wakeState.WakeStatus == ThreadManagerStatus::Success &&
		cancelledSleepState.SleepStatus == ThreadManagerStatus::Success &&
		cancelledSleepState.CompletionCount == 1 && repeatedWakeStatus == ThreadManagerStatus::InvalidState &&
		cancelledReleaseStatus == ThreadManagerStatus::Success && wakerReleaseStatus == ThreadManagerStatus::Success;
	WriteResult(console, u8"timed sleep cancellation prevents a second wake",
		wakeCancellationPassed ? u8"PASS" : u8"FAIL");

	TimedWaitWorkerDiagnosticState maskedWaitState{};
	maskedWaitState.DurationMilliseconds = 200;
	KernelThreadId maskedWaiterId = 0;
	const ThreadManagerStatus maskedWaiterCreateStatus = ThreadManager::CreateKernelThread(
		&TimedSleepDiagnosticEntry, &maskedWaitState, &maskedWaiterId);
	TimedWaitWorkerDiagnosticState maskedExpiryState{};
	maskedExpiryState.ThreadId = maskedWaiterId;
	KernelThreadId maskedExpiryThreadId = 0;
	const ThreadManagerStatus maskedExpiryCreateStatus = maskedWaiterCreateStatus == ThreadManagerStatus::Success
		? ThreadManager::CreateKernelThread(&TimedWaitMaskedExpiryDiagnosticEntry, &maskedExpiryState,
			&maskedExpiryThreadId) : maskedWaiterCreateStatus;
	const ThreadManagerStatus maskedRunStatus = maskedExpiryCreateStatus == ThreadManagerStatus::Success
		? ThreadManager::Run() : maskedExpiryCreateStatus;
	KernelThreadInformation maskedWaiterInformation{}, maskedExpiryInformation{};
	const ThreadManagerStatus maskedWaiterInfoStatus = maskedWaiterId != 0
		? ThreadManager::GetInformation(maskedWaiterId, &maskedWaiterInformation) : maskedWaiterCreateStatus;
	const ThreadManagerStatus maskedWaiterReleaseStatus = maskedWaiterInfoStatus == ThreadManagerStatus::Success &&
		maskedWaiterInformation.State == KernelThreadState::Terminated
		? ThreadManager::Release(maskedWaiterId) : ThreadManagerStatus::InvalidState;
	const ThreadManagerStatus maskedExpiryInfoStatus = maskedExpiryThreadId != 0
		? ThreadManager::GetInformation(maskedExpiryThreadId, &maskedExpiryInformation) : maskedExpiryCreateStatus;
	const ThreadManagerStatus maskedExpiryReleaseStatus = maskedExpiryInfoStatus == ThreadManagerStatus::Success &&
		maskedExpiryInformation.State == KernelThreadState::Terminated
		? ThreadManager::Release(maskedExpiryThreadId) : ThreadManagerStatus::InvalidState;
	const BOOLEAN maskedExpiryPassed = maskedWaiterCreateStatus == ThreadManagerStatus::Success &&
		maskedExpiryCreateStatus == ThreadManagerStatus::Success && maskedRunStatus == ThreadManagerStatus::Success &&
		maskedExpiryState.QueryStatus == ThreadManagerStatus::Success &&
		maskedExpiryState.SleepStatus == ThreadManagerStatus::Success &&
		maskedWaitState.SleepStatus == ThreadManagerStatus::Success && maskedWaitState.CompletionCount == 1 &&
		maskedWaiterReleaseStatus == ThreadManagerStatus::Success && maskedExpiryReleaseStatus == ThreadManagerStatus::Success;
	WriteResult(console, u8"timed expiry is delivered after interrupts are masked",
		maskedExpiryPassed ? u8"PASS" : u8"FAIL");

	TimedWaitWorkerDiagnosticState clockLossWaitState{};
	clockLossWaitState.DurationMilliseconds = 1000;
	KernelThreadId clockLossWaiterId = 0;
	const ThreadManagerStatus clockLossWaiterCreateStatus = ThreadManager::CreateKernelThread(
		&TimedSleepDiagnosticEntry, &clockLossWaitState, &clockLossWaiterId);
	TimedWaitWorkerDiagnosticState clockLossArmerState{};
	clockLossArmerState.ThreadId = clockLossWaiterId;
	KernelThreadId clockLossArmerThreadId = 0;
	const ThreadManagerStatus clockLossArmerCreateStatus =
		clockLossWaiterCreateStatus == ThreadManagerStatus::Success
		? ThreadManager::CreateKernelThread(&TimedWaitClockFailureArmerDiagnosticEntry,
			&clockLossArmerState, &clockLossArmerThreadId) : clockLossWaiterCreateStatus;
	const ThreadManagerStatus clockLossRunStatus = clockLossArmerCreateStatus == ThreadManagerStatus::Success
		? ThreadManager::Run() : clockLossArmerCreateStatus;
	KernelThreadInformation clockLossWaiterInformation{}, clockLossArmerInformation{};
	const ThreadManagerStatus clockLossWaiterInfoStatus = clockLossWaiterId != 0
		? ThreadManager::GetInformation(clockLossWaiterId, &clockLossWaiterInformation)
		: clockLossWaiterCreateStatus;
	const ThreadManagerStatus clockLossWaiterReleaseStatus =
		clockLossWaiterInfoStatus == ThreadManagerStatus::Success &&
		clockLossWaiterInformation.State == KernelThreadState::Terminated
		? ThreadManager::Release(clockLossWaiterId) : ThreadManagerStatus::InvalidState;
	const ThreadManagerStatus clockLossArmerInfoStatus = clockLossArmerThreadId != 0
		? ThreadManager::GetInformation(clockLossArmerThreadId, &clockLossArmerInformation)
		: clockLossArmerCreateStatus;
	const ThreadManagerStatus clockLossArmerReleaseStatus = clockLossArmerInfoStatus == ThreadManagerStatus::Success &&
		clockLossArmerInformation.State == KernelThreadState::Terminated
		? ThreadManager::Release(clockLossArmerThreadId) : ThreadManagerStatus::InvalidState;
	const BOOLEAN clockLossPassed = clockLossWaiterCreateStatus == ThreadManagerStatus::Success &&
		clockLossArmerCreateStatus == ThreadManagerStatus::Success && clockLossRunStatus == ThreadManagerStatus::Success &&
		clockLossArmerState.QueryStatus == ThreadManagerStatus::Success &&
		clockLossArmerState.WakeStatus == ThreadManagerStatus::Success &&
		clockLossWaitState.SleepStatus == ThreadManagerStatus::ClockUnavailable &&
		clockLossWaitState.CompletionCount == 1 &&
		clockLossWaiterReleaseStatus == ThreadManagerStatus::Success &&
		clockLossArmerReleaseStatus == ThreadManagerStatus::Success;
	WriteResult(console, u8"clock loss wakes blocked timed waits with an error",
		clockLossPassed ? u8"PASS" : u8"FAIL");
	return hpetFallbackPassed && conversionPassed && zeroAndAvailabilityPassed && boundaryPassed && earlySignalPassed &&
		timeoutWinsPassed && wakeCancellationPassed && maskedExpiryPassed && clockLossPassed;
}



}
#endif
