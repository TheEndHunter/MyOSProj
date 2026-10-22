#pragma once
#include <TypeDefs.h>
#include <Guid.h>
#include <Status.h>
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

		static StrType* ToString(const Efi::Guid guid);
		static const StrType* ToString(const Efi::Status status);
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

	// VT/xterm function-key sequences mapped from UEFI scan codes; nullptr means non-F-key.
	template<IsChar StrType>
	const StrType* GetFunctionKeySequenceFromUefiScanCode(UINT16 scanCode)
	{
		switch (scanCode)
		{
		case 0x3B: return UTF<StrType>::F1;
		case 0x3C: return UTF<StrType>::F2;
		case 0x3D: return UTF<StrType>::F3;
		case 0x3E: return UTF<StrType>::F4;
		case 0x3F: return UTF<StrType>::F5;
		case 0x40: return UTF<StrType>::F6;
		case 0x41: return UTF<StrType>::F7;
		case 0x42: return UTF<StrType>::F8;
		case 0x43: return UTF<StrType>::F9;
		case 0x44: return UTF<StrType>::F10;
		case 0x15: return UTF<StrType>::F11;
		case 0x16: return UTF<StrType>::F12;
		case 0x85: return UTF<StrType>::F11;
		case 0x86: return UTF<StrType>::F12;
		case 0x68: return UTF<StrType>::F13;
		case 0x69: return UTF<StrType>::F14;
		case 0x6A: return UTF<StrType>::F15;
		case 0x6B: return UTF<StrType>::F16;
		case 0x6C: return UTF<StrType>::F17;
		case 0x6D: return UTF<StrType>::F18;
		case 0x6E: return UTF<StrType>::F19;
		case 0x6F: return UTF<StrType>::F20;
		case 0x70: return UTF<StrType>::F21;
		case 0x71: return UTF<StrType>::F22;
		case 0x72: return UTF<StrType>::F23;
		case 0x73: return UTF<StrType>::F24;
		default: return nullptr;
		}
	}
}
