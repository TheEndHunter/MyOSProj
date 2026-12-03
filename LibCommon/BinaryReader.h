#pragma once

#include <LibCommon/CheckedArithmetic.h>

namespace MyOS::Common
{
	using BinaryReadAt = bool (*)(void* context, UInt64 offset, void* destination, Size size);

	class BinaryReader
	{
	public:
		constexpr BinaryReader(void* context, BinaryReadAt readAt, UInt64 length)
			: _context(context), _readAt(readAt), _length(length)
		{
		}

		bool ReadAt(UInt64 offset, void* destination, Size size) const
		{
			return _readAt != nullptr && IsRangeWithinBounds(offset, size, _length) &&
				(size == 0 || destination != nullptr) && _readAt(_context, offset, destination, size);
		}

		constexpr UInt64 Length() const
		{
			return _length;
		}

	private:
		void* _context;
		BinaryReadAt _readAt;
		UInt64 _length;
	};
}
