#pragma once

namespace MyOS::Common
{
	using UInt8 = unsigned char;
	using UInt16 = unsigned short;
	using UInt32 = unsigned int;
	using UInt64 = unsigned long long;
	using Int32 = int;
	using Int64 = long long;
	using Size = decltype(sizeof(0));

	static_assert(sizeof(UInt8) == 1);
	static_assert(sizeof(UInt16) == 2);
	static_assert(sizeof(UInt32) == 4);
	static_assert(sizeof(UInt64) == 8);
}
