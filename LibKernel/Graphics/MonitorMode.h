#pragma once

#include <TypeDefs.h>
#include <Graphics/PixelBitMask.h>
#include <Graphics/PixelFormat.h>

namespace Common::Graphics
{
	struct MonitorMode
	{
		UINT32 Version;
		UINT32 HorizontalResolution;
		UINT32 VerticalResolution;
		PixelFormat Format;
		PixelBitMask BitMask;
		UINT32 PixelsPerScanLine;
		UINTN FrameBufferSize;
		VOID_PTR FrameBufferBase;

		MonitorMode();
	};
}
