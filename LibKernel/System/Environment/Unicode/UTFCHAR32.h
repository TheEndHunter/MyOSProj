#pragma once
#include <TypeDefs.h>
#include <System/Environment/Unicode/UTFTemplate.h>

namespace Common::System::Environment
{
    template<>
    class UTF<CHAR32>
    {
    public:
        const static CHAR32  NULL;
        const static CHAR32 NewLine[3];
        const static CHAR32 NewLineChar[2];
        const static CHAR32  Space;
        const static CHAR32  Tab;
        const static CHAR32  Backspace;
        const static CHAR32  Escape;
        const static CHAR32 F1[4];
        const static CHAR32 F2[4];
        const static CHAR32 F3[4];
        const static CHAR32 F4[4];
        const static CHAR32 F5[6];
        const static CHAR32 F6[6];
        const static CHAR32 F7[6];
        const static CHAR32 F8[6];
        const static CHAR32 F9[6];
        const static CHAR32 F10[6];
        const static CHAR32 F11[6];
        const static CHAR32 F12[6];
        const static CHAR32 F13[5];
        const static CHAR32 F14[5];
        const static CHAR32 F15[5];
        const static CHAR32 F16[5];
        const static CHAR32 F17[8];
        const static CHAR32 F18[8];
        const static CHAR32 F19[8];
        const static CHAR32 F20[8];
        const static CHAR32 F21[8];
        const static CHAR32 F22[8];
        const static CHAR32 F23[8];
        const static CHAR32 F24[8];

        static CHAR32* FromCharArray(CHAR32 arr[], UINT64 Length);
        static CHAR32* FromUTF8String(const CHAR8* str);
        static CHAR32* FromUTF16String(const CHAR16* str);
        static CHAR32* FromCString(const CHAR* str);

        static Common::System::Optional<UINT64> FromUTF8String(const CHAR8* src, CHAR32* outBuffer, UINT64 outBufferSize);
        static Common::System::Optional<UINT64> FromUTF16String(const CHAR16* src, CHAR32* outBuffer, UINT64 outBufferSize);
        static Common::System::Optional<UINT64> FromCString(const CHAR* src, CHAR32* outBuffer, UINT64 outBufferSize);

        static UINT64 Length(const CHAR32* str);
        static BOOLEAN Compare(const CHAR32* l, const CHAR32* r, StringCulture culture);
        static BOOLEAN StartsWith(const CHAR32* str, const CHAR32* value, StringCulture culture);
        static BOOLEAN EndsWith(const CHAR32* str, const CHAR32* value, StringCulture culture);
        static BOOLEAN Contains(const CHAR32* str, const CHAR32* value, StringCulture culture);
        static BOOLEAN IsNullOrEmpty(const CHAR32* str);
        static BOOLEAN IsNullOrWhiteSpace(const CHAR32* str);
        static BOOLEAN IsNullEmptyOrWhiteSpace(const CHAR32* str);

        static Common::System::Optional<UINT64> IndexOf(const CHAR32* str, const CHAR32* value, UINT64 startIndex, StringCulture culture);
        static Common::System::Optional<UINT64> IndexOf(const CHAR32* str, const CHAR32 value, UINT64 startIndex, StringCulture culture);
        static Common::System::Optional<UINT64> LastIndexOf(const CHAR32* str, const CHAR32* value, UINT64 startIndex, StringCulture culture);
        static Common::System::Optional<UINT64> LastIndexOf(const CHAR32* str, const CHAR32 value, UINT64 startIndex, StringCulture culture);

        static CHAR32** Split(const CHAR32* str, const CHAR32* separator, OUT UINT64* count);
        static CHAR32** Split(const CHAR32* str, const CHAR32 separator, OUT UINT64* count);
        static CHAR32* Join(const CHAR32** str, const CHAR32* separator, UINT64 count);
        static CHAR32* Join(const CHAR32** str, const CHAR32 separator, UINT64 count);

	static void FreeSplit(CHAR32** arr, UINT64 count);
	static void Free(CHAR32* str);
    };
}
