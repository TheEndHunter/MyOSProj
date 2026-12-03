#include <FileTypes/PCSF/PCSF1.h>
#include <System/Environment/Unicode.h>
#include<System/MemoryManagement/Allocator.h>

namespace Kernel::Graphics::Font::PCSF
{
	const Debugging::Debugger* _pcsf1Debugger;
	void PCSF1::LoadDebugger(Debugging::Debugger* debugger)
	{
		_pcsf1Debugger = debugger;
	}
	PCSF1::PCSF1()
	{
		_isValid = FALSE;
		Header = PCSF1Hdr();
		CharCount = 0;
		Glyphs = nullptr;
		GlyphData = nullptr;
		UnicodeTable = nullptr;
		UnicodeData = nullptr;
	}

	PCSF1::PCSF1(Kernel::FileSystem::FileHandle* handle) : PCSF1()
	{
		if (handle == nullptr || !handle->IsValid() || handle->Size < sizeof(PCSF1Hdr) || handle->Size > MAX_UINTN)
			return;

		const UINTN size = static_cast<UINTN>(handle->Size);
		UINT8* data = new UINT8[size];
		if (data == nullptr)
			return;

		if (handle->SetPosition(0) == Kernel::FileSystem::FileStatus::Success)
		{
			UINTN bytesRead = size;
			if (handle->Read(&bytesRead, data) == Kernel::FileSystem::FileStatus::Success && bytesRead == size)
				Load(data, size);
		}
		delete[] data;
	}

	PCSF1::PCSF1(const UINT8* data, UINTN size) : PCSF1()
	{
		Load(data, size);
	}

	PCSF1::~PCSF1()
	{
		Release();
	}

	BOOLEAN PCSF1::Load(const UINT8* data, UINTN size)
	{
		Release();
		Header = PCSF1Hdr();
		if (data == nullptr || size < sizeof(PCSF1Hdr) ||
			data[0] != PSF1_MAGIC[0] || data[1] != PSF1_MAGIC[1] || data[3] == 0)
			return FALSE;

		Header.Magic[0] = data[0];
		Header.Magic[1] = data[1];
		Header.Mode = static_cast<PCSF1Mode>(data[2]);
		Header.CharSize = data[3];
		CharCount = (static_cast<UINT8>(Header.Mode) & static_cast<UINT8>(PCSF1Mode::MODE512)) != 0 ? 512 : 256;

		const UINTN glyphBytes = static_cast<UINTN>(CharCount) * Header.CharSize;
		if (glyphBytes > size - sizeof(PCSF1Hdr))
			return FALSE;

		const BOOLEAN hasUnicodeTable = (static_cast<UINT8>(Header.Mode) & static_cast<UINT8>(PCSF1Mode::MODEHASTAB)) != 0;
		const UINTN unicodeOffset = sizeof(PCSF1Hdr) + glyphBytes;
		const UINTN unicodeBytes = size - unicodeOffset;
		if (hasUnicodeTable && ((unicodeBytes % sizeof(UINT16)) != 0 || unicodeBytes / sizeof(UINT16) < CharCount))
			return FALSE;

		Glyphs = new UINT8*[CharCount]();
		GlyphData = new UINT8[glyphBytes];
		if (Glyphs == nullptr || GlyphData == nullptr)
		{
			Release();
			return FALSE;
		}

		for (UINTN index = 0; index < glyphBytes; ++index)
			GlyphData[index] = data[sizeof(PCSF1Hdr) + index];
		for (UINT16 glyphIndex = 0; glyphIndex < CharCount; ++glyphIndex)
			Glyphs[glyphIndex] = GlyphData + static_cast<UINTN>(glyphIndex) * Header.CharSize;

		if (hasUnicodeTable)
		{
			const UINTN wordCount = unicodeBytes / sizeof(UINT16);
			UnicodeData = new UINT16[wordCount]();
			UnicodeTable = new UnicodeSequence[CharCount]();
			if (UnicodeData == nullptr || UnicodeTable == nullptr)
			{
				Release();
				return FALSE;
			}

			for (UINTN index = 0; index < wordCount; ++index)
				UnicodeData[index] = static_cast<UINT16>(data[unicodeOffset + index * 2]) |
					static_cast<UINT16>(static_cast<UINT16>(data[unicodeOffset + index * 2 + 1]) << 8);

			UINTN wordIndex = 0;
			for (UINT16 glyphIndex = 0; glyphIndex < CharCount; ++glyphIndex)
			{
				const UINTN sequenceStart = wordIndex;
				while (wordIndex < wordCount && UnicodeData[wordIndex] != PSF1_SEPARATOR)
					++wordIndex;
				if (wordIndex == wordCount || wordIndex - sequenceStart > MAX_UINT16)
				{
					Release();
					return FALSE;
				}

				UnicodeTable[glyphIndex].length = static_cast<UINT16>(wordIndex - sequenceStart);
				UnicodeTable[glyphIndex].sequence = wordIndex == sequenceStart ? nullptr : &UnicodeData[sequenceStart];
				++wordIndex;
			}
		}

		_isValid = TRUE;
		return TRUE;
	}

	void PCSF1::Release()
	{
		delete[] UnicodeTable;
		UnicodeTable = nullptr;
		delete[] UnicodeData;
		UnicodeData = nullptr;
		delete[] Glyphs;
		Glyphs = nullptr;
		delete[] GlyphData;
		GlyphData = nullptr;
		_isValid = FALSE;
		CharCount = 0;
	}

	PCSF1Hdr::PCSF1Hdr()
	{
		Magic[0] = 0;
		Magic[1] = 0;
		Mode = PCSF1Mode::None;
		CharSize = 0;
	}

	PCSF1Hdr::PCSF1Hdr(Kernel::FileSystem::FileHandle* handle) : PCSF1Hdr()
	{
		if (handle == nullptr || handle->SetPosition(0UL) != Kernel::FileSystem::FileStatus::Success)
		{
			return;
		}

		UINTN bytesRead = sizeof(Magic);
		if (handle->Read(&bytesRead, Magic) != Kernel::FileSystem::FileStatus::Success || bytesRead != sizeof(Magic))
		{
			return;
		}

		bytesRead = sizeof(Mode);
		if (handle->Read(&bytesRead, &Mode) != Kernel::FileSystem::FileStatus::Success || bytesRead != sizeof(Mode))
		{
			return;
		}

		bytesRead = sizeof(CharSize);
		if (handle->Read(&bytesRead, &CharSize) != Kernel::FileSystem::FileStatus::Success || bytesRead != sizeof(CharSize))
		{
			Mode = PCSF1Mode::None;
			CharSize = 0;
		}
	}

	BOOLEAN PCSF1Hdr::operator==(const PCSF1Hdr& other)
	{
		if (Magic[0] != other.Magic[0] || Magic[1] != other.Magic[1])
		{
			return FALSE;
		}

		if (Mode != other.Mode)
		{
			return FALSE;
		}

		if (CharSize != other.CharSize)
		{
			return FALSE;
		}

		return TRUE;
	}

	BOOLEAN PCSF1Hdr::operator!=(const PCSF1Hdr& other)
	{
		return !(this->operator==(other));
	}

	BOOLEAN PCSF1::IsValid()
	{
		return _isValid;
	}

	BOOLEAN PCSF1::IsValid() const
	{
		return _isValid;
	}

	UINT8* PCSF1::GetGlyph(UINT32 index)
	{
		if (Glyphs != nullptr && index < CharCount)
		{
			return Glyphs[index];
		}
		return nullptr;
	}

	UINT8* PCSF1::GetGlyphForCodePoint(UINT32 codePoint)
	{
		if (!_isValid)
			return nullptr;

		if (UnicodeTable != nullptr && codePoint <= MAX_UINT16)
		{
			for (UINT16 glyphIndex = 0; glyphIndex < CharCount; ++glyphIndex)
			{
				BOOLEAN inSequence = FALSE;
				for (UINT16 index = 0; index < UnicodeTable[glyphIndex].length; ++index)
				{
					const UINT16 value = UnicodeTable[glyphIndex].sequence[index];
					if (value == PSF1_STARTSEQ)
					{
						inSequence = TRUE;
						continue;
					}
					if (!inSequence && value == codePoint)
						return GetGlyph(glyphIndex);
				}
			}
		}

		if (codePoint < CharCount)
			return GetGlyph(codePoint);
		return GetGlyph(static_cast<UINT32>('?'));
	}
	BOOLEAN PCSF1::operator==(const PCSF1& other)
	{
		/*Check all Members of PCSF1*/

		if (Header != other.Header)
		{
			return FALSE;
		}

		if (CharCount != other.CharCount)
		{
			return FALSE;
		}

		if (UnicodeTable == nullptr && other.UnicodeTable != nullptr)
		{
			return FALSE;
		}

		if (UnicodeTable != nullptr && other.UnicodeTable == nullptr)
		{
			return FALSE;
		}

		if (UnicodeTable != nullptr && other.UnicodeTable != nullptr)
		{
			for (UINT16 i = 0; i < CharCount; i++)
			{
				if (UnicodeTable[i].length != other.UnicodeTable[i].length)
				{
					return FALSE;
				}

				for (UINT16 j = 0; j < UnicodeTable[i].length; j++)
				{
					if (UnicodeTable[i].sequence[j] != other.UnicodeTable[i].sequence[j])
					{
						return FALSE;
					}
				}
			}
		}

		/*Check Glphys to make sure they match*/

		for (UINT64 i = 0; i < CharCount; i++)
		{
			UINT8* glyph1 = Glyphs[i];
			UINT8* glyph2 = other.Glyphs[i];

			for (UINT16 j = 0; j < Header.CharSize; j++)
			{
				if (glyph1[j] != glyph2[j])
				{
					return FALSE;
				}
			}
		}
		return TRUE;
	}

	BOOLEAN PCSF1::operator!=(const PCSF1& other)
	{
		return !(this->operator==(other));
	}
}