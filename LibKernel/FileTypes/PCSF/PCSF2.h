#pragma once
#include <Typedefs.h>
#include <FileSystem/FileHandle.h>

namespace Kernel::Graphics::Font::PCSF
{
    const UINT8 PCSF2_MAGIC[4] = { (UINT8)0x72, (UINT8)0xb5, (UINT8)0x4a, (UINT8)0x86 };

	enum class PCSF2Flags : UINT32
	{
		None = 0x00000000,
		HasUnicodeTable = 0x00000001,
	};

	const UINT8 PSF2_SEPARATOR = 0xFF;
	const UINT8 PSF2_STARTSEQ = 0xFE;

#pragma pack(push, 1)
	struct PCSF2Hdr
	{
	public:
		PCSF2Hdr();
		PCSF2Hdr(Kernel::FileSystem::FileHandle* handle);

		UINT8 Magic[4];
		UINT32 Version;
		UINT32 HeaderSize;
		PCSF2Flags Flags;
		UINT32 Length;
		UINT32 GlyphSize;
		UINT32 Height;
		UINT32 Width;
	};
#pragma pack(pop)

	static_assert(sizeof(PCSF2Hdr) == 32, "PCSF2 header must be exactly 32 bytes");

	struct PCSF2
	{
	public:
		PCSF2();
		PCSF2(Kernel::FileSystem::FileHandle* handle);
		~PCSF2();
		PCSF2(const PCSF2&) = delete;
		PCSF2& operator=(const PCSF2&) = delete;

		PCSF2Hdr Header;
		BOOLEAN IsValid();
		UINT8* GetGlyphData(UINT32 index);

		UINT8* GetGlyph8(UINT32 index);
		UINT16* GetGlyph16(UINT32 index);
		UINT32* GetGlyph32(UINT32 index);
		UINT64* GetGlyph64(UINT32 index);
	private:

		union
		{
			UINT8* _8;
			UINT16* _16;
			UINT32* _32;
			UINT64* _64;
		}Glyphs;
		UINT8* _glyphData;
		UINTN _glyphDataSize;
		BOOLEAN _isValid;
		void Release();
	};

	const static PCSF2 Empty_PCSF2 = PCSF2();
}

