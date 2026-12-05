#include <System/Architecture/CpuArchitecture.h>
#include <System/Interrupts/InterruptArchitecture.h>
#include <System/Time/KernelClock.h>

namespace
{
	enum class ClockSource : UINT8
	{
		Uninitialized,
		CpuCounter,
		LocalTimer
	};

	constexpr UINT32 LocalTimerFrequencyHz = 100;
	ClockSource ActiveClockSource = ClockSource::Uninitialized;
}

namespace Kernel::System::Time
{
	MonotonicClockStatus KernelClock::Initialize()
	{
		if (ActiveClockSource != ClockSource::Uninitialized)
			return MonotonicClockStatus::AlreadyInitialized;

#if defined(KERNEL_ARCH_X64)
		if (Kernel::System::Interrupts::InterruptArchitecture::StartPeriodicLocalTimer(
			LocalTimerFrequencyHz) == Kernel::System::Interrupts::InterruptArchitectureStatus::Success)
		{
			ActiveClockSource = ClockSource::LocalTimer;
			return MonotonicClockStatus::Success;
		}
#elif defined(KERNEL_ARCH_ARM64)
		UINT64 ticks = 0;
		UINT64 frequencyHz = 0;
		if (Kernel::System::Architecture::CpuArchitecture::ReadMonotonicCounter(
			&ticks, &frequencyHz) == Kernel::System::Architecture::CpuArchitectureStatus::Success)
		{
			ActiveClockSource = ClockSource::CpuCounter;
			return MonotonicClockStatus::Success;
		}
#endif
		return MonotonicClockStatus::UnsupportedArchitecture;
	}

	MonotonicClockStatus KernelClock::ReadMonotonicTicks(UINT64* ticks)
	{
		if (ticks == nullptr)
			return MonotonicClockStatus::InvalidParameters;
		*ticks = 0;

		if (ActiveClockSource == ClockSource::Uninitialized)
			return MonotonicClockStatus::UnsupportedArchitecture;

		if (ActiveClockSource == ClockSource::LocalTimer)
		{
			const Kernel::System::Interrupts::InterruptArchitectureStatus timerStatus =
				Kernel::System::Interrupts::InterruptArchitecture::ReadLocalTimerTicks(ticks);
			return timerStatus == Kernel::System::Interrupts::InterruptArchitectureStatus::Success
				? MonotonicClockStatus::Success : MonotonicClockStatus::UnsupportedArchitecture;
		}

		const Kernel::System::Architecture::CpuArchitectureStatus status =
			Kernel::System::Architecture::CpuArchitecture::ReadMonotonicTicks(ticks);
		if (status == Kernel::System::Architecture::CpuArchitectureStatus::Success)
			return MonotonicClockStatus::Success;
		if (status == Kernel::System::Architecture::CpuArchitectureStatus::InvalidParameters)
			return MonotonicClockStatus::InvalidParameters;
		return MonotonicClockStatus::UnsupportedArchitecture;
	}

	MonotonicClockStatus KernelClock::ReadMonotonicClock(MonotonicClockReading* reading)
	{
		if (reading == nullptr)
			return MonotonicClockStatus::InvalidParameters;
		*reading = {};
		if (ActiveClockSource == ClockSource::Uninitialized)
			return MonotonicClockStatus::UnsupportedArchitecture;

		if (ActiveClockSource == ClockSource::LocalTimer)
		{
			const Kernel::System::Interrupts::InterruptArchitectureStatus timerStatus =
				Kernel::System::Interrupts::InterruptArchitecture::ReadLocalTimerTicks(&reading->Ticks);
			if (timerStatus != Kernel::System::Interrupts::InterruptArchitectureStatus::Success)
				return MonotonicClockStatus::UnsupportedArchitecture;
			reading->FrequencyHz = LocalTimerFrequencyHz;
			return MonotonicClockStatus::Success;
		}

		const Kernel::System::Architecture::CpuArchitectureStatus status =
			Kernel::System::Architecture::CpuArchitecture::ReadMonotonicCounter(
				&reading->Ticks, &reading->FrequencyHz);
		if (status == Kernel::System::Architecture::CpuArchitectureStatus::Success)
			return MonotonicClockStatus::Success;
		if (status == Kernel::System::Architecture::CpuArchitectureStatus::InvalidParameters)
			return MonotonicClockStatus::InvalidParameters;
		return MonotonicClockStatus::UnsupportedArchitecture;
	}
}