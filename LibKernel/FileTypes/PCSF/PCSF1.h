#pragma once
#include <Typedefs.h>
#include <FileSystem/FileHandle.h>
#include <Debugging/Debugger.h>


namespace Common::Graphics::Font::PCSF
{
    const UINT8 PSF1_MAGIC[2] = { (UINT8)0x36, (UINT8)0x04 };

	

	struct UnicodeSequence
	{
		UINT16 length;
		UINT16* sequence;
	};

	enum class PCSF1Mode : UINT8
	{
		None = 0,
		// If this bit is set, the font face will have 512 glyphs.If it is unset, then the font face will have just 256 glyphs.
		MODE512 = 1,
		// If this bit is set, the font face will have a Unicode table.
		MODEHASTAB = 2,
		MODE512_UNICODE = 3,
		// Indicates that the Unicode table contains sequence mappings.
		MODESEQ = 4,
		MODE512_SEQ = 5

	};	

	const UINT16 PSF1_SEPARATOR  = 0xFFFF;
	const UINT16 PSF1_STARTSEQ = 0xFFFE;

#pragma pack(push, 1)
	struct PCSF1Hdr
	{
	public:
		PCSF1Hdr();
		PCSF1Hdr(Common::FileSystem::FileHandle* handle);

		UINT8 Magic[2];

		PCSF1Mode Mode;
		UINT8 CharSize;

		BOOLEAN operator==(const PCSF1Hdr& other);

		BOOLEAN operator!=(const PCSF1Hdr& other);
	};
#pragma pack(pop)

	static_assert(sizeof(PCSF1Hdr) == 4, "PCSF1 header must be exactly 4 bytes");

	struct PCSF1
	{
		static void LoadDebugger(Debugging::Debugger* debugger);
	public:
		PCSF1();
		PCSF1(Common::FileSystem::FileHandle* handle);
		PCSF1(const UINT8* data, UINTN size);
		~PCSF1();
		PCSF1(const PCSF1&) = delete;
		PCSF1& operator=(const PCSF1&) = delete;

		PCSF1Hdr Header;
		UINT16 CharCount;
		BOOLEAN IsValid();
		BOOLEAN IsValid() const;
		UINT8* GetGlyph(UINT32 index);
		UINT8* GetGlyphForCodePoint(UINT32 codePoint);
		BOOLEAN Load(const UINT8* data, UINTN size);
		void Release();

		BOOLEAN operator==(const PCSF1& other);

		BOOLEAN operator!=(const PCSF1& other);

	private:
		UINT8** Glyphs;
		UINT8* GlyphData;
		UnicodeSequence* UnicodeTable;
		UINT16* UnicodeData;
		BOOLEAN _isValid;
	};

	const static PCSF1 Empty_PCSF1 = PCSF1();
}

