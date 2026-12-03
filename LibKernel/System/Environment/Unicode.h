#pragma once

#include <TypeDefs.h>

namespace Kernel::System::Environment
{
	inline constexpr CHAR32 UnicodeReplacementCharacter = 0xFFFD;

	struct UnicodeDecodeResult
	{
		CHAR32 CodePoint;
		UINTN UnitsConsumed;
		BOOLEAN IsValid;
	};

	class Unicode
	{
	public:
		static BOOLEAN IsScalarValue(CHAR32 codePoint);
		static UnicodeDecodeResult DecodeUtf8(const CHAR8* text, UINTN length);
		static UnicodeDecodeResult DecodeUtf16(const CHAR16* text, UINTN length);
		static UnicodeDecodeResult DecodeUtf32(const CHAR32* text, UINTN length);
	};
}
