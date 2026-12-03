#pragma once

#include <LibCommon/FixedWidth.h>

namespace MyOS::Common
{
	constexpr UInt16 ReadLittleEndian16(const UInt8* bytes)
	{
		return static_cast<UInt16>(bytes[0]) |
			(static_cast<UInt16>(bytes[1]) << 8);
	}

	constexpr UInt32 ReadLittleEndian32(const UInt8* bytes)
	{
		return static_cast<UInt32>(bytes[0]) |
			(static_cast<UInt32>(bytes[1]) << 8) |
			(static_cast<UInt32>(bytes[2]) << 16) |
			(static_cast<UInt32>(bytes[3]) << 24);
	}

	constexpr UInt64 ReadLittleEndian64(const UInt8* bytes)
	{
		return static_cast<UInt64>(ReadLittleEndian32(bytes)) |
			(static_cast<UInt64>(ReadLittleEndian32(bytes + 4)) << 32);
	}
}
