#include <FileTypes/PCSF/PCSF2.h>

namespace Common::Graphics::Font::PCSF
{
	namespace
	{
		template<typename Type>
		BOOLEAN ReadExact(Common::FileSystem::FileHandle* handle, Type* value)
		{
			UINTN byteCount = sizeof(Type);
			return handle->Read(&byteCount, value) == Common::FileSystem::FileStatus::Success && byteCount == sizeof(Type);
		}
	}

	PCSF2::PCSF2()
		: Header(), Glyphs{ nullptr }, _glyphData(nullptr), _glyphDataSize(0), _isValid(FALSE)
	{
	}

	PCSF2::PCSF2(Common::FileSystem::FileHandle* handle) : PCSF2()
	{
		if (handle == nullptr || !handle->IsValid() || handle->Size < sizeof(PCSF2Hdr))
			return;

		Header = PCSF2Hdr(handle);
		if (Header.Magic[0] != PCSF2_MAGIC[0] || Header.Magic[1] != PCSF2_MAGIC[1] ||
			Header.Magic[2] != PCSF2_MAGIC[2] || Header.Magic[3] != PCSF2_MAGIC[3] ||
			Header.HeaderSize < sizeof(PCSF2Hdr) || Header.HeaderSize > handle->Size ||
			Header.Length == 0 || Header.GlyphSize == 0 || Header.Height == 0 || Header.Width == 0)
			return;

		const UINT64 rowBytes = (static_cast<UINT64>(Header.Width) + 7) / 8;
		if (rowBytes > MAX_UINT64 / Header.Height || rowBytes * Header.Height > Header.GlyphSize)
			return;

		const UINT64 glyphDataSize = static_cast<UINT64>(Header.Length) * Header.GlyphSize;
		if (glyphDataSize > MAX_UINTN || glyphDataSize > handle->Size - Header.HeaderSize)
			return;

		_glyphDataSize = static_cast<UINTN>(glyphDataSize);
		_glyphData = new UINT8[_glyphDataSize];
		if (_glyphData == nullptr)
		{
			_glyphDataSize = 0;
			return;
		}

		if (handle->SetPosition(Header.HeaderSize) != Common::FileSystem::FileStatus::Success)
		{
			Release();
			return;
		}
		UINTN bytesRead = _glyphDataSize;
		if (handle->Read(&bytesRead, _glyphData) != Common::FileSystem::FileStatus::Success || bytesRead != _glyphDataSize)
		{
			Release();
			return;
		}

		Glyphs._8 = _glyphData;
		_isValid = TRUE;
	}

	PCSF2::~PCSF2()
	{
		Release();
	}

	PCSF2Hdr::PCSF2Hdr() : PCSF2Hdr(nullptr)
	{
	}

	PCSF2Hdr::PCSF2Hdr(Common::FileSystem::FileHandle* handle)
		: Magic{}, Version(0), HeaderSize(0), Flags(PCSF2Flags::None), Length(0), GlyphSize(0), Height(0), Width(0)
	{
		if (handle == nullptr || !handle->IsValid() || handle->Size < sizeof(PCSF2Hdr) ||
			handle->SetPosition(0) != Common::FileSystem::FileStatus::Success)
			return;

		if (!ReadExact(handle, Magic) || !ReadExact(handle, &Version) || !ReadExact(handle, &HeaderSize) ||
			!ReadExact(handle, &Flags) || !ReadExact(handle, &Length) || !ReadExact(handle, &GlyphSize) ||
			!ReadExact(handle, &Height) || !ReadExact(handle, &Width))
			*this = PCSF2Hdr();
	}

	BOOLEAN PCSF2::IsValid()
	{
		return _isValid;
	}

	UINT8* PCSF2::GetGlyphData(UINT32 index)
	{
		if (!_isValid || index >= Header.Length)
			return nullptr;
		return _glyphData + static_cast<UINTN>(index) * Header.GlyphSize;
	}

	UINT8* PCSF2::GetGlyph8(UINT32 index)
	{
		return GetGlyphData(index);
	}

	UINT16* PCSF2::GetGlyph16(UINT32 index)
	{
		return reinterpret_cast<UINT16*>(GetGlyphData(index));
	}

	UINT32* PCSF2::GetGlyph32(UINT32 index)
	{
		return reinterpret_cast<UINT32*>(GetGlyphData(index));
	}

	UINT64* PCSF2::GetGlyph64(UINT32 index)
	{
		return reinterpret_cast<UINT64*>(GetGlyphData(index));
	}

	void PCSF2::Release()
	{
		delete[] _glyphData;
		_glyphData = nullptr;
		_glyphDataSize = 0;
		Glyphs._8 = nullptr;
		_isValid = FALSE;
	}
}
