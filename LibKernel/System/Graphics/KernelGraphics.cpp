#include <System/Graphics/KernelGraphics.h>
#include <System/Boot/BootInformation.h>

namespace Kernel::Graphics
{
	Framebuffer::Framebuffer()
		: _pixels(nullptr), _size(0), _width(0), _height(0), _pixelsPerScanLine(0), _redMask(0), _greenMask(0), _blueMask(0)
	{
	}

	BOOLEAN Framebuffer::Initialize(const Common::System::Boot::BootInformation* bootInformation)
	{
		if (bootInformation == nullptr || bootInformation->Version != Common::System::Boot::BootInformationVersion ||
			bootInformation->Size < sizeof(Common::System::Boot::BootInformation))
			return FALSE;

		const auto& info = bootInformation->Framebuffer;
		const UINTN maximumAddress = static_cast<UINTN>(-1);
		if (info.BaseAddress == 0 || info.BaseAddress > maximumAddress || info.Size > maximumAddress - static_cast<UINTN>(info.BaseAddress) ||
			info.Width == 0 || info.Height == 0 ||
			info.PixelsPerScanLine < info.Width || info.PixelsPerScanLine > maximumAddress / info.Height ||
			static_cast<UINTN>(info.PixelsPerScanLine) * info.Height > info.Size / sizeof(UINT32))
			return FALSE;

		_pixels = reinterpret_cast<volatile UINT32*>(static_cast<UINTN>(info.BaseAddress));
		_size = info.Size;
		_width = info.Width;
		_height = info.Height;
		_pixelsPerScanLine = info.PixelsPerScanLine;
		_redMask = info.RedMask;
		_greenMask = info.GreenMask;
		_blueMask = info.BlueMask;
		if (_redMask == 0 && _greenMask == 0 && _blueMask == 0)
		{
			if (info.PixelFormat == 0)
			{
				_redMask = 0x000000FF;
				_greenMask = 0x0000FF00;
				_blueMask = 0x00FF0000;
			}
			else if (info.PixelFormat == 1)
			{
				_redMask = 0x00FF0000;
				_greenMask = 0x0000FF00;
				_blueMask = 0x000000FF;
			}
			else
			{
				return FALSE;
			}
		}
		return TRUE;
	}

	void Framebuffer::Clear(UINT32 color)
	{
		FillRectangle(0, 0, _width, _height, color);
	}

	void Framebuffer::FillRectangle(UINTN x, UINTN y, UINTN width, UINTN height, UINT32 color)
	{
		if (_pixels == nullptr || x >= _width || y >= _height)
			return;
		if (width > _width - x)
			width = _width - x;
		if (height > _height - y)
			height = _height - y;

		for (UINTN row = y; row < y + height; ++row)
		{
			for (UINTN column = x; column < x + width; ++column)
				WritePixel(column, row, color);
		}
	}

	UINTN Framebuffer::GetWidth() const { return _width; }
	UINTN Framebuffer::GetHeight() const { return _height; }
	UINT32 Framebuffer::GetRedMask() const { return _redMask; }
	UINT32 Framebuffer::GetGreenMask() const { return _greenMask; }
	UINT32 Framebuffer::GetBlueMask() const { return _blueMask; }

	void Framebuffer::WritePixel(UINTN x, UINTN y, UINT32 color)
	{
		if (_pixels == nullptr || x >= _width || y >= _height)
			return;
		const UINTN index = y * _pixelsPerScanLine + x;
		if (index < _size / sizeof(UINT32))
			_pixels[index] = color;
	}

}
