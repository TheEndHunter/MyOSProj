#pragma once

#include <TypeDefs.h>
#include <Graphics/Colour.h>
#include <Graphics/Pixel.h>
#include <Graphics/PixelBitMask.h>
#include <Graphics/PixelFormat.h>
#include <Protocols/Graphics/GraphicsOutputProtocol.h>

namespace Boot::Graphics
{
	struct MonitorMode
	{
		friend struct MonitorContext;
	private:
		MonitorMode();
		MonitorMode(Efi::GraphicsOutputProtocolMode* mode);
		MonitorMode(Efi::GraphicsOutputModeInformation* info, VOID_PTR fbBase); // <-- Add this
		MonitorMode(UINT32 version, UINT32 horizonalRes, UINT32 verticalRes, PixelFormat format, PixelBitMask bitMask, UINT32 pixelsPerScanLine, UINTN fbSize, VOID_PTR* fbPtr);

	public:
		UINT32 Version;
		UINT32 HorizontalResolution;
		UINT32 VerticalResolution;
		PixelFormat Format;
		PixelBitMask BitMask;
		UINT32 PixelsPerScanLine;
		UINTN FrameBufferSize;
		VOID_PTR FrameBufferBase;
	};
}