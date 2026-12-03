#pragma once

#include <LibCommon/CheckedArithmetic.h>

namespace MyOS::Common
{
	constexpr bool IsAligned(UInt64 value, UInt64 alignment)
	{
		return alignment != 0 && value % alignment == 0;
	}

	constexpr bool TryAlignUp(UInt64 value, UInt64 alignment, UInt64& result)
	{
		if (alignment == 0 || (alignment & (alignment - 1)) != 0)
			return false;

		const UInt64 remainder = value & (alignment - 1);
		if (remainder == 0)
		{
			result = value;
			return true;
		}

		return TryAdd(value, alignment - remainder, result);
	}
}
