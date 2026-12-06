#include <FileTypes/PCSF/PCSF1.h>
#include <System/Environment/Unicode.h>
#include<System/MemoryManagement/Allocator.h>

namespace Boot::Graphics::Font::PCSF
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

	PCSF1::PCSF1(Boot::FileSystem::FileHandle* handle)
	{
		_isValid = FALSE;
		CharCount = 0;
		Glyphs = nullptr;
		GlyphData = nullptr;
		UnicodeTable = nullptr;
		UnicodeData = nullptr;

		if (handle == nullptr || !handle->IsValid() || handle->Size < sizeof(PCSF1Hdr))
		{
			return;
		}

		Header = PCSF1Hdr(handle);

		if (Header.Magic[0] != PSF1_MAGIC[0] || Header.Magic[1] != PSF1_MAGIC[1])
		{
			if (_pcsf1Debugger != nullptr)
			{
				_pcsf1Debugger->PrintErrorLine(u"Invalid PCSF1 magic");
			}
			return;
		}

		if (Header.CharSize == 0)
		{
			return;
		}

		if (_pcsf1Debugger != nullptr)
		{
			_pcsf1Debugger->PrintInfoLine(u"PCSF1 Magic is valid");
		}

		UINT32 charSize = Header.CharSize;

		if((UINT8)Header.Mode & (UINT8)PCSF1Mode::MODE512)
		{
			if (_pcsf1Debugger != nullptr) _pcsf1Debugger->PrintInfoLine(u"PCSF1 Header Mode 512");
			CharCount = 512;
		}
		else
		{
			if (_pcsf1Debugger != nullptr) _pcsf1Debugger->PrintInfoLine(u"PCSF1 Header Mode 256");
			CharCount = 256;
		}

		const UINTN glyphBytes = (UINTN)CharCount * charSize;
		if (glyphBytes > handle->Size - sizeof(PCSF1Hdr))
		{
			return;
		}

		Glyphs = new UINT8*[CharCount]();
		GlyphData = new UINT8[glyphBytes]();
		if (Glyphs == nullptr || GlyphData == nullptr)
        {
			ReleaseResources();
			return;
        }

		for (UINT32 gi = 0; gi < CharCount; gi++)
		{
			Glyphs[gi] = &GlyphData[gi * charSize];
		}

		UINTN bytesRead = glyphBytes;
		if (handle->Read(&bytesRead, GlyphData) != Efi::Status::Success || bytesRead != glyphBytes)
		{
			ReleaseResources();
			return;
		}

		if (_pcsf1Debugger != nullptr)
		{
			_pcsf1Debugger->PrintInfoLine(u"Allocated Glyphs Pointer");
		}

		if ((UINT8)Header.Mode & (UINT8)PCSF1Mode::MODEHASTAB)
		{
			if (_pcsf1Debugger != nullptr)
			{
				_pcsf1Debugger->PrintInfoLine(u"PCSF1 Has Unicode Table");
			}

			UINT64 filePosition = 0;
			if (handle->GetPosition(&filePosition) != Efi::Status::Success || filePosition > handle->Size)
			{
				ReleaseResources();
				return;
			}

			const UINT64 remainingBytes = handle->Size - filePosition;
			if ((remainingBytes % sizeof(UINT16)) != 0 || remainingBytes / sizeof(UINT16) < CharCount)
			{
				ReleaseResources();
				return;
			}

			const UINTN unicodeWordCount = (UINTN)(remainingBytes / sizeof(UINT16));
			UnicodeData = new UINT16[unicodeWordCount]();
			UnicodeTable = new UnicodeSequence[CharCount]();
			if (UnicodeData == nullptr || UnicodeTable == nullptr)
			{
				ReleaseResources();
				return;
			}

			bytesRead = (UINTN)remainingBytes;
			if (handle->Read(&bytesRead, UnicodeData) != Efi::Status::Success || bytesRead != remainingBytes)
			{
				ReleaseResources();
				return;
			}

			UINTN wordIndex = 0;
			for (UINT16 glyphIndex = 0; glyphIndex < CharCount; ++glyphIndex)
			{
				const UINTN sequenceStart = wordIndex;
				while (wordIndex < unicodeWordCount && UnicodeData[wordIndex] != PSF1_SEPARATOR)
				{
					++wordIndex;
				}

				if (wordIndex == unicodeWordCount || wordIndex - sequenceStart > 0xFFFF)
				{
					ReleaseResources();
					return;
				}

				UnicodeTable[glyphIndex].length = (UINT16)(wordIndex - sequenceStart);
				UnicodeTable[glyphIndex].sequence = wordIndex == sequenceStart ? nullptr : &UnicodeData[sequenceStart];
				++wordIndex;
			}

			if (_pcsf1Debugger != nullptr)
			{
				_pcsf1Debugger->PrintInfoLine(u"PCSF1 Unicode Table parsed");
			}
		}

		_isValid = TRUE;
	}

	void PCSF1::ReleaseResources()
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
	}

	PCSF1Hdr::PCSF1Hdr()
	{
		Magic[0] = 0;
		Magic[1] = 0;
		Mode = PCSF1Mode::None;
		CharSize = 0;
	}

	PCSF1Hdr::PCSF1Hdr(Boot::FileSystem::FileHandle* handle) : PCSF1Hdr()
	{
		if (handle == nullptr || handle->SetPosition(0UL) != Efi::Status::Success)
		{
			return;
		}

		UINTN bytesRead = sizeof(Magic);
		if (handle->Read(&bytesRead, Magic) != Efi::Status::Success || bytesRead != sizeof(Magic))
		{
			return;
		}

		bytesRead = sizeof(Mode);
		if (handle->Read(&bytesRead, &Mode) != Efi::Status::Success || bytesRead != sizeof(Mode))
		{
			return;
		}

		bytesRead = sizeof(CharSize);
		if (handle->Read(&bytesRead, &CharSize) != Efi::Status::Success || bytesRead != sizeof(CharSize))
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

	UINT8* PCSF1::GetGlyph(UINT32 index)
	{
		if (Glyphs != nullptr && index < CharCount)
		{
			return Glyphs[index];
		}
		return nullptr;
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