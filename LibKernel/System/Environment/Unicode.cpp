#include <System/Environment/Unicode.h>

namespace Kernel::System::Environment
{
	BOOLEAN Unicode::IsScalarValue(CHAR32 codePoint)
	{
		return codePoint <= 0x10FFFF && (codePoint < 0xD800 || codePoint > 0xDFFF);
	}

	UnicodeDecodeResult Unicode::DecodeUtf8(const CHAR8* text, UINTN length)
	{
		if (text == nullptr || length == 0)
			return { UnicodeReplacementCharacter, 0, FALSE };

		const UINT8 first = static_cast<UINT8>(text[0]);
		if (first <= 0x7F)
			return { first, 1, TRUE };

		UINTN sequenceLength = 0;
		UINT32 codePoint = 0;
		if (first >= 0xC2 && first <= 0xDF)
		{
			sequenceLength = 2;
			codePoint = first & 0x1F;
		}
		else if (first >= 0xE0 && first <= 0xEF)
		{
			sequenceLength = 3;
			codePoint = first & 0x0F;
		}
		else if (first >= 0xF0 && first <= 0xF4)
		{
			sequenceLength = 4;
			codePoint = first & 0x07;
		}
		else
		{
			return { UnicodeReplacementCharacter, 1, FALSE };
		}

		if (length < sequenceLength)
			return { UnicodeReplacementCharacter, 1, FALSE };

		for (UINTN index = 1; index < sequenceLength; ++index)
		{
			const UINT8 continuation = static_cast<UINT8>(text[index]);
			if ((continuation & 0xC0) != 0x80)
				return { UnicodeReplacementCharacter, 1, FALSE };
			codePoint = (codePoint << 6) | (continuation & 0x3F);
		}

		if ((sequenceLength == 3 && ((first == 0xE0 && static_cast<UINT8>(text[1]) < 0xA0) ||
			(first == 0xED && static_cast<UINT8>(text[1]) >= 0xA0))) ||
			(sequenceLength == 4 && ((first == 0xF0 && static_cast<UINT8>(text[1]) < 0x90) ||
			(first == 0xF4 && static_cast<UINT8>(text[1]) >= 0x90))) ||
			!IsScalarValue(codePoint))
			return { UnicodeReplacementCharacter, 1, FALSE };

		return { codePoint, sequenceLength, TRUE };
	}

	UnicodeDecodeResult Unicode::DecodeUtf16(const CHAR16* text, UINTN length)
	{
		if (text == nullptr || length == 0)
			return { UnicodeReplacementCharacter, 0, FALSE };

		const UINT32 first = static_cast<UINT16>(text[0]);
		if (first >= 0xD800 && first <= 0xDBFF)
		{
			if (length < 2)
				return { UnicodeReplacementCharacter, 1, FALSE };

			const UINT32 second = static_cast<UINT16>(text[1]);
			if (second < 0xDC00 || second > 0xDFFF)
				return { UnicodeReplacementCharacter, 1, FALSE };

			const UINT32 codePoint = 0x10000 + ((first - 0xD800) << 10) + (second - 0xDC00);
			return { codePoint, 2, TRUE };
		}

		if (first >= 0xDC00 && first <= 0xDFFF)
			return { UnicodeReplacementCharacter, 1, FALSE };
		return { first, 1, TRUE };
	}

	UnicodeDecodeResult Unicode::DecodeUtf32(const CHAR32* text, UINTN length)
	{
		if (text == nullptr || length == 0)
			return { UnicodeReplacementCharacter, 0, FALSE };

		const UINT32 codePoint = text[0];
		if (!IsScalarValue(codePoint))
			return { UnicodeReplacementCharacter, 1, FALSE };
		return { codePoint, 1, TRUE };
	}
}
