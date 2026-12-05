#pragma once

#include <TypeDefs.h>

namespace Kernel::System::Time
{
	enum class MonotonicClockStatus : UINT8
	{
		Success,
		AlreadyInitialized,
		InvalidParameters,
		UnsupportedArchitecture
	};

	struct MonotonicClockReading
	{
		UINT64 Ticks = 0;
		UINT64 FrequencyHz = 0;
	};

	class KernelClock
	{
	public:
		static MonotonicClockStatus Initialize();
		static MonotonicClockStatus ReadMonotonicTicks(UINT64* ticks);
		static MonotonicClockStatus ReadMonotonicClock(MonotonicClockReading* reading);
	};
}