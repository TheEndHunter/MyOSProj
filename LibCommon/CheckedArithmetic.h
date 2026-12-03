#pragma once

#include <LibCommon/FixedWidth.h>

namespace MyOS::Common
{
	constexpr bool TryAdd(UInt64 left, UInt64 right, UInt64& result)
	{
		if (right > ~static_cast<UInt64>(0) - left)
			return false;

		result = left + right;
		return true;
	}

	constexpr bool TryMultiply(UInt64 left, UInt64 right, UInt64& result)
	{
		if (left != 0 && right > ~static_cast<UInt64>(0) / left)
			return false;

		result = left * right;
		return true;
	}

	constexpr bool IsRangeWithinBounds(UInt64 offset, UInt64 size, UInt64 length)
	{
		return offset <= length && size <= length - offset;
	}
}
