#pragma once
#include <TypeDefs.h>
#include <System/Environment/Unicode/UTFTemplate.h>

namespace Common::System::Environment
{
	template<>
	class UTF<CHAR8>
	{
	public:
		const static CHAR8  NULL = u8'\0';
		const static CHAR8 NewLine[3];
		const static CHAR8 NewLineChar[2];
		const static CHAR8  Space = u8' ';
		const static CHAR8  Tab = u8'\t';
		const static CHAR8  Backspace = u8'\b';
		const static CHAR8  Escape = u8'\x1B';
		const static CHAR8 F1[4];
		const static CHAR8 F2[4];
		const static CHAR8 F3[4];
		const static CHAR8 F4[4];
		const static CHAR8 F5[6];
		const static CHAR8 F6[6];
		const static CHAR8 F7[6];
		const static CHAR8 F8[6];
		const static CHAR8 F9[6];
		const static CHAR8 F10[6];
		const static CHAR8 F11[6];
		const static CHAR8 F12[6];
		const static CHAR8 F13[5];
		const static CHAR8 F14[5];
		const static CHAR8 F15[5];
		const static CHAR8 F16[5];
		const static CHAR8 F17[8];
		const static CHAR8 F18[8];
		const static CHAR8 F19[8];
		const static CHAR8 F20[8];
		const static CHAR8 F21[8];
		const static CHAR8 F22[8];
		const static CHAR8 F23[8];
		const static CHAR8 F24[8];

		static CHAR8* ToHex(const INT16 value);
		static CHAR8* ToHex(const INT32 value);
		static CHAR8* ToHex(const INT64 value);
		static CHAR8* ToHex(const INT8 value);
		static CHAR8* ToHex(const UINT16 value);
		static CHAR8* ToHex(const UINT32 value);
		static CHAR8* ToHex(const UINT64 value);
		static CHAR8* ToHex(const UINT8 value);
		static CHAR8* ToHex(const VOID_PTR ptr);

		static CHAR8* ToString(const Efi::Guid guid);
		static const CHAR8* ToString(const Efi::Status status);
		static const CHAR8* ToString(const Common::System::MemoryManagement::AllocatorStatus status);
		static CHAR8* ToString(const INT16 value);
		static CHAR8* ToString(const INT32 value);
		static CHAR8* ToString(const INT64 value);
		static CHAR8* ToString(const INT8 value);
		static CHAR8* ToString(const UINT16 value);
		static CHAR8* ToString(const UINT32 value);
		static CHAR8* ToString(const UINT64 value);
		static CHAR8* ToString(const UINT8 value);
		static CHAR8* ToString(const VOID_PTR ptr);
		static const CHAR8* ToString(const BOOLEAN boolean);

		static UINT64 Length(const CHAR8* str);
		static BOOLEAN Compare(const CHAR8* l, const CHAR8* r, StringCulture culture = InvariantCulture);
		static BOOLEAN StartsWith(const CHAR8* str, const CHAR8* value, StringCulture culture = InvariantCulture);
		static BOOLEAN EndsWith(const CHAR8* str, const CHAR8* value, StringCulture culture = InvariantCulture);
		static BOOLEAN Contains(const CHAR8* str, const CHAR8* value, StringCulture culture = InvariantCulture);
		static BOOLEAN IsNullOrEmpty(const CHAR8* str);
		static BOOLEAN IsNullOrWhiteSpace(const CHAR8* str);
		static BOOLEAN IsNullEmptyOrWhiteSpace(const CHAR8* str);

		static CHAR8* FromCharArray(CHAR8 arr[], UINT64 Length);
		static CHAR8* FromUTF16String(const CHAR16* str);
		static CHAR8* FromCString(const CHAR* str);

		static Common::System::Optional<UINT64> FromUTF16String(const CHAR16* src, CHAR8* outBuffer, UINT64 outBufferSize);
		static Common::System::Optional<UINT64> FromCString(const CHAR* src, CHAR8* outBuffer, UINT64 outBufferSize);

		static void FreeSplit(CHAR8** arr, UINT64 count);
		static void Free(CHAR8* str);
	};
}


