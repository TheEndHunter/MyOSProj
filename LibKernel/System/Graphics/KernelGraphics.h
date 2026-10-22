#pragma once

#include <TypeDefs.h>

namespace Common::System::Boot
{
	struct BootInformation;
}

namespace Common::Graphics
{
	class RenderContext;
}

namespace Kernel::Graphics
{
	class Framebuffer
	{
	public:
		Framebuffer();
		BOOLEAN Initialize(const Common::System::Boot::BootInformation* bootInformation);
		UINTN GetWidth() const;
		UINTN GetHeight() const;

	private:
		friend class Common::Graphics::RenderContext;

		void Clear(UINT32 encodedColor);
		void FillRectangle(UINTN x, UINTN y, UINTN width, UINTN height, UINT32 encodedColor);
		UINT32 GetRedMask() const;
		UINT32 GetGreenMask() const;
		UINT32 GetBlueMask() const;
		void WritePixel(UINTN x, UINTN y, UINT32 color);

		volatile UINT32* _pixels;
		UINTN _size;
		UINTN _width;
		UINTN _height;
		UINTN _pixelsPerScanLine;
		UINT32 _redMask;
		UINT32 _greenMask;
		UINT32 _blueMask;
	};
}
