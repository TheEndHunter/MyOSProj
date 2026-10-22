#pragma once
#include <TypeDefs.h>
#include <System/Environment/IsChar.h>
#include <System/Environment/StringCulture.h>
#include <System/Optional.h>
#include <System/MemoryManagement/AllocatorStatus.h>

namespace Common::System::Environment
{
	template<IsChar StrType>
	class UTF
	{
	public:
		const static StrType  NULL;
		const static StrType NewLine[3];
		const static StrType NewLineChar[2];
		const static StrType  Space;
		const static StrType  Tab;
		const static StrType  Backspace;
		const static StrType  Escape;
		const static StrType F1[4];
		const static StrType F2[4];
		const static StrType F3[4];
		const static StrType F4[4];
		const static StrType F5[6];
		const static StrType F6[6];
		const static StrType F7[6];
		const static StrType F8[6];
		const static StrType F9[6];
		const static StrType F10[6];
		const static StrType F11[6];
		const static StrType F12[6];
		const static StrType F13[5];
		const static StrType F14[5];
		const static StrType F15[5];
		const static StrType F16[5];
		const static StrType F17[8];
		const static StrType F18[8];
		const static StrType F19[8];
		const static StrType F20[8];
		const static StrType F21[8];
		const static StrType F22[8];
		const static StrType F23[8];
		const static StrType F24[8];

		static StrType* ToHex(const INT16 value);
		static StrType* ToHex(const INT32 value);
		static StrType* ToHex(const INT64 value);
		static StrType* ToHex(const INT8 value);

		static StrType* ToHex(const UINT16 value);
		static StrType* ToHex(const UINT32 value);
		static StrType* ToHex(const UINT64 value);
		static StrType* ToHex(const UINT8 value);
		static StrType* ToHex(const VOID_PTR ptr);

		static const StrType* ToString(const Common::System::MemoryManagement::AllocatorStatus status);
		static StrType* ToString(const INT16 value);
		static StrType* ToString(const INT32 value);
		static StrType* ToString(const INT64 value);
		static StrType* ToString(const INT8 value);

		static StrType* ToString(const UINT16 value);
		static StrType* ToString(const UINT32 value);
		static StrType* ToString(const UINT64 value);
		static StrType* ToString(const UINT8 value);
		static StrType* ToString(const VOID_PTR ptr);
		static const StrType* ToString(const BOOLEAN boolean);
        static UINT64 Length(const StrType* str);
        static BOOLEAN Compare(const StrType* l, const StrType* r, StringCulture culture = InvariantCulture);
		static BOOLEAN StartsWith(const StrType* str, const StrType* value, StringCulture culture = InvariantCulture);
		static BOOLEAN EndsWith(const StrType* str, const StrType* value, StringCulture culture = InvariantCulture);
		static BOOLEAN Contains(const StrType* str, const StrType* value, StringCulture culture = InvariantCulture);
		static BOOLEAN IsNullOrEmpty(const StrType* str);
		static BOOLEAN IsNullOrWhiteSpace(const StrType* str);
		static BOOLEAN IsNullEmptyOrWhiteSpace(const StrType* str);

		static StrType* FromCharArray(StrType arr[], UINT64 Length);
        static Common::System::Optional<UINT64> FromUTF8String(const CHAR8* src, StrType* outBuffer, UINT64 outBufferSize);
        static Common::System::Optional<UINT64> FromUTF16String(const CHAR16* src, StrType* outBuffer, UINT64 outBufferSize);
        static Common::System::Optional<UINT64> FromCString(const CHAR* src, StrType* outBuffer, UINT64 outBufferSize);

        static Common::System::Optional<UINT64> IndexOf(const StrType* str, const StrType* value, UINT64 startIndex = 0, StringCulture culture = InvariantCulture);
        static Common::System::Optional<UINT64> IndexOf(const StrType* str, const StrType value, UINT64 startIndex = 0, StringCulture culture = InvariantCulture);
        static Common::System::Optional<UINT64> LastIndexOf(const StrType* str, const StrType* value, UINT64 startIndex = 0, StringCulture culture = InvariantCulture);
        static Common::System::Optional<UINT64> LastIndexOf(const StrType* str, const StrType value, UINT64 startIndex = 0, StringCulture culture = InvariantCulture);

		static StrType** Split(const StrType* str, const StrType* separator, OUT UINT64* count);
		static StrType** Split(const StrType* str, const StrType separator, OUT UINT64* count);
		static StrType* Join(const StrType** str, const StrType* separator, UINT64 count);
		static StrType* Join(const StrType** str, const StrType separator, UINT64 count);

		// Helpers to free memory returned by Split and other heap-allocating APIs.
		static void FreeSplit(StrType** arr, UINT64 count);
		static void Free(StrType* str);
	};
}
