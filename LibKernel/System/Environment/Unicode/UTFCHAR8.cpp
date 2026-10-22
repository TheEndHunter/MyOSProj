#include <System/Environment/Unicode/UTFCHAR8.h>

namespace Common::System::Environment
{
	const CHAR8 UTF<CHAR8>::NewLine[3]{ '\r', '\n','\0'};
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

	CHAR8 _UTF8_GUIDTOSTRING[43] = { '{','\0','\0','\0','\0','\0','\0','\0','\0','-','\0','\0','\0','\0','-','\0','\0','\0','\0','-','\0','\0','\0','\0','-','\0','\0','\0','\0','\0','\0','\0','\0','\0','\0','\0','\0','}','\0' };
	constexpr const UINT64 _UTF8_GUIDTOSTRING_LEN = sizeof(_UTF8_GUIDTOSTRING) / sizeof(CHAR8);

	CHAR8 _UTF8_HEXCHARS[17] = { '0','1','2','3','4','5','6','7','8','9','A','B','C','D','E','F' };
	constexpr const UINT64 _UTF8_HEXCHARS_LEN = sizeof(_UTF8_GUIDTOSTRING) / sizeof(CHAR8);

	CHAR8 _UTF8_HEXSTRING[18] = { '\0','\0','\0','\0','\0','\0','\0','\0','\0','\0','\0','\0','\0','\0','\0','\0','\0','\0' };
	constexpr const UINT64 _UTF8_HEXSTRING_LEN = sizeof(_UTF8_GUIDTOSTRING) / sizeof(CHAR8);

	CHAR8 _UTF8_VALUETOSTRING[23] = { '\0','\0','\0','\0','\0','\0','\0','\0','\0','\0','\0','\0','\0','\0','\0','\0','\0','\0','\0','\0','\0','\0','\0' };
	constexpr const UINT64 _UTF8_VALUETOSTRING_LEN = sizeof(_UTF8_GUIDTOSTRING) / sizeof(CHAR8);

	CHAR8 _UTF8_WHITESPACECHARS[8] = { 0x09,0x0A,0x0B,0x0C,0x0D,0x20,0x85,0xA0 };
	constexpr const UINT64 _UTF8_WHITESPACECHARS_LEN = sizeof(_UTF8_GUIDTOSTRING) / sizeof(CHAR8);

	constexpr const CHAR8* _UTF8_ABORTED = "ABORTED";
	constexpr const CHAR8* _UTF8_ACCESS_DENIED = "ACCESS_DENIED";
	constexpr const CHAR8* _UTF8_ALREADY_STARTED = "ALREADY_STARTED";
	constexpr const CHAR8* _UTF8_BAD_BUFFER_SIZE = "BadBufferSize";
	constexpr const CHAR8* _UTF8_BOOLEAN_FALSE = "False";
	constexpr const CHAR8* _UTF8_BOOLEAN_TRUE = "True";
	constexpr const CHAR8* _UTF8_BUFFER_TOO_SMALL = "BufferTooSmall";
	constexpr const CHAR8* _UTF8_COMPROMISED_DATA = "COMPROMISED_DATA";
	constexpr const CHAR8* _UTF8_CRC_ERROR = "CRC_ERROR";
	constexpr const CHAR8* _UTF8_DEVICE_ERROR = "DEVICE_ERROR";
	constexpr const CHAR8* _UTF8_END_OF_FILE = "END_OF_FILE";
	constexpr const CHAR8* _UTF8_END_OF_MEDIA = "END_OF_MEDIA";
	constexpr const CHAR8* _UTF8_HTTP_ERROR = "HTTP_ERROR";
	constexpr const CHAR8* _UTF8_ICMP_ERROR = "ICMP_ERROR";
	constexpr const CHAR8* _UTF8_INCOMPATIBLE_VERSION = "INCOMPATIBLE_VERSION";
	constexpr const CHAR8* _UTF8_INVALID_LANGUAGE = "INVALID_LANGUAGE";
	constexpr const CHAR8* _UTF8_INVALID_PARAMETER = "InvalidParameter";
	constexpr const CHAR8* _UTF8_IP_ADDRESS_CONFLICT = "IP_ADDRESS_CONFLICT";
	constexpr const CHAR8* _UTF8_LOAD_ERROR = "LoadError";
	constexpr const CHAR8* _UTF8_MEDIA_CHANGED = "MEDIA_CHANGED";
	constexpr const CHAR8* _UTF8_NO_MAPPING = "NO_MAPPING";
	constexpr const CHAR8* _UTF8_NO_MEDIA = "NO_MEDIA";
	constexpr const CHAR8* _UTF8_NO_RESPONSE = "NO_RESPONSE";
	constexpr const CHAR8* _UTF8_NOT_FOUND = "NOT_FOUND";
	constexpr const CHAR8* _UTF8_NOT_READY = "NotReady";
	constexpr const CHAR8* _UTF8_NOT_STARTED = "NOT_STARTED";
	constexpr const CHAR8* _UTF8_OutOfResources = "OutOfResources";
	constexpr const CHAR8* _UTF8_PROTOCOL_ERROR = "PROTOCOL_ERROR";
	constexpr const CHAR8* _UTF8_SECURITY_VIOLATION = "SECURITY_VIOLATION";
	constexpr const CHAR8* _UTF8_SUCCESS = "Success";
	constexpr const CHAR8* _UTF8_TFTP_ERROR = "TFTP_ERROR";
	constexpr const CHAR8* _UTF8_TIMEOUT = "TIMEOUT";
	constexpr const CHAR8* _UTF8_UNSUPPORTED = "Unsupported";
	constexpr const CHAR8* _UTF8_VOLUME_CORRUPTED = "VOLUME_CORRUPTED";
	constexpr const CHAR8* _UTF8_VOLUME_FULL = "VOLUME_FULL";
	constexpr const CHAR8* _UTF8_WARN_BUFFER_TOO_SMALL = "WARN_BUFFER_TOO_SMALL";
	constexpr const CHAR8* _UTF8_WARN_DELETE_FAILURE = "WARN_DELETE_FAILURE";
	constexpr const CHAR8* _UTF8_WARN_FILE_SYSTEM = "WARN_FILE_SYSTEM";
	constexpr const CHAR8* _UTF8_WARN_RESET_REQUIRED = "WARN_RESET_REQUIRED";
	constexpr const CHAR8* _UTF8_WARN_STALE_DATA = "WARN_STALE_DATA";
	constexpr const CHAR8* _UTF8_WARN_UNKNOWN_GLYPH = "WARN_UNKNOWN_GLYPH";
	constexpr const CHAR8* _UTF8_WARN_WRITE_FAILURE = "WARN_WRITE_FAILURE";
	constexpr const CHAR8* _UTF8_WRITE_PROTECTED = "WRITE_PROTECTED";

	constexpr const CHAR8* _UTF8_ALLOC_STATUS_SUCCESS = "Success";
	constexpr const CHAR8* _UTF8_ALLOC_STATUS_INVALID_PARAMETER = "InvalidParameter";
	constexpr const CHAR8* _UTF8_ALLOC_STATUS_NOT_ENOUGH_MEMORY = "NOT_ENOUGH_MEMORY";
	constexpr const CHAR8* _UTF8_ALLOC_STATUS_NOT_ENOUGH_PAGES = "NOT_ENOUGH_PAGES";
	constexpr const CHAR8* _UTF8_ALLOC_STATUS_ACCESS_DENIED = "ACCESS_DENIED";
	constexpr const CHAR8* _UTF8_ALLOC_STATUS_UNKNOWN = "UNKNOWN";
	
    CHAR8* UTF<CHAR8>::ToHex(const INT16 value)
    {
        if (value < 0)
        {
            INT16 abs = -value;
            _UTF8_HEXSTRING[0] = '-';
            _UTF8_HEXSTRING[1] = _UTF8_HEXCHARS[(abs >> 12) & 0xF];
            _UTF8_HEXSTRING[2] = _UTF8_HEXCHARS[(abs >> 8) & 0xF];
            _UTF8_HEXSTRING[3] = _UTF8_HEXCHARS[(abs >> 4) & 0xF];
            _UTF8_HEXSTRING[4] = _UTF8_HEXCHARS[abs & 0xF];
        _UTF8_HEXSTRING[5] = '\0';
        }
        else
        {
            _UTF8_HEXSTRING[0] = _UTF8_HEXCHARS[(value >> 12) & 0xF];
            _UTF8_HEXSTRING[1] = _UTF8_HEXCHARS[(value >> 8) & 0xF];
            _UTF8_HEXSTRING[2] = _UTF8_HEXCHARS[(value >> 4) & 0xF];
            _UTF8_HEXSTRING[3] = _UTF8_HEXCHARS[value & 0xF];
            _UTF8_HEXSTRING[4] = '\0';
        }
        return &_UTF8_HEXSTRING[0];
    }


	CHAR8* UTF<CHAR8>::ToHex(const INT32 value)
	{
		if (value < 0)
		{
			INT32 abs = -value;
			_UTF8_HEXSTRING[0] = u'-';
			_UTF8_HEXSTRING[1] = _UTF8_HEXCHARS[(abs >> 28) & 0xF];
			_UTF8_HEXSTRING[2] = _UTF8_HEXCHARS[(abs >> 24) & 0xF];
			_UTF8_HEXSTRING[3] = _UTF8_HEXCHARS[(abs >> 20) & 0xF];
			_UTF8_HEXSTRING[4] = _UTF8_HEXCHARS[(abs >> 16) & 0xF];
			_UTF8_HEXSTRING[5] = _UTF8_HEXCHARS[(abs >> 12) & 0xF];
			_UTF8_HEXSTRING[6] = _UTF8_HEXCHARS[(abs >> 8) & 0xF];
			_UTF8_HEXSTRING[7] = _UTF8_HEXCHARS[(abs >> 4) & 0xF];
			_UTF8_HEXSTRING[8] = _UTF8_HEXCHARS[abs & 0xF];
			_UTF8_HEXSTRING[9] = '\0';
		}
		else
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
		}
		return &_UTF8_HEXSTRING[0];
	}

	CHAR8* UTF<CHAR8>::ToHex(const INT64 value)
	{
		if (value < 0)
		{
			INT64 abs = -value;
			_UTF8_HEXSTRING[0] = '-';
			_UTF8_HEXSTRING[1] = _UTF8_HEXCHARS[(abs >> 60) & 0xF];
			_UTF8_HEXSTRING[2] = _UTF8_HEXCHARS[(abs >> 56) & 0xF];
			_UTF8_HEXSTRING[3] = _UTF8_HEXCHARS[(abs >> 52) & 0xF];
			_UTF8_HEXSTRING[4] = _UTF8_HEXCHARS[(abs >> 48) & 0xF];
			_UTF8_HEXSTRING[5] = _UTF8_HEXCHARS[(abs >> 44) & 0xF];
			_UTF8_HEXSTRING[6] = _UTF8_HEXCHARS[(abs >> 40) & 0xF];
			_UTF8_HEXSTRING[7] = _UTF8_HEXCHARS[(abs >> 36) & 0xF];
			_UTF8_HEXSTRING[8] = _UTF8_HEXCHARS[(abs >> 32) & 0xF];
			_UTF8_HEXSTRING[9] = _UTF8_HEXCHARS[(abs >> 28) & 0xF];
			_UTF8_HEXSTRING[10] = _UTF8_HEXCHARS[(abs >> 24) & 0xF];
			_UTF8_HEXSTRING[11] = _UTF8_HEXCHARS[(abs >> 20) & 0xF];
			_UTF8_HEXSTRING[12] = _UTF8_HEXCHARS[(abs >> 16) & 0xF];
			_UTF8_HEXSTRING[13] = _UTF8_HEXCHARS[(abs >> 12) & 0xF];
			_UTF8_HEXSTRING[14] = _UTF8_HEXCHARS[(abs >> 8) & 0xF];
			_UTF8_HEXSTRING[15] = _UTF8_HEXCHARS[(abs >> 4) & 0xF];
			_UTF8_HEXSTRING[16] = _UTF8_HEXCHARS[abs & 0xF];
			_UTF8_HEXSTRING[17] = '\0';
		}
		else
		{
			_UTF8_HEXSTRING[0] = _UTF8_HEXCHARS[(value >> 60) & 0xF];
			_UTF8_HEXSTRING[1] = _UTF8_HEXCHARS[(value >> 56) & 0xF];
			_UTF8_HEXSTRING[2] = _UTF8_HEXCHARS[(value >> 52) & 0xF];
			_UTF8_HEXSTRING[3] = _UTF8_HEXCHARS[(value >> 48) & 0xF];
			_UTF8_HEXSTRING[4] = _UTF8_HEXCHARS[(value >> 44) & 0xF];
			_UTF8_HEXSTRING[5] = _UTF8_HEXCHARS[(value >> 40) & 0xF];
			_UTF8_HEXSTRING[6] = _UTF8_HEXCHARS[(value >> 36) & 0xF];
			_UTF8_HEXSTRING[7] = _UTF8_HEXCHARS[(value >> 32) & 0xF];
			_UTF8_HEXSTRING[8] = _UTF8_HEXCHARS[(value >> 28) & 0xF];
			_UTF8_HEXSTRING[9] = _UTF8_HEXCHARS[(value >> 24) & 0xF];
			_UTF8_HEXSTRING[10] = _UTF8_HEXCHARS[(value >> 20) & 0xF];
			_UTF8_HEXSTRING[11] = _UTF8_HEXCHARS[(value >> 16) & 0xF];
			_UTF8_HEXSTRING[12] = _UTF8_HEXCHARS[(value >> 12) & 0xF];
			_UTF8_HEXSTRING[13] = _UTF8_HEXCHARS[(value >> 8) & 0xF];
			_UTF8_HEXSTRING[14] = _UTF8_HEXCHARS[(value >> 4) & 0xF];
			_UTF8_HEXSTRING[15] = _UTF8_HEXCHARS[value & 0xF];
			_UTF8_HEXSTRING[16] = '\0';
		}
		return &_UTF8_HEXSTRING[0];
	}

	CHAR8* UTF<CHAR8>::ToHex(const INT8 value)
	{
		if (value < 0)
		{
			INT8 abs = -value;
			_UTF8_HEXSTRING[0] = '-';
			_UTF8_HEXSTRING[1] = _UTF8_HEXCHARS[(abs >> 4) & 0xF];
			_UTF8_HEXSTRING[2] = _UTF8_HEXCHARS[abs & 0xF];
			_UTF8_HEXSTRING[3] = '\0';
		}
		else
		{
			_UTF8_HEXSTRING[0] = _UTF8_HEXCHARS[(value >> 4) & 0xF];
			_UTF8_HEXSTRING[1] = _UTF8_HEXCHARS[value & 0xF];
			_UTF8_HEXSTRING[2] = '\0';
		}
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
		_UTF8_HEXSTRING[0] = _UTF8_HEXCHARS[(value >> 60) & 0xF];
		_UTF8_HEXSTRING[1] = _UTF8_HEXCHARS[(value >> 56) & 0xF];
		_UTF8_HEXSTRING[2] = _UTF8_HEXCHARS[(value >> 52) & 0xF];
		_UTF8_HEXSTRING[3] = _UTF8_HEXCHARS[(value >> 48) & 0xF];
		_UTF8_HEXSTRING[4] = _UTF8_HEXCHARS[(value >> 44) & 0xF];
		_UTF8_HEXSTRING[5] = _UTF8_HEXCHARS[(value >> 40) & 0xF];
		_UTF8_HEXSTRING[6] = _UTF8_HEXCHARS[(value >> 36) & 0xF];
		_UTF8_HEXSTRING[7] = _UTF8_HEXCHARS[(value >> 32) & 0xF];
		_UTF8_HEXSTRING[8] = _UTF8_HEXCHARS[(value >> 28) & 0xF];
		_UTF8_HEXSTRING[9] = _UTF8_HEXCHARS[(value >> 24) & 0xF];
		_UTF8_HEXSTRING[10] = _UTF8_HEXCHARS[(value >> 20) & 0xF];
		_UTF8_HEXSTRING[11] = _UTF8_HEXCHARS[(value >> 16) & 0xF];
		_UTF8_HEXSTRING[12] = _UTF8_HEXCHARS[(value >> 12) & 0xF];
		_UTF8_HEXSTRING[13] = _UTF8_HEXCHARS[(value >> 8) & 0xF];
		_UTF8_HEXSTRING[14] = _UTF8_HEXCHARS[(value >> 4) & 0xF];
		_UTF8_HEXSTRING[15] = _UTF8_HEXCHARS[value & 0xF];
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

	CHAR8* UTF<CHAR8>::ToHex(const VOID_PTR ptr)
	{
		UINT64 value = (UINT64)ptr;
		_UTF8_HEXSTRING[0] = _UTF8_HEXCHARS[(value >> 60) & 0xF];
		_UTF8_HEXSTRING[1] = _UTF8_HEXCHARS[(value >> 56) & 0xF];
		_UTF8_HEXSTRING[2] = _UTF8_HEXCHARS[(value >> 52) & 0xF];
		_UTF8_HEXSTRING[3] = _UTF8_HEXCHARS[(value >> 48) & 0xF];
		_UTF8_HEXSTRING[4] = _UTF8_HEXCHARS[(value >> 44) & 0xF];
		_UTF8_HEXSTRING[5] = _UTF8_HEXCHARS[(value >> 40) & 0xF];
		_UTF8_HEXSTRING[6] = _UTF8_HEXCHARS[(value >> 36) & 0xF];
		_UTF8_HEXSTRING[7] = _UTF8_HEXCHARS[(value >> 32) & 0xF];
		_UTF8_HEXSTRING[8] = _UTF8_HEXCHARS[(value >> 28) & 0xF];
		_UTF8_HEXSTRING[9] = _UTF8_HEXCHARS[(value >> 24) & 0xF];
		_UTF8_HEXSTRING[10] = _UTF8_HEXCHARS[(value >> 20) & 0xF];
		_UTF8_HEXSTRING[11] = _UTF8_HEXCHARS[(value >> 16) & 0xF];
		_UTF8_HEXSTRING[12] = _UTF8_HEXCHARS[(value >> 12) & 0xF];
		_UTF8_HEXSTRING[13] = _UTF8_HEXCHARS[(value >> 8) & 0xF];
		_UTF8_HEXSTRING[14] = _UTF8_HEXCHARS[(value >> 4) & 0xF];
		_UTF8_HEXSTRING[15] = _UTF8_HEXCHARS[value & 0xF];
		_UTF8_HEXSTRING[16] = '\0';
		return &_UTF8_HEXSTRING[0];
	}

	const CHAR8* UTF<CHAR8>::ToString(const Common::System::MemoryManagement::AllocatorStatus status)
	{
		switch (status)
		{
		case Common::System::MemoryManagement::AllocatorStatus::Success:
			return _UTF8_ALLOC_STATUS_SUCCESS;
		case Common::System::MemoryManagement::AllocatorStatus::InvalidParameters:
			return _UTF8_ALLOC_STATUS_INVALID_PARAMETER;
		case Common::System::MemoryManagement::AllocatorStatus::NotEnoughMemory:
			return _UTF8_ALLOC_STATUS_NOT_ENOUGH_MEMORY;
		case Common::System::MemoryManagement::AllocatorStatus::NotEnoughPages:
			return _UTF8_ALLOC_STATUS_NOT_ENOUGH_PAGES;
		case Common::System::MemoryManagement::AllocatorStatus::AccessDenied:
			return _UTF8_ALLOC_STATUS_ACCESS_DENIED;
		default:
			return _UTF8_ALLOC_STATUS_UNKNOWN;
		}
	}

	CHAR8* UTF<CHAR8>::ToString(const INT16 value)
	{
		if (value == 0)
		{
			_UTF8_VALUETOSTRING[0] = '0';
			_UTF8_VALUETOSTRING[1] = '\0';
			return &_UTF8_VALUETOSTRING[0];
		}

		INT16 i = value;
		INT8 len = 6;
		_UTF8_VALUETOSTRING[len] = '\0';
		BOOLEAN isNegative = false;
		if (i < 0)
		{
			isNegative = true;
			i = -i; // make it positive
		}
		for (; i > 0; i /= 10)
		{
			_UTF8_VALUETOSTRING[--len] = (i % 10) + '0';
		}
		if (isNegative)
		{
			_UTF8_VALUETOSTRING[--len] = '-';
		}
		return &_UTF8_VALUETOSTRING[len];
	}

	CHAR8* UTF<CHAR8>::ToString(const INT32 value)
	{
		if (value == 0)
		{
			_UTF8_VALUETOSTRING[0] = '0';
			_UTF8_VALUETOSTRING[1] = '\0';
			return &_UTF8_VALUETOSTRING[0];
		}

		INT32 i = value;
		INT8 len = 11;
		_UTF8_VALUETOSTRING[len] = '\0';
		BOOLEAN isNegative = false;
		if (i < 0)
		{
			isNegative = true;
			i = -i; // make it positive
		}
		for (; i > 0; i /= 10)
		{
			_UTF8_VALUETOSTRING[--len] = (i % 10) + '0';
		}
		if (isNegative)
		{
			_UTF8_VALUETOSTRING[--len] = '-';
		}
		return &_UTF8_VALUETOSTRING[len];
	}

	CHAR8* UTF<CHAR8>::ToString(const INT64 value)
	{
		if (value == 0)
		{
			_UTF8_VALUETOSTRING[0] = '0';
			_UTF8_VALUETOSTRING[1] = '\0';
			return &_UTF8_VALUETOSTRING[0];
		}

		INT64 i = value;
		INT8 len = 21;
		_UTF8_VALUETOSTRING[len] = '\0';
		BOOLEAN isNegative = false;
		if (i < 0)
		{
			isNegative = true;
			i = -i; // make it positive
		}
		for (; i > 0; i /= 10)
		{
			_UTF8_VALUETOSTRING[--len] = (i % 10) + '0';
		}
		if (isNegative)
		{
			_UTF8_VALUETOSTRING[--len] = '-';
		}
		return &_UTF8_VALUETOSTRING[len];
	}

	CHAR8* UTF<CHAR8>::ToString(const INT8 value)
	{
		if (value == 0)
		{
			_UTF8_VALUETOSTRING[0] = '0';
			_UTF8_VALUETOSTRING[1] = '\0';
			return &_UTF8_VALUETOSTRING[0];
		}

		INT8 i = value;
		INT8 len = 4;
		_UTF8_VALUETOSTRING[len] = '\0';
		BOOLEAN isNegative = false;
		if (i < 0)
		{
			isNegative = true;
			i = -i; // make it positive
		}
		for (; i > 0; i /= 10)
		{
			_UTF8_VALUETOSTRING[--len] = (i % 10) + '0';
		}
		if (isNegative)
		{
			_UTF8_VALUETOSTRING[--len] = '-';
		}
		return &_UTF8_VALUETOSTRING[len];
	}

	CHAR8* UTF<CHAR8>::ToString(const UINT16 value)
	{
		if (value == 0)
		{
			_UTF8_VALUETOSTRING[0] = '0';
			_UTF8_VALUETOSTRING[1] = '\0';
			return &_UTF8_VALUETOSTRING[0];
		}

		UINT16 i = value;
		INT8 len = 5;
		_UTF8_VALUETOSTRING[len] = '\0';
		for (; i > 0; i /= 10)
		{
			_UTF8_VALUETOSTRING[--len] = (i % 10) + '0';
		}
		return &_UTF8_VALUETOSTRING[len];
	}

	CHAR8* UTF<CHAR8>::ToString(const UINT32 value)
	{
		if (value == 0)
		{
			_UTF8_VALUETOSTRING[0] = '0';
			_UTF8_VALUETOSTRING[1] = '\0';
			return &_UTF8_VALUETOSTRING[0];
		}

		UINT32 i = value;
		INT8 len = 10;
		_UTF8_VALUETOSTRING[len] = '\0';
		for (; i > 0; i /= 10)
		{
			_UTF8_VALUETOSTRING[--len] = (i % 10) + '0';
		}
		return &_UTF8_VALUETOSTRING[len];
	}

	CHAR8* UTF<CHAR8>::ToString(const UINT64 value)
	{
		if (value == 0)
		{
			_UTF8_VALUETOSTRING[0] = '0';
			_UTF8_VALUETOSTRING[1] = '\0';
			return &_UTF8_VALUETOSTRING[0];
		}

		UINT64 i = value;
		INT8 len = 20;
		_UTF8_VALUETOSTRING[len] = '\0';
		for (; i > 0; i /= 10)
		{
			_UTF8_VALUETOSTRING[--len] = (i % 10) + '0';
		}
		return &_UTF8_VALUETOSTRING[len];
	}

	CHAR8* UTF<CHAR8>::ToString(const UINT8 value)
	{
		if (value == 0)
		{
			_UTF8_VALUETOSTRING[0] = '0';
			_UTF8_VALUETOSTRING[1] = '\0';
			return &_UTF8_VALUETOSTRING[0];
		}

		UINT8 i = value;
		INT8 len = 3;
		_UTF8_VALUETOSTRING[len] = '\0';
		for (; i > 0; i /= 10)
		{
			_UTF8_VALUETOSTRING[--len] = (i % 10) + '0';
		}
		return &_UTF8_VALUETOSTRING[len];
	}

	CHAR8* UTF<CHAR8>::ToString(const VOID_PTR ptr)
	{
		UINT64 value = (UINT64)ptr;
		if (value == 0)
		{
			_UTF8_VALUETOSTRING[0] = '0';
			_UTF8_VALUETOSTRING[1] = '\0';
			return &_UTF8_VALUETOSTRING[0];
		}

		UINT64 i = value;
		INT8 len = 20;
		_UTF8_VALUETOSTRING[len] = '\0';
		for (; i > 0; i /= 10)
		{
			_UTF8_VALUETOSTRING[--len] = (i % 10) + '0';
		}
		return &_UTF8_VALUETOSTRING[len];
	}

	const CHAR8* UTF<CHAR8>::ToString(const BOOLEAN boolean)
	{
		if (boolean)
		{
			return _UTF8_BOOLEAN_TRUE;
		}
		else
		{
			return _UTF8_BOOLEAN_FALSE;
		}
	}

    UINT64 UTF<CHAR8>::Length(const CHAR8* str)
    {
        if (str == nullptr)
        {
            return 0;
        }

        UINT64 len = 0;
        while (str[len] != '\0')
        {
            len++;
        }
        return len;
    }

	BOOLEAN UTF<CHAR8>::Compare(const CHAR8* l, const CHAR8* r, StringCulture culture)
	{
		/*Check for isNullOrEmpty and Lengths, if they don't match, return FALSE*/

        if (l == nullptr || r == nullptr)
        {
            return FALSE;
        }

        UINT64 lLength = Length(l);
        UINT64 rLength = Length(r);

        if (lLength != rLength)
        {
            return FALSE;
        }

		switch (culture)
		{
		case Common::System::Environment::InvariantCulture:
		case Common::System::Environment::CurrentCulture:
		case Common::System::Environment::Ordinal:
		{
			/*Binary Comparison of string*/

			for (UINT64 index = 0; index < lLength; index++)
			{
				if (l[index] != r[index])
				{
					return FALSE;
				}
			}
			return TRUE;
		}
		case Common::System::Environment::InvariantCultureIgnoreCase:
		case Common::System::Environment::CurrentCultureIgnoreCase:
		case Common::System::Environment::OrdinalIgnoreCase:
		{
			/*Binary Comparison, Ignoring Case of string*/

			UINT64 index = 0;

			for (UINT64 index = 0; index < lLength; index++)
			{
				CHAR8 lChar = l[index];
				CHAR8 rChar = r[index];
				/*If the character is a lower case letter, switch it to upper for comparison*/
				if (lChar >= 'a' && lChar <= 'z')
				{
					lChar -= 32;
				}
				if (rChar >= 'a' && rChar <= 'z')
				{
					rChar -= 32;
				}

				if (lChar != rChar)
				{
					return FALSE;
				}
			}
			return TRUE;
		}
		default:
			return FALSE;
		}
	}

	BOOLEAN UTF<CHAR8>::StartsWith(const CHAR8* str, const CHAR8* value, StringCulture culture)
	{
        if (str == nullptr || value == nullptr)
        {
            return FALSE;
        }

        BOOLEAN l = IsNullOrEmpty(str);
        BOOLEAN r = IsNullOrEmpty(value);
        if (l && r)
        {
            return TRUE;
        }
        if (l || r)
        {
            return FALSE;
        }

        UINT64 strLength = Length(str);
        UINT64 valueLength = Length(value);
        if (valueLength == 0)
        {
            return FALSE;
        }

        if (strLength < valueLength)
        {
            return FALSE;
        }

		switch (culture)
		{
		case Common::System::Environment::InvariantCulture:
		case Common::System::Environment::CurrentCulture:
		case Common::System::Environment::Ordinal:
		{
			for (UINT64 index = 0; index < valueLength; index++)
			{
				if (str[index] != value[index])
				{
					return FALSE;
				}
			}
			return TRUE;
		}
		case Common::System::Environment::InvariantCultureIgnoreCase:
		case Common::System::Environment::CurrentCultureIgnoreCase:
		case Common::System::Environment::OrdinalIgnoreCase:
		{
			for (UINT64 index = 0; index < valueLength; index++)
			{
				CHAR8 lChar = str[index];
				CHAR8 rChar = value[index];
				/*If the character is a lower case letter, switch it to upper for comparison*/
				if (lChar >= 'a' && lChar <= 'z')
				{
					lChar -= 32;
				}
				if (rChar >= 'a' && rChar <= 'z')
				{
					rChar -= 32;
				}

				if (lChar != rChar)
				{
					return FALSE;
				}
			}
			return TRUE;
		}
		default:
			return FALSE;
		}
	}

	BOOLEAN UTF<CHAR8>::EndsWith(const CHAR8* str, const CHAR8* value, StringCulture culture)
	{
		BOOLEAN l = IsNullOrEmpty(str);
		BOOLEAN r = IsNullOrEmpty(value);
		if (l == r)
		{
			return TRUE;
		}
		if (l || r)
		{
			return FALSE;
		}

        UINT64 strLength = Length(str);
        UINT64 valueLength = Length(value);
        if (valueLength == 0)
        {
            return FALSE;
        }

        if (strLength < valueLength)
        {
            return FALSE;
        }

		switch (culture)
		{
		case Common::System::Environment::InvariantCulture:
		case Common::System::Environment::CurrentCulture:
		case Common::System::Environment::Ordinal:
		{
            for (UINT64 index = 0; index < valueLength; index++)
            {
                if (str[strLength - valueLength + index] != value[index])
                {
                    return FALSE;
                }
            }
            return TRUE;
		}
		case Common::System::Environment::InvariantCultureIgnoreCase:
		case Common::System::Environment::CurrentCultureIgnoreCase:
		case Common::System::Environment::OrdinalIgnoreCase:
		{
            for (UINT64 index = 0; index < valueLength; index++)
            {
                CHAR8 lChar = str[strLength - valueLength + index];
                CHAR8 rChar = value[index];
				/*If the character is a lower case letter, switch it to upper for comparison*/
				if (lChar >= 'a' && lChar <= 'z')
				{
					lChar -= 32;
				}
				if (rChar >= 'a' && rChar <= 'z')
				{
					rChar -= 32;
				}

				if (lChar != rChar)
				{
					return FALSE;
				}
			}
			return TRUE;
		}
		default:
			return FALSE;
		}

	}

	BOOLEAN UTF<CHAR8>::Contains(const CHAR8* str, const CHAR8* value, StringCulture culture)
	{
		BOOLEAN l = IsNullOrEmpty(str);
		BOOLEAN r = IsNullOrEmpty(value);
		if (l == r)
		{
			return TRUE;
		}
		if (l || r)
		{
			return FALSE;
		}

		

        UINT64 strLength = Length(str);
        UINT64 valueLength = Length(value);
        if (strLength == 0 || valueLength == 0)
        {
            return FALSE;
        }

		if (strLength < valueLength)
		{
			return FALSE;
		}

		switch (culture)
		{
		case Common::System::Environment::InvariantCulture:
		case Common::System::Environment::CurrentCulture:
		case Common::System::Environment::Ordinal:
		{
			UINT64 index = 0;
            for (UINT64 index = 0; index <= strLength - valueLength; index++)
			{
				if (str[index] == value[0])
				{
					BOOLEAN match = TRUE;
					for (UINT64 i = 0; i < valueLength; i++)
					{
						if (str[index + i] != value[i])
						{
							match = FALSE;
							break;
						}
					}

					if (match)
					{
						return TRUE;
					}
				}
			}
			return FALSE;
		}
		case Common::System::Environment::InvariantCultureIgnoreCase:
		case Common::System::Environment::CurrentCultureIgnoreCase:
		case Common::System::Environment::OrdinalIgnoreCase:
		{
			UINT64 index = 0;
            for (UINT64 index = 0; index <= strLength - valueLength; index++)
			{
				CHAR8 lChar = str[index];
				CHAR8 rChar = value[0];

				/*If the character is a lower case letter, switch it to upper for comparison*/

				if (lChar >= 'a' && lChar <= 'z')
				{
					lChar -= 32;
				}
				if (rChar >= 'a' && rChar <= 'z')
				{
					rChar -= 32;
				}

                if (lChar == rChar)
				{
					BOOLEAN match = TRUE;
					for (UINT64 i = 0; i < valueLength; i++)
					{
						CHAR8 lChar2 = str[index + i];
						CHAR8 rChar2 = value[i];
						/*If the character is a lower case letter, switch it to upper for comparison*/
						if (lChar2 >= 'a' && lChar2 <= 'z')
						{
							lChar2 -= 32;
						}
						if (rChar2 >= 'a' && rChar2 <= 'z')
						{
							rChar2 -= 32;
						}

                        if (lChar2 != rChar2)
						{
							match = FALSE;
							break;
						}
					}

					if (match)
					{
						return TRUE;
					}
				}
			}
			return FALSE;
		}
		default:
			return FALSE;
		}
	}

    BOOLEAN UTF<CHAR8>::IsNullOrEmpty(const CHAR8* str)
    {
        if (str == nullptr)
        {
            return TRUE;
        }

        if (str[0] == '\0')
        {
            return TRUE;
        }

        return FALSE;
    }

	BOOLEAN UTF<CHAR8>::IsNullOrWhiteSpace(const CHAR8* str)
	{
        if (str == nullptr)
        {
            return TRUE;
        }

        if (str[0] == '\0')
        {
            return TRUE;
        }

        UINT64 index = 0;
        while (str[index] != '\0')
        {
            BOOLEAN isWhite = FALSE;
            for (UINT64 i = 0; i < _UTF8_WHITESPACECHARS_LEN; i++)
            {
                if ((unsigned char)str[index] == (unsigned char)_UTF8_WHITESPACECHARS[i])
                {
                    isWhite = TRUE;
                    break;
                }
            }
            if (!isWhite)
            {
                return FALSE;
            }
            index++;
        }
        return TRUE;
	}
    BOOLEAN UTF<CHAR8>::IsNullEmptyOrWhiteSpace(const CHAR8* str)
    {
        return IsNullOrWhiteSpace(str) || IsNullOrEmpty(str);
    }
	CHAR8* UTF<CHAR8>::FromCharArray(CHAR8 arr[], UINT64 Length)
	{
		/*Convert from CHAR8 Array to UTF<CHAR8> String*/

		if (arr == nullptr)
		{
			return nullptr;
		}
		CHAR8* result = new CHAR8[Length + 1];

		for (UINT64 i = 0; i < Length; i++)
		{
			result[i] = arr[i];
		}
        result[Length] = '\0';

		return result;
	}
	CHAR8* UTF<CHAR8>::FromUTF16String(const CHAR16* str)
	{
		/* Convert full UTF-16 to UTF-8, handling surrogate pairs and invalid sequences.
		   Invalid sequences are replaced with U+FFFD. */

		if (str == nullptr)
		{
			return nullptr;
		}

		UINT64 srcLen = UTF<CHAR16>::Length(str);

		// First pass: compute needed UTF-8 bytes
		UINT64 needed = 0;
		for (UINT64 i = 0; i < srcLen; ++i)
		{
			UINT16 w1 = (UINT16)str[i];
			if (w1 >= 0xD800 && w1 <= 0xDBFF)
			{
				// high surrogate
				if (i + 1 < srcLen)
				{
					UINT16 w2 = (UINT16)str[i + 1];
					if (w2 >= 0xDC00 && w2 <= 0xDFFF)
					{
						needed += 4; // valid pair -> U+10000..U+10FFFF
						i++; // consume low surrogate
						continue;
					}
				}
				// unpaired high surrogate -> replacement U+FFFD
				needed += 3;
			}
			else if (w1 >= 0xDC00 && w1 <= 0xDFFF)
			{
				// unpaired low surrogate
				needed += 3;
			}
			else if (w1 < 0x80)
			{
				needed += 1;
			}
			else if (w1 < 0x800)
			{
				needed += 2;
			}
			else
			{
				needed += 3;
			}
		}

		CHAR8* result = new CHAR8[needed + 1];
		UINT64 out = 0;

		for (UINT64 i = 0; i < srcLen; ++i)
		{
			UINT32 codepoint;
			UINT16 w1 = (UINT16)str[i];
			if (w1 >= 0xD800 && w1 <= 0xDBFF)
			{
				// potential surrogate pair
				if (i + 1 < srcLen)
				{
					UINT16 w2 = (UINT16)str[i + 1];
					if (w2 >= 0xDC00 && w2 <= 0xDFFF)
					{
						codepoint = 0x10000 + (((UINT32)w1 - 0xD800) << 10) + ((UINT32)w2 - 0xDC00);
						i++; // consume low surrogate
					}
					else
					{
						codepoint = 0xFFFD;
					}
				}
				else
				{
					codepoint = 0xFFFD;
				}
			}
			else if (w1 >= 0xDC00 && w1 <= 0xDFFF)
			{
				codepoint = 0xFFFD;
			}
			else
			{
				codepoint = w1;
			}

			// encode codepoint to UTF-8
			if (codepoint <= 0x7F)
			{
				result[out++] = (CHAR8)(unsigned char)codepoint;
			}
			else if (codepoint <= 0x7FF)
			{
				result[out++] = (CHAR8)(unsigned char)(0xC0 | ((codepoint >> 6) & 0x1F));
				result[out++] = (CHAR8)(unsigned char)(0x80 | (codepoint & 0x3F));
			}
			else if (codepoint <= 0xFFFF)
			{
				result[out++] = (CHAR8)(unsigned char)(0xE0 | ((codepoint >> 12) & 0x0F));
				result[out++] = (CHAR8)(unsigned char)(0x80 | ((codepoint >> 6) & 0x3F));
				result[out++] = (CHAR8)(unsigned char)(0x80 | (codepoint & 0x3F));
			}
			else
			{
				result[out++] = (CHAR8)(unsigned char)(0xF0 | ((codepoint >> 18) & 0x07));
				result[out++] = (CHAR8)(unsigned char)(0x80 | ((codepoint >> 12) & 0x3F));
				result[out++] = (CHAR8)(unsigned char)(0x80 | ((codepoint >> 6) & 0x3F));
				result[out++] = (CHAR8)(unsigned char)(0x80 | (codepoint & 0x3F));
			}
		}

		result[out] = (CHAR8)'\0';
		return result;
	}
	CHAR8* UTF<CHAR8>::FromCString(const CHAR* str)
	{
		/*Convert from Ascii UTF<CHAR> to UTF<CHAR8>*/

		if (str == nullptr)
		{
			return nullptr;
		}
        Common::System::Optional<UINT64> lenOpt = UTF<CHAR>::Length(str);
        if (!lenOpt.HasValue())
        {
            return nullptr;
        }
        UINT64 len = lenOpt.GetValue();

        CHAR8* result = new CHAR8[len + 1];

        for (UINT64 i = 0; i < len; i++)
        {
            result[i] = (CHAR8)str[i];
        }
        result[len] = '\0';

        return result;
	}
}