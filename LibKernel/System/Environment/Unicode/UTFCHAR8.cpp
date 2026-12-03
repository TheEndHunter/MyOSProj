#include <System/Environment/Unicode/UTFCHAR8.h>

namespace Kernel::System::Environment
{
	const CHAR8 UTF<CHAR8>::NewLine[3]{ '\r', '\n','\0' };
	const CHAR8 UTF<CHAR8>::NewLineChar[2]{ '\r', '\n' };
	const CHAR8 UTF<CHAR8>::F1[4]{ '\x1B', 'O', 'P', '\0' };
	const CHAR8 UTF<CHAR8>::F2[4]{ '\x1B', 'O', 'Q', '\0' };
	const CHAR8 UTF<CHAR8>::F3[4]{ '\x1B', 'O', 'R', '\0' };
	const CHAR8 UTF<CHAR8>::F4[4]{ '\x1B', 'O', 'S', '\0' };
	const CHAR8 UTF<CHAR8>::F5[6]{ '\x1B', '[', '1', '5', '~', '\0' };
	const CHAR8 UTF<CHAR8>::F6[6]{ '\x1B', '[', '1', '7', '~', '\0' };
	const CHAR8 UTF<CHAR8>::F7[6]{ '\x1B', '[', '1', '8', '~', '\0' };
	const CHAR8 UTF<CHAR8>::F8[6]{ '\x1B', '[', '1', '9', '~', '\0' };
	const CHAR8 UTF<CHAR8>::F9[6]{ '\x1B', '[', '2', '0', '~', '\0' };
	const CHAR8 UTF<CHAR8>::F10[6]{ '\x1B', '[', '2', '1', '~', '\0' };
	const CHAR8 UTF<CHAR8>::F11[6]{ '\x1B', '[', '2', '3', '~', '\0' };
	const CHAR8 UTF<CHAR8>::F12[6]{ '\x1B', '[', '2', '4', '~', '\0' };
	const CHAR8 UTF<CHAR8>::F13[5]{ '\x1B', 'O', '2', 'P', '\0' };
	const CHAR8 UTF<CHAR8>::F14[5]{ '\x1B', 'O', '2', 'Q', '\0' };
	const CHAR8 UTF<CHAR8>::F15[5]{ '\x1B', 'O', '2', 'R', '\0' };
	const CHAR8 UTF<CHAR8>::F16[5]{ '\x1B', 'O', '2', 'S', '\0' };
	const CHAR8 UTF<CHAR8>::F17[8]{ '\x1B', '[', '1', '5', ';', '2', '~', '\0' };
	const CHAR8 UTF<CHAR8>::F18[8]{ '\x1B', '[', '1', '7', ';', '2', '~', '\0' };
	const CHAR8 UTF<CHAR8>::F19[8]{ '\x1B', '[', '1', '8', ';', '2', '~', '\0' };
	const CHAR8 UTF<CHAR8>::F20[8]{ '\x1B', '[', '1', '9', ';', '2', '~', '\0' };
	const CHAR8 UTF<CHAR8>::F21[8]{ '\x1B', '[', '2', '0', ';', '2', '~', '\0' };
	const CHAR8 UTF<CHAR8>::F22[8]{ '\x1B', '[', '2', '1', ';', '2', '~', '\0' };
	const CHAR8 UTF<CHAR8>::F23[8]{ '\x1B', '[', '2', '3', ';', '2', '~', '\0' };
	const CHAR8 UTF<CHAR8>::F24[8]{ '\x1B', '[', '2', '4', ';', '2', '~', '\0' };

	CHAR8 _UTF8_HEXCHARS[17] = { '0','1','2','3','4','5','6','7','8','9','A','B','C','D','E','F','\0' };
	CHAR8 _UTF8_HEXSTRING[18] = { 0 };
	CHAR8 _UTF8_VALUETOSTRING[23] = { 0 };
	CHAR8 _UTF8_WHITESPACECHARS[8] = { 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x20, (CHAR8)0x85, (CHAR8)0xA0 };
	constexpr const UINT64 _UTF8_WHITESPACECHARS_LEN = sizeof(_UTF8_WHITESPACECHARS) / sizeof(CHAR8);

	constexpr const CHAR8* _UTF8_BOOLEAN_FALSE = u8"False";
	constexpr const CHAR8* _UTF8_BOOLEAN_TRUE = u8"True";

	constexpr const CHAR8* _UTF8_ALLOC_STATUS_SUCCESS = u8"Success";
	constexpr const CHAR8* _UTF8_ALLOC_STATUS_INVALID_PARAMETER = u8"InvalidParameter";
	constexpr const CHAR8* _UTF8_ALLOC_STATUS_NOT_ENOUGH_MEMORY = u8"NOT_ENOUGH_MEMORY";
	constexpr const CHAR8* _UTF8_ALLOC_STATUS_NOT_ENOUGH_PAGES = u8"NOT_ENOUGH_PAGES";
	constexpr const CHAR8* _UTF8_ALLOC_STATUS_ACCESS_DENIED = u8"ACCESS_DENIED";
	constexpr const CHAR8* _UTF8_ALLOC_STATUS_UNKNOWN = u8"UNKNOWN";

	CHAR8* UTF<CHAR8>::ToHex(const INT8 value)
	{
		UINT8 val = (UINT8)value;
		_UTF8_HEXSTRING[0] = _UTF8_HEXCHARS[(val >> 4) & 0xF];
		_UTF8_HEXSTRING[1] = _UTF8_HEXCHARS[val & 0xF];
		_UTF8_HEXSTRING[2] = '\0';
		return &_UTF8_HEXSTRING[0];
	}

	CHAR8* UTF<CHAR8>::ToHex(const INT16 value)
	{
		UINT16 val = (UINT16)value;
		_UTF8_HEXSTRING[0] = _UTF8_HEXCHARS[(val >> 12) & 0xF];
		_UTF8_HEXSTRING[1] = _UTF8_HEXCHARS[(val >> 8) & 0xF];
		_UTF8_HEXSTRING[2] = _UTF8_HEXCHARS[(val >> 4) & 0xF];
		_UTF8_HEXSTRING[3] = _UTF8_HEXCHARS[val & 0xF];
		_UTF8_HEXSTRING[4] = '\0';
		return &_UTF8_HEXSTRING[0];
	}

	CHAR8* UTF<CHAR8>::ToHex(const INT32 value)
	{
		UINT32 val = (UINT32)value;
		_UTF8_HEXSTRING[0] = _UTF8_HEXCHARS[(val >> 28) & 0xF];
		_UTF8_HEXSTRING[1] = _UTF8_HEXCHARS[(val >> 24) & 0xF];
		_UTF8_HEXSTRING[2] = _UTF8_HEXCHARS[(val >> 20) & 0xF];
		_UTF8_HEXSTRING[3] = _UTF8_HEXCHARS[(val >> 16) & 0xF];
		_UTF8_HEXSTRING[4] = _UTF8_HEXCHARS[(val >> 12) & 0xF];
		_UTF8_HEXSTRING[5] = _UTF8_HEXCHARS[(val >> 8) & 0xF];
		_UTF8_HEXSTRING[6] = _UTF8_HEXCHARS[(val >> 4) & 0xF];
		_UTF8_HEXSTRING[7] = _UTF8_HEXCHARS[val & 0xF];
		_UTF8_HEXSTRING[8] = '\0';
		return &_UTF8_HEXSTRING[0];
	}

	CHAR8* UTF<CHAR8>::ToHex(const INT64 value)
	{
		UINT64 val = (UINT64)value;
		for (INT8 i = 15; i >= 0; --i)
		{
			_UTF8_HEXSTRING[i] = _UTF8_HEXCHARS[val & 0xF];
			val >>= 4;
		}
		_UTF8_HEXSTRING[16] = '\0';
		return &_UTF8_HEXSTRING[0];
	}

	CHAR8* UTF<CHAR8>::ToHex(const UINT8 value)
	{
		_UTF8_HEXSTRING[0] = _UTF8_HEXCHARS[(value >> 4) & 0xF];
		_UTF8_HEXSTRING[1] = _UTF8_HEXCHARS[value & 0xF];
		_UTF8_HEXSTRING[2] = '\0';
		return &_UTF8_HEXSTRING[0];
	}

	CHAR8* UTF<CHAR8>::ToHex(const UINT16 value)
	{
		_UTF8_HEXSTRING[0] = _UTF8_HEXCHARS[(value >> 12) & 0xF];
		_UTF8_HEXSTRING[1] = _UTF8_HEXCHARS[(value >> 8) & 0xF];
		_UTF8_HEXSTRING[2] = _UTF8_HEXCHARS[(value >> 4) & 0xF];
		_UTF8_HEXSTRING[3] = _UTF8_HEXCHARS[value & 0xF];
		_UTF8_HEXSTRING[4] = '\0';
		return &_UTF8_HEXSTRING[0];
	}

	CHAR8* UTF<CHAR8>::ToHex(const UINT32 value)
	{
		_UTF8_HEXSTRING[0] = _UTF8_HEXCHARS[(value >> 28) & 0xF];
		_UTF8_HEXSTRING[1] = _UTF8_HEXCHARS[(value >> 24) & 0xF];
		_UTF8_HEXSTRING[2] = _UTF8_HEXCHARS[(value >> 20) & 0xF];
		_UTF8_HEXSTRING[3] = _UTF8_HEXCHARS[(value >> 16) & 0xF];
		_UTF8_HEXSTRING[4] = _UTF8_HEXCHARS[(value >> 12) & 0xF];
		_UTF8_HEXSTRING[5] = _UTF8_HEXCHARS[(value >> 8) & 0xF];
		_UTF8_HEXSTRING[6] = _UTF8_HEXCHARS[(value >> 4) & 0xF];
		_UTF8_HEXSTRING[7] = _UTF8_HEXCHARS[value & 0xF];
		_UTF8_HEXSTRING[8] = '\0';
		return &_UTF8_HEXSTRING[0];
	}

	CHAR8* UTF<CHAR8>::ToHex(const UINT64 value)
	{
		UINT64 val = value;
		for (INT8 i = 15; i >= 0; --i)
		{
			_UTF8_HEXSTRING[i] = _UTF8_HEXCHARS[val & 0xF];
			val >>= 4;
		}
		_UTF8_HEXSTRING[16] = '\0';
		return &_UTF8_HEXSTRING[0];
	}

	CHAR8* UTF<CHAR8>::ToHex(const VOID_PTR ptr)
	{
		return ToHex((UINT64)ptr);
	}

	const CHAR8* UTF<CHAR8>::ToString(const Kernel::System::MemoryManagement::AllocatorStatus status)
	{
		switch (status)
		{
		case Kernel::System::MemoryManagement::AllocatorStatus::Success:
			return _UTF8_ALLOC_STATUS_SUCCESS;
		case Kernel::System::MemoryManagement::AllocatorStatus::InvalidParameters:
			return _UTF8_ALLOC_STATUS_INVALID_PARAMETER;
		case Kernel::System::MemoryManagement::AllocatorStatus::NotEnoughMemory:
			return _UTF8_ALLOC_STATUS_NOT_ENOUGH_MEMORY;
		case Kernel::System::MemoryManagement::AllocatorStatus::NotEnoughPages:
			return _UTF8_ALLOC_STATUS_NOT_ENOUGH_PAGES;
		case Kernel::System::MemoryManagement::AllocatorStatus::AccessDenied:
			return _UTF8_ALLOC_STATUS_ACCESS_DENIED;
		default:
			return _UTF8_ALLOC_STATUS_UNKNOWN;
		}
	}

	CHAR8* UTF<CHAR8>::ToString(const INT8 value)
	{
		return ToString((INT64)value);
	}

	CHAR8* UTF<CHAR8>::ToString(const INT16 value)
	{
		return ToString((INT64)value);
	}

	CHAR8* UTF<CHAR8>::ToString(const INT32 value)
	{
		return ToString((INT64)value);
	}

	CHAR8* UTF<CHAR8>::ToString(const INT64 value)
	{
		if (value == 0)
		{
			_UTF8_VALUETOSTRING[0] = '0';
			_UTF8_VALUETOSTRING[1] = '\0';
			return &_UTF8_VALUETOSTRING[0];
		}

		UINT64 absVal;
		BOOLEAN isNegative = false;
		if (value < 0)
		{
			isNegative = true;
			absVal = (UINT64)(-(value + 1)) + 1;
		}
		else
		{
			absVal = (UINT64)value;
		}

		INT8 len = 22;
		_UTF8_VALUETOSTRING[len] = '\0';
		while (absVal > 0)
		{
			_UTF8_VALUETOSTRING[--len] = (CHAR8)('0' + (absVal % 10));
			absVal /= 10;
		}
		if (isNegative)
		{
			_UTF8_VALUETOSTRING[--len] = '-';
		}
		return &_UTF8_VALUETOSTRING[len];
	}

	CHAR8* UTF<CHAR8>::ToString(const UINT8 value)
	{
		return ToString((UINT64)value);
	}

	CHAR8* UTF<CHAR8>::ToString(const UINT16 value)
	{
		return ToString((UINT64)value);
	}

	CHAR8* UTF<CHAR8>::ToString(const UINT32 value)
	{
		return ToString((UINT64)value);
	}

	CHAR8* UTF<CHAR8>::ToString(const UINT64 value)
	{
		if (value == 0)
		{
			_UTF8_VALUETOSTRING[0] = '0';
			_UTF8_VALUETOSTRING[1] = '\0';
			return &_UTF8_VALUETOSTRING[0];
		}

		UINT64 val = value;
		INT8 len = 22;
		_UTF8_VALUETOSTRING[len] = '\0';
		while (val > 0)
		{
			_UTF8_VALUETOSTRING[--len] = (CHAR8)('0' + (val % 10));
			val /= 10;
		}
		return &_UTF8_VALUETOSTRING[len];
	}

	CHAR8* UTF<CHAR8>::ToString(const VOID_PTR ptr)
	{
		return ToString((UINT64)ptr);
	}

	const CHAR8* UTF<CHAR8>::ToString(const BOOLEAN boolean)
	{
		return boolean ? _UTF8_BOOLEAN_TRUE : _UTF8_BOOLEAN_FALSE;
	}

	UINT64 UTF<CHAR8>::Length(const CHAR8* str)
	{
		if (str == nullptr) return 0;
		UINT64 len = 0;
		while (str[len] != '\0') len++;
		return len;
	}

	BOOLEAN UTF<CHAR8>::Compare(const CHAR8* l, const CHAR8* r, StringCulture culture)
	{
		if (l == nullptr || r == nullptr) return (l == r) ? TRUE : FALSE;

		UINT64 lLength = Length(l);
		UINT64 rLength = Length(r);

		if (lLength != rLength) return FALSE;

		for (UINT64 index = 0; index < lLength; index++)
		{
			CHAR8 lChar = l[index];
			CHAR8 rChar = r[index];
			if (culture == InvariantCultureIgnoreCase || culture == CurrentCultureIgnoreCase || culture == OrdinalIgnoreCase)
			{
				if (lChar >= 'a' && lChar <= 'z') lChar -= 32;
				if (rChar >= 'a' && rChar <= 'z') rChar -= 32;
			}
			if (lChar != rChar) return FALSE;
		}
		return TRUE;
	}

	BOOLEAN UTF<CHAR8>::StartsWith(const CHAR8* str, const CHAR8* value, StringCulture culture)
	{
		if (str == nullptr || value == nullptr) return FALSE;

		UINT64 strLength = Length(str);
		UINT64 valueLength = Length(value);

		if (strLength < valueLength) return FALSE;

		for (UINT64 index = 0; index < valueLength; index++)
		{
			CHAR8 lChar = str[index];
			CHAR8 rChar = value[index];
			if (culture == InvariantCultureIgnoreCase || culture == CurrentCultureIgnoreCase || culture == OrdinalIgnoreCase)
			{
				if (lChar >= 'a' && lChar <= 'z') lChar -= 32;
				if (rChar >= 'a' && rChar <= 'z') rChar -= 32;
			}
			if (lChar != rChar) return FALSE;
		}
		return TRUE;
	}

	BOOLEAN UTF<CHAR8>::EndsWith(const CHAR8* str, const CHAR8* value, StringCulture culture)
	{
		if (str == nullptr || value == nullptr) return FALSE;

		UINT64 strLength = Length(str);
		UINT64 valueLength = Length(value);

		if (strLength < valueLength) return FALSE;

		UINT64 offset = strLength - valueLength;
		for (UINT64 index = 0; index < valueLength; index++)
		{
			CHAR8 lChar = str[offset + index];
			CHAR8 rChar = value[index];
			if (culture == InvariantCultureIgnoreCase || culture == CurrentCultureIgnoreCase || culture == OrdinalIgnoreCase)
			{
				if (lChar >= 'a' && lChar <= 'z') lChar -= 32;
				if (rChar >= 'a' && rChar <= 'z') rChar -= 32;
			}
			if (lChar != rChar) return FALSE;
		}
		return TRUE;
	}

	BOOLEAN UTF<CHAR8>::Contains(const CHAR8* str, const CHAR8* value, StringCulture culture)
	{
		if (str == nullptr || value == nullptr) return FALSE;

		UINT64 strLength = Length(str);
		UINT64 valueLength = Length(value);

		if (valueLength == 0) return TRUE;
		if (strLength < valueLength) return FALSE;

		for (UINT64 index = 0; index <= strLength - valueLength; index++)
		{
			BOOLEAN match = TRUE;
			for (UINT64 i = 0; i < valueLength; i++)
			{
				CHAR8 lChar = str[index + i];
				CHAR8 rChar = value[i];
				if (culture == InvariantCultureIgnoreCase || culture == CurrentCultureIgnoreCase || culture == OrdinalIgnoreCase)
				{
					if (lChar >= 'a' && lChar <= 'z') lChar -= 32;
					if (rChar >= 'a' && rChar <= 'z') rChar -= 32;
				}
				if (lChar != rChar)
				{
					match = FALSE;
					break;
				}
			}
			if (match) return TRUE;
		}
		return FALSE;
	}
}