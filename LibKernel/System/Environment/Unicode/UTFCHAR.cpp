#pragma once
#include <System/Environment/Unicode/UTFCHAR.h>

namespace Kernel::System::Environment
{
	const CHAR UTF<CHAR>::NewLine[3]{ '\r', '\n','\0' };
	const CHAR UTF<CHAR>::NewLineChar[2]{ '\r', '\n' };
	const CHAR UTF<CHAR>::F1[4]{ 0x1B, 'O', 'P', '\0' };
	const CHAR UTF<CHAR>::F2[4]{ 0x1B, 'O', 'Q', '\0' };
	const CHAR UTF<CHAR>::F3[4]{ 0x1B, 'O', 'R', '\0' };
	const CHAR UTF<CHAR>::F4[4]{ 0x1B, 'O', 'S', '\0' };
	const CHAR UTF<CHAR>::F5[6]{ 0x1B, '[', '1', '5', '~', '\0' };
	const CHAR UTF<CHAR>::F6[6]{ 0x1B, '[', '1', '7', '~', '\0' };
	const CHAR UTF<CHAR>::F7[6]{ 0x1B, '[', '1', '8', '~', '\0' };
	const CHAR UTF<CHAR>::F8[6]{ 0x1B, '[', '1', '9', '~', '\0' };
	const CHAR UTF<CHAR>::F9[6]{ 0x1B, '[', '2', '0', '~', '\0' };
	const CHAR UTF<CHAR>::F10[6]{ 0x1B, '[', '2', '1', '~', '\0' };
	const CHAR UTF<CHAR>::F11[6]{ 0x1B, '[', '2', '3', '~', '\0' };
	const CHAR UTF<CHAR>::F12[6]{ 0x1B, '[', '2', '4', '~', '\0' };
	const CHAR UTF<CHAR>::F13[5]{ 0x1B, 'O', '2', 'P', '\0' };
	const CHAR UTF<CHAR>::F14[5]{ 0x1B, 'O', '2', 'Q', '\0' };
	const CHAR UTF<CHAR>::F15[5]{ 0x1B, 'O', '2', 'R', '\0' };
	const CHAR UTF<CHAR>::F16[5]{ 0x1B, 'O', '2', 'S', '\0' };
	const CHAR UTF<CHAR>::F17[8]{ 0x1B, '[', '1', '5', ';', '2', '~', '\0' };
	const CHAR UTF<CHAR>::F18[8]{ 0x1B, '[', '1', '7', ';', '2', '~', '\0' };
	const CHAR UTF<CHAR>::F19[8]{ 0x1B, '[', '1', '8', ';', '2', '~', '\0' };
	const CHAR UTF<CHAR>::F20[8]{ 0x1B, '[', '1', '9', ';', '2', '~', '\0' };
	const CHAR UTF<CHAR>::F21[8]{ 0x1B, '[', '2', '0', ';', '2', '~', '\0' };
	const CHAR UTF<CHAR>::F22[8]{ 0x1B, '[', '2', '1', ';', '2', '~', '\0' };
	const CHAR UTF<CHAR>::F23[8]{ 0x1B, '[', '2', '3', ';', '2', '~', '\0' };
	const CHAR UTF<CHAR>::F24[8]{ 0x1B, '[', '2', '4', ';', '2', '~', '\0' };

	CHAR _CSTR_HEXCHARS[17] = { '0','1','2','3','4','5','6','7','8','9','A','B','C','D','E','F','\0' };
	CHAR _CSTR_HEXSTRING[18] = { 0 };
	CHAR _CSTR_VALUETOSTRING[23] = { 0 };
	CHAR _CSTR_WHITESPACECHARS[6] = { 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x20 };
	constexpr const UINT64 _CSTR_WHITESPACECHARS_LEN = sizeof(_CSTR_WHITESPACECHARS) / sizeof(CHAR);

	constinit const CHAR* _CSTR_BOOLEAN_FALSE = "False";
	constinit const CHAR* _CSTR_BOOLEAN_TRUE = "True";

	constinit const CHAR* _CSTR_ALLOC_STATUS_SUCCESS = "Success";
	constinit const CHAR* _CSTR_ALLOC_STATUS_INVALID_PARAMETER = "InvalidParameter";
	constinit const CHAR* _CSTR_ALLOC_STATUS_NOT_ENOUGH_MEMORY = "NOT_ENOUGH_MEMORY";
	constinit const CHAR* _CSTR_ALLOC_STATUS_NOT_ENOUGH_PAGES = "NOT_ENOUGH_PAGES";
	constinit const CHAR* _CSTR_ALLOC_STATUS_ACCESS_DENIED = "ACCESS_DENIED";
	constinit const CHAR* _CSTR_ALLOC_STATUS_UNKNOWN = "UNKNOWN";

	CHAR* UTF<CHAR>::ToHex(const INT8 value)
	{
		UINT8 val = (UINT8)value;
		_CSTR_HEXSTRING[0] = _CSTR_HEXCHARS[(val >> 4) & 0xF];
		_CSTR_HEXSTRING[1] = _CSTR_HEXCHARS[val & 0xF];
		_CSTR_HEXSTRING[2] = '\0';
		return &_CSTR_HEXSTRING[0];
	}

	CHAR* UTF<CHAR>::ToHex(const INT16 value)
	{
		UINT16 val = (UINT16)value;
		_CSTR_HEXSTRING[0] = _CSTR_HEXCHARS[(val >> 12) & 0xF];
		_CSTR_HEXSTRING[1] = _CSTR_HEXCHARS[(val >> 8) & 0xF];
		_CSTR_HEXSTRING[2] = _CSTR_HEXCHARS[(val >> 4) & 0xF];
		_CSTR_HEXSTRING[3] = _CSTR_HEXCHARS[val & 0xF];
		_CSTR_HEXSTRING[4] = '\0';
		return &_CSTR_HEXSTRING[0];
	}

	CHAR* UTF<CHAR>::ToHex(const INT32 value)
	{
		UINT32 val = (UINT32)value;
		_CSTR_HEXSTRING[0] = _CSTR_HEXCHARS[(val >> 28) & 0xF];
		_CSTR_HEXSTRING[1] = _CSTR_HEXCHARS[(val >> 24) & 0xF];
		_CSTR_HEXSTRING[2] = _CSTR_HEXCHARS[(val >> 20) & 0xF];
		_CSTR_HEXSTRING[3] = _CSTR_HEXCHARS[(val >> 16) & 0xF];
		_CSTR_HEXSTRING[4] = _CSTR_HEXCHARS[(val >> 12) & 0xF];
		_CSTR_HEXSTRING[5] = _CSTR_HEXCHARS[(val >> 8) & 0xF];
		_CSTR_HEXSTRING[6] = _CSTR_HEXCHARS[(val >> 4) & 0xF];
		_CSTR_HEXSTRING[7] = _CSTR_HEXCHARS[val & 0xF];
		_CSTR_HEXSTRING[8] = '\0';
		return &_CSTR_HEXSTRING[0];
	}

	CHAR* UTF<CHAR>::ToHex(const INT64 value)
	{
		UINT64 val = (UINT64)value;
		for (INT8 i = 15; i >= 0; --i)
		{
			_CSTR_HEXSTRING[i] = _CSTR_HEXCHARS[val & 0xF];
			val >>= 4;
		}
		_CSTR_HEXSTRING[16] = '\0';
		return &_CSTR_HEXSTRING[0];
	}

	CHAR* UTF<CHAR>::ToHex(const UINT8 value)
	{
		_CSTR_HEXSTRING[0] = _CSTR_HEXCHARS[(value >> 4) & 0xF];
		_CSTR_HEXSTRING[1] = _CSTR_HEXCHARS[value & 0xF];
		_CSTR_HEXSTRING[2] = '\0';
		return &_CSTR_HEXSTRING[0];
	}

	CHAR* UTF<CHAR>::ToHex(const UINT16 value)
	{
		_CSTR_HEXSTRING[0] = _CSTR_HEXCHARS[(value >> 12) & 0xF];
		_CSTR_HEXSTRING[1] = _CSTR_HEXCHARS[(value >> 8) & 0xF];
		_CSTR_HEXSTRING[2] = _CSTR_HEXCHARS[(value >> 4) & 0xF];
		_CSTR_HEXSTRING[3] = _CSTR_HEXCHARS[value & 0xF];
		_CSTR_HEXSTRING[4] = '\0';
		return &_CSTR_HEXSTRING[0];
	}

	CHAR* UTF<CHAR>::ToHex(const UINT32 value)
	{
		_CSTR_HEXSTRING[0] = _CSTR_HEXCHARS[(value >> 28) & 0xF];
		_CSTR_HEXSTRING[1] = _CSTR_HEXCHARS[(value >> 24) & 0xF];
		_CSTR_HEXSTRING[2] = _CSTR_HEXCHARS[(value >> 20) & 0xF];
		_CSTR_HEXSTRING[3] = _CSTR_HEXCHARS[(value >> 16) & 0xF];
		_CSTR_HEXSTRING[4] = _CSTR_HEXCHARS[(value >> 12) & 0xF];
		_CSTR_HEXSTRING[5] = _CSTR_HEXCHARS[(value >> 8) & 0xF];
		_CSTR_HEXSTRING[6] = _CSTR_HEXCHARS[(value >> 4) & 0xF];
		_CSTR_HEXSTRING[7] = _CSTR_HEXCHARS[value & 0xF];
		_CSTR_HEXSTRING[8] = '\0';
		return &_CSTR_HEXSTRING[0];
	}

	CHAR* UTF<CHAR>::ToHex(const UINT64 value)
	{
		UINT64 val = value;
		for (INT8 i = 15; i >= 0; --i)
		{
			_CSTR_HEXSTRING[i] = _CSTR_HEXCHARS[val & 0xF];
			val >>= 4;
		}
		_CSTR_HEXSTRING[16] = '\0';
		return &_CSTR_HEXSTRING[0];
	}

	CHAR* UTF<CHAR>::ToHex(const VOID_PTR ptr)
	{
		return ToHex((UINT64)ptr);
	}

	void UTF<CHAR>::FreeSplit(CHAR** arr, UINT64 count)
	{
		if (arr == nullptr) return;
		for (UINT64 i = 0; i < count; ++i) if (arr[i] != nullptr) delete[] arr[i];
		delete[] arr;
	}

	void UTF<CHAR>::Free(CHAR* str)
	{
		if (str != nullptr) delete[] str;
	}

	const CHAR* UTF<CHAR>::ToString(const Kernel::System::MemoryManagement::AllocatorStatus status)
	{
		switch (status)
		{
		case Kernel::System::MemoryManagement::AllocatorStatus::Success:
			return _CSTR_ALLOC_STATUS_SUCCESS;
		case Kernel::System::MemoryManagement::AllocatorStatus::InvalidParameters:
			return _CSTR_ALLOC_STATUS_INVALID_PARAMETER;
		case Kernel::System::MemoryManagement::AllocatorStatus::NotEnoughMemory:
			return _CSTR_ALLOC_STATUS_NOT_ENOUGH_MEMORY;
		case Kernel::System::MemoryManagement::AllocatorStatus::NotEnoughPages:
			return _CSTR_ALLOC_STATUS_NOT_ENOUGH_PAGES;
		case Kernel::System::MemoryManagement::AllocatorStatus::AccessDenied:
			return _CSTR_ALLOC_STATUS_ACCESS_DENIED;
		default:
			return _CSTR_ALLOC_STATUS_UNKNOWN;
		}
	}

	CHAR* UTF<CHAR>::ToString(const INT8 value)
	{
		return ToString((INT64)value);
	}

	CHAR* UTF<CHAR>::ToString(const INT16 value)
	{
		return ToString((INT64)value);
	}

	CHAR* UTF<CHAR>::ToString(const INT32 value)
	{
		return ToString((INT64)value);
	}

	CHAR* UTF<CHAR>::ToString(const INT64 value)
	{
		if (value == 0)
		{
			_CSTR_VALUETOSTRING[0] = '0';
			_CSTR_VALUETOSTRING[1] = '\0';
			return &_CSTR_VALUETOSTRING[0];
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
		_CSTR_VALUETOSTRING[len] = '\0';
		while (absVal > 0)
		{
			_CSTR_VALUETOSTRING[--len] = (CHAR)('0' + (absVal % 10));
			absVal /= 10;
		}
		if (isNegative)
		{
			_CSTR_VALUETOSTRING[--len] = '-';
		}
		return &_CSTR_VALUETOSTRING[len];
	}

	CHAR* UTF<CHAR>::ToString(const UINT8 value)
	{
		return ToString((UINT64)value);
	}

	CHAR* UTF<CHAR>::ToString(const UINT16 value)
	{
		return ToString((UINT64)value);
	}

	CHAR* UTF<CHAR>::ToString(const UINT32 value)
	{
		return ToString((UINT64)value);
	}

	CHAR* UTF<CHAR>::ToString(const UINT64 value)
	{
		if (value == 0)
		{
			_CSTR_VALUETOSTRING[0] = '0';
			_CSTR_VALUETOSTRING[1] = '\0';
			return &_CSTR_VALUETOSTRING[0];
		}

		UINT64 val = value;
		INT8 len = 22;
		_CSTR_VALUETOSTRING[len] = '\0';
		while (val > 0)
		{
			_CSTR_VALUETOSTRING[--len] = (CHAR)('0' + (val % 10));
			val /= 10;
		}
		return &_CSTR_VALUETOSTRING[len];
	}

	CHAR* UTF<CHAR>::ToString(const VOID_PTR ptr)
	{
		return ToString((UINT64)ptr);
	}

	const CHAR* UTF<CHAR>::ToString(const BOOLEAN boolean)
	{
		return boolean ? _CSTR_BOOLEAN_TRUE : _CSTR_BOOLEAN_FALSE;
	}

	UINT64 UTF<CHAR>::Length(const CHAR* str)
	{
		if (str == nullptr) return 0;
		UINT64 len = 0;
		while (str[len] != '\0') len++;
		return len;
	}

	Kernel::System::Optional<UINT64> UTF<CHAR>::IndexOf(const CHAR* str, const CHAR* value, UINT64 startIndex, StringCulture culture)
	{
		if (str == nullptr || value == nullptr) return Kernel::System::Optional<UINT64>();

		UINT64 strLength = Length(str);
		UINT64 valueLength = Length(value);

		if (startIndex >= strLength || valueLength == 0 || strLength < valueLength)
		{
			return Kernel::System::Optional<UINT64>();
		}

		for (UINT64 idx = startIndex; idx <= strLength - valueLength; ++idx)
		{
			BOOLEAN match = TRUE;
			for (UINT64 j = 0; j < valueLength; ++j)
			{
				CHAR c1 = str[idx + j];
				CHAR c2 = value[j];
				if (culture == InvariantCultureIgnoreCase || culture == CurrentCultureIgnoreCase || culture == OrdinalIgnoreCase)
				{
					if (c1 >= 'a' && c1 <= 'z') c1 -= 32;
					if (c2 >= 'a' && c2 <= 'z') c2 -= 32;
				}
				if (c1 != c2)
				{
					match = FALSE;
					break;
				}
			}
			if (match) return Kernel::System::Optional<UINT64>(idx);
		}
		return Kernel::System::Optional<UINT64>();
	}

	Kernel::System::Optional<UINT64> UTF<CHAR>::IndexOf(const CHAR* str, const CHAR value, UINT64 startIndex, StringCulture culture)
	{
		CHAR tmp[2] = { value, '\0' };
		return IndexOf(str, &tmp[0], startIndex, culture);
	}

	Kernel::System::Optional<UINT64> UTF<CHAR>::LastIndexOf(const CHAR* str, const CHAR* value, UINT64 startIndex, StringCulture culture)
	{
		if (str == nullptr || value == nullptr) return Kernel::System::Optional<UINT64>();

		UINT64 strLength = Length(str);
		UINT64 valueLength = Length(value);

		if (valueLength == 0 || strLength < valueLength)
		{
			return Kernel::System::Optional<UINT64>();
		}

		UINT64 start = (startIndex == 0 || startIndex > strLength - valueLength) ? (strLength - valueLength) : startIndex;
		for (INT64 idx = (INT64)start; idx >= 0; --idx)
		{
			BOOLEAN match = TRUE;
			for (UINT64 j = 0; j < valueLength; ++j)
			{
				CHAR c1 = str[idx + j];
				CHAR c2 = value[j];
				if (culture == InvariantCultureIgnoreCase || culture == CurrentCultureIgnoreCase || culture == OrdinalIgnoreCase)
				{
					if (c1 >= 'a' && c1 <= 'z') c1 -= 32;
					if (c2 >= 'a' && c2 <= 'z') c2 -= 32;
				}
				if (c1 != c2)
				{
					match = FALSE;
					break;
				}
			}
			if (match) return Kernel::System::Optional<UINT64>((UINT64)idx);
		}
		return Kernel::System::Optional<UINT64>();
	}

	Kernel::System::Optional<UINT64> UTF<CHAR>::LastIndexOf(const CHAR* str, const CHAR value, UINT64 startIndex, StringCulture culture)
	{
		CHAR tmp[2] = { value, '\0' };
		return LastIndexOf(str, &tmp[0], startIndex, culture);
	}

	BOOLEAN UTF<CHAR>::Compare(const CHAR* l, const CHAR* r, StringCulture culture)
	{
		if (l == nullptr || r == nullptr) return (l == r) ? TRUE : FALSE;

		UINT64 lLength = Length(l);
		UINT64 rLength = Length(r);

		if (lLength != rLength) return FALSE;

		for (UINT64 index = 0; index < lLength; index++)
		{
			CHAR lChar = l[index];
			CHAR rChar = r[index];
			if (culture == InvariantCultureIgnoreCase || culture == CurrentCultureIgnoreCase || culture == OrdinalIgnoreCase)
			{
				if (lChar >= 'a' && lChar <= 'z') lChar -= 32;
				if (rChar >= 'a' && rChar <= 'z') rChar -= 32;
			}
			if (lChar != rChar) return FALSE;
		}
		return TRUE;
	}

	BOOLEAN UTF<CHAR>::StartsWith(const CHAR* str, const CHAR* value, StringCulture culture)
	{
		if (str == nullptr || value == nullptr) return FALSE;

		UINT64 strLength = Length(str);
		UINT64 valueLength = Length(value);

		if (strLength < valueLength) return FALSE;

		for (UINT64 index = 0; index < valueLength; index++)
		{
			CHAR lChar = str[index];
			CHAR rChar = value[index];
			if (culture == InvariantCultureIgnoreCase || culture == CurrentCultureIgnoreCase || culture == OrdinalIgnoreCase)
			{
				if (lChar >= 'a' && lChar <= 'z') lChar -= 32;
				if (rChar >= 'a' && rChar <= 'z') rChar -= 32;
			}
			if (lChar != rChar) return FALSE;
		}
		return TRUE;
	}

	BOOLEAN UTF<CHAR>::EndsWith(const CHAR* str, const CHAR* value, StringCulture culture)
	{
		if (str == nullptr || value == nullptr) return FALSE;

		UINT64 strLength = Length(str);
		UINT64 valueLength = Length(value);

		if (strLength < valueLength) return FALSE;

		UINT64 offset = strLength - valueLength;
		for (UINT64 index = 0; index < valueLength; index++)
		{
			CHAR lChar = str[offset + index];
			CHAR rChar = value[index];
			if (culture == InvariantCultureIgnoreCase || culture == CurrentCultureIgnoreCase || culture == OrdinalIgnoreCase)
			{
				if (lChar >= 'a' && lChar <= 'z') lChar -= 32;
				if (rChar >= 'a' && rChar <= 'z') rChar -= 32;
			}
			if (lChar != rChar) return FALSE;
		}
		return TRUE;
	}

	BOOLEAN UTF<CHAR>::Contains(const CHAR* str, const CHAR* value, StringCulture culture)
	{
		return IndexOf(str, value, 0, culture).HasValue();
	}

	BOOLEAN UTF<CHAR>::IsNullOrEmpty(const CHAR* str)
	{
		return (str == nullptr || str[0] == '\0');
	}

	BOOLEAN UTF<CHAR>::IsNullOrWhiteSpace(const CHAR* str)
	{
		if (str == nullptr) return TRUE;

		UINT64 index = 0;
		while (str[index] != '\0')
		{
			BOOLEAN isWhite = FALSE;
			for (UINT64 i = 0; i < _CSTR_WHITESPACECHARS_LEN; i++)
			{
				if ((unsigned char)str[index] == (unsigned char)_CSTR_WHITESPACECHARS[i])
				{
					isWhite = TRUE;
					break;
				}
			}
			if (!isWhite) return FALSE;
			index++;
		}
		return TRUE;
	}

	CHAR* UTF<CHAR>::FromCharArray(CHAR arr[], UINT64 length)
	{
		if (arr == nullptr) return nullptr;

		CHAR* result = new CHAR[length + 1];
		for (UINT64 i = 0; i < length; i++)
		{
			result[i] = arr[i];
		}
		result[length] = '\0';
		return result;
	}

	CHAR* UTF<CHAR>::FromUTF16String(const CHAR16* str)
	{
		if (str == nullptr) return nullptr;
		UINT64 srcLen = UTF<CHAR16>::Length(str);
		CHAR* buf = new CHAR[srcLen * 4 + 1];
		auto res = FromUTF16String(str, buf, srcLen * 4 + 1);
		if (!res.HasValue())
		{
			delete[] buf;
			return nullptr;
		}
		return buf;
	}

	Kernel::System::Optional<UINT64> UTF<CHAR>::FromUTF16String(const CHAR16* src, CHAR* outBuffer, UINT64 outBufferSize)
	{
		if (src == nullptr || outBuffer == nullptr) return Kernel::System::Optional<UINT64>();
		UINT64 srcLen = UTF<CHAR16>::Length(src);
		UINT64 needed = 0;
		for (UINT64 i = 0; i < srcLen; ++i)
		{
			UINT16 w1 = (UINT16)src[i];
			if (w1 >= 0xD800 && w1 <= 0xDBFF)
			{
				if (i + 1 < srcLen && (UINT16)src[i + 1] >= 0xDC00 && (UINT16)src[i + 1] <= 0xDFFF)
				{
					needed += 4;
					++i;
					continue;
				}
				needed += 3;
			}
			else if (w1 >= 0xDC00 && w1 <= 0xDFFF) needed += 3;
			else if (w1 < 0x80) needed += 1;
			else if (w1 < 0x800) needed += 2;
			else needed += 3;
		}

		if (outBufferSize < needed + 1) return Kernel::System::Optional<UINT64>();

		UINT64 out = 0;
		for (UINT64 i = 0; i < srcLen; ++i)
		{
			UINT32 codepoint;
			UINT16 w1 = (UINT16)src[i];
			if (w1 >= 0xD800 && w1 <= 0xDBFF)
			{
				if (i + 1 < srcLen && (UINT16)src[i + 1] >= 0xDC00 && (UINT16)src[i + 1] <= 0xDFFF)
				{
					UINT16 w2 = (UINT16)src[++i];
					codepoint = 0x10000 + (((UINT32)w1 - 0xD800) << 10) + ((UINT32)w2 - 0xDC00);
				}
				else codepoint = 0xFFFD;
			}
			else if (w1 >= 0xDC00 && w1 <= 0xDFFF) codepoint = 0xFFFD;
			else codepoint = w1;

			if (codepoint <= 0x7F)
			{
				outBuffer[out++] = (CHAR)(unsigned char)codepoint;
			}
			else if (codepoint <= 0x7FF)
			{
				outBuffer[out++] = (CHAR)(unsigned char)(0xC0 | ((codepoint >> 6) & 0x1F));
				outBuffer[out++] = (CHAR)(unsigned char)(0x80 | (codepoint & 0x3F));
			}
			else if (codepoint <= 0xFFFF)
			{
				outBuffer[out++] = (CHAR)(unsigned char)(0xE0 | ((codepoint >> 12) & 0x0F));
				outBuffer[out++] = (CHAR)(unsigned char)(0x80 | ((codepoint >> 6) & 0x3F));
				outBuffer[out++] = (CHAR)(unsigned char)(0x80 | (codepoint & 0x3F));
			}
			else
			{
				outBuffer[out++] = (CHAR)(unsigned char)(0xF0 | ((codepoint >> 18) & 0x07));
				outBuffer[out++] = (CHAR)(unsigned char)(0x80 | ((codepoint >> 12) & 0x3F));
				outBuffer[out++] = (CHAR)(unsigned char)(0x80 | ((codepoint >> 6) & 0x3F));
				outBuffer[out++] = (CHAR)(unsigned char)(0x80 | (codepoint & 0x3F));
			}
		}
		outBuffer[out] = '\0';
		return Kernel::System::Optional<UINT64>(out);
	}

	CHAR* UTF<CHAR>::FromUTF8String(const CHAR8* str)
	{
		if (str == nullptr) return nullptr;
		UINT64 srcLen = UTF<CHAR8>::Length(str);
		CHAR* buf = new CHAR[srcLen * 3 + 1];
		auto res = FromUTF8String(str, buf, srcLen * 3 + 1);
		if (!res.HasValue())
		{
			delete[] buf;
			return nullptr;
		}
		return buf;
	}

	Kernel::System::Optional<UINT64> UTF<CHAR>::FromUTF8String(const CHAR8* src, CHAR* outBuffer, UINT64 outBufferSize)
	{
		if (src == nullptr || outBuffer == nullptr) return Kernel::System::Optional<UINT64>();
		UINT64 srcLen = UTF<CHAR8>::Length(src);
		UINT64 needed = 0;
		for (UINT64 i = 0; i < srcLen; )
		{
			unsigned char c = (unsigned char)src[i];
			if (c <= 0x7F) { needed += 1; i += 1; }
			else if ((c & 0xE0) == 0xC0 && i + 1 < srcLen) { needed += 2; i += 2; }
			else if ((c & 0xF0) == 0xE0 && i + 2 < srcLen) { needed += 3; i += 3; }
			else if ((c & 0xF8) == 0xF0 && i + 3 < srcLen) { needed += 4; i += 4; }
			else { needed += 3; i += 1; }
		}

		if (outBufferSize < needed + 1) return Kernel::System::Optional<UINT64>();

		UINT64 out = 0;
		for (UINT64 i = 0; i < srcLen; )
		{
			unsigned char c = (unsigned char)src[i];
			if (c <= 0x7F) { outBuffer[out++] = (CHAR)c; i += 1; }
			else if ((c & 0xE0) == 0xC0 && i + 1 < srcLen && ((unsigned char)src[i + 1] & 0xC0) == 0x80)
			{
				outBuffer[out++] = (CHAR)c;
				outBuffer[out++] = (CHAR)src[i + 1];
				i += 2;
			}
			else if ((c & 0xF0) == 0xE0 && i + 2 < srcLen && ((unsigned char)src[i + 1] & 0xC0) == 0x80 && ((unsigned char)src[i + 2] & 0xC0) == 0x80)
			{
				outBuffer[out++] = (CHAR)c;
				outBuffer[out++] = (CHAR)src[i + 1];
				outBuffer[out++] = (CHAR)src[i + 2];
				i += 3;
			}
			else if ((c & 0xF8) == 0xF0 && i + 3 < srcLen && ((unsigned char)src[i + 1] & 0xC0) == 0x80 && ((unsigned char)src[i + 2] & 0xC0) == 0x80 && ((unsigned char)src[i + 3] & 0xC0) == 0x80)
			{
				outBuffer[out++] = (CHAR)c;
				outBuffer[out++] = (CHAR)src[i + 1];
				outBuffer[out++] = (CHAR)src[i + 2];
				outBuffer[out++] = (CHAR)src[i + 3];
				i += 4;
			}
			else
			{
				outBuffer[out++] = (CHAR)0xEF;
				outBuffer[out++] = (CHAR)0xBF;
				outBuffer[out++] = (CHAR)0xBD;
				i += 1;
			}
		}
		outBuffer[out] = '\0';
		return Kernel::System::Optional<UINT64>(out);
	}
}