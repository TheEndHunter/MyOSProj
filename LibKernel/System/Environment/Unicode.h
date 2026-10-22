#pragma once

#include <TypeDefs.h>

namespace Kernel::System::Environment
{
	inline constexpr UINT32 UnicodeReplacementCharacter = 0xFFFD;

	struct UnicodeDecodeResult
	{
		UINT32 CodePoint;
		UINTN UnitsConsumed;
		BOOLEAN IsValid;
	};

	class Unicode
	{
	public:
		static BOOLEAN IsScalarValue(UINT32 codePoint);
		static UnicodeDecodeResult DecodeUtf8(const CHAR8* text, UINTN length);
		static UnicodeDecodeResult DecodeUtf16(const CHAR16* text, UINTN length);
		static UnicodeDecodeResult DecodeUtf32(const UINT32* text, UINTN length);
	};
}
