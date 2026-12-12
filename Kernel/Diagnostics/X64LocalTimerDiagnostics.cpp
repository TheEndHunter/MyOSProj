#include "X64LocalTimerDiagnostics.h"

#if defined(_DEBUG) && defined(KERNEL_ARCH_X64)
#include <KTest/KTest.h>
#include <System/Architecture/CpuArchitecture.h>
#include <System/Interrupts/InterruptArchitecture.h>

namespace Kernel::System::Diagnostics
{
BOOLEAN RunX64LocalTimerDiagnostics(Console& console, BOOLEAN* interruptWaitPassed)
{
	if (interruptWaitPassed == nullptr)
	{
		KTest::WriteResult(console, u8"PIT-calibrated local APIC periodic timer", u8"FAIL (invalid output)");
		return FALSE;
	}
	using Kernel::System::Interrupts::InterruptArchitecture;
	const auto startStatus = InterruptArchitecture::StartPeriodicLocalTimer(100);
	const BOOLEAN timerStartedHere = startStatus ==
		Kernel::System::Interrupts::InterruptArchitectureStatus::Success;
	if (!timerStartedHere && startStatus !=
		Kernel::System::Interrupts::InterruptArchitectureStatus::TimerAlreadyRunning)
	{
		KTest::WriteResult(console, u8"PIT-calibrated local APIC periodic timer", u8"FAIL (setup)");
		return FALSE;
	}

	UINT64 initialTicks = 0;
	UINT64 currentTicks = 0;
	BOOLEAN ticksReadable = InterruptArchitecture::ReadLocalTimerTicks(&initialTicks) ==
		Kernel::System::Interrupts::InterruptArchitectureStatus::Success;
	InterruptArchitecture::EnableInterrupts();
	for (UINTN spin = 0; ticksReadable && spin < 100000000 && currentTicks < initialTicks + 2; ++spin)
		ticksReadable = InterruptArchitecture::ReadLocalTimerTicks(&currentTicks) ==
		Kernel::System::Interrupts::InterruptArchitectureStatus::Success;

	const BOOLEAN ticksDelivered = ticksReadable && currentTicks >= initialTicks + 2;
	BOOLEAN atomicWaitPassed = FALSE;
	if (ticksDelivered)
	{
		using Kernel::System::Architecture::CpuArchitecture;
		using Kernel::System::Architecture::CpuArchitectureStatus;
		using Kernel::System::Architecture::CpuInterruptState;
		CpuInterruptState beforeWaitState{};
		const BOOLEAN beforeStateSaved = CpuArchitecture::SaveAndDisableInterrupts(&beforeWaitState) ==
			CpuArchitectureStatus::Success;
		UINT64 ticksBeforeWait = 0;
		const BOOLEAN ticksBeforeReadable = beforeStateSaved &&
			InterruptArchitecture::ReadLocalTimerTicks(&ticksBeforeWait) ==
			Kernel::System::Interrupts::InterruptArchitectureStatus::Success;
		const auto waitStatus = ticksBeforeReadable ? CpuArchitecture::EnableInterruptsAndWait()
			: CpuArchitectureStatus::InvalidParameters;
		CpuInterruptState wakeState{};
		const BOOLEAN wakeStateSaved = waitStatus == CpuArchitectureStatus::Success &&
			CpuArchitecture::SaveAndDisableInterrupts(&wakeState) == CpuArchitectureStatus::Success;
		const BOOLEAN interruptsEnabledOnWake = wakeStateSaved && (wakeState.Value & 0x200) != 0;
		UINT64 ticksAfterWait = 0;
		const BOOLEAN ticksAfterReadable = wakeStateSaved &&
			InterruptArchitecture::ReadLocalTimerTicks(&ticksAfterWait) ==
			Kernel::System::Interrupts::InterruptArchitectureStatus::Success;
		if (wakeStateSaved)
			CpuArchitecture::RestoreInterrupts(wakeState);
		if (beforeStateSaved)
			CpuArchitecture::RestoreInterrupts(beforeWaitState);
		atomicWaitPassed = ticksBeforeReadable && waitStatus == CpuArchitectureStatus::Success &&
			wakeStateSaved && interruptsEnabledOnWake && ticksAfterReadable && ticksAfterWait > ticksBeforeWait;
	}
	*interruptWaitPassed = atomicWaitPassed;
	KTest::WriteResult(console, u8"atomic x86/x64 enable-and-wait wakes on APIC timer",
		atomicWaitPassed ? u8"PASS" : u8"FAIL");
	const auto stopStatus = timerStartedHere ? InterruptArchitecture::StopPeriodicLocalTimer()
		: Kernel::System::Interrupts::InterruptArchitectureStatus::Success;
	const BOOLEAN timerPassed = ticksDelivered &&
		stopStatus == Kernel::System::Interrupts::InterruptArchitectureStatus::Success;
	KTest::WriteResult(console, u8"PIT-calibrated local APIC periodic timer",
		timerPassed ? u8"PASS (two ticks)" : u8"FAIL (interrupt or shutdown)");
	return timerPassed;
}
}
#endif