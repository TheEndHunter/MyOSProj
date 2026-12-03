#include <Graphics/MonitorMode.h>

namespace Boot::Graphics
{
	MonitorMode::MonitorMode() : Version(0), HorizontalResolution(0), VerticalResolution(0), Format(PixelFormat::RedGreenBlueReserved8BitPerColor), BitMask(PixelBitMask()), PixelsPerScanLine(0), FrameBufferSize(0), FrameBufferBase(nullptr)
	{}

	MonitorMode::MonitorMode(UINT32 version, UINT32 horizonalRes, UINT32 verticalRes, PixelFormat format, PixelBitMask bitMask, UINT32 pixelsPerScanLine, UINTN fbSize, VOID_PTR* fbPtr) : Version(version),
		HorizontalResolution(horizonalRes), VerticalResolution(verticalRes), Format(format), BitMask(bitMask), PixelsPerScanLine(pixelsPerScanLine), FrameBufferSize(fbSize), FrameBufferBase(fbPtr)
	{
		if (PixelsPerScanLine < HorizontalResolution)
		{
			PixelsPerScanLine = HorizontalResolution;
		}
	}

	MonitorMode::MonitorMode(Efi::GraphicsOutputProtocolMode* mode) : Version(mode->Info->Version), HorizontalResolution(mode->Info->HorizontalResolution), VerticalResolution(mode->Info->VerticalResolution), PixelsPerScanLine(mode->Info->PixelsPerScanLine), FrameBufferSize(mode->FrameBufferSize),
		Format((PixelFormat)mode->Info->PixelFormat), BitMask(PixelBitMask(mode->Info->PixelInformation)), FrameBufferBase(mode->FrameBufferBase)
	{
		if (PixelsPerScanLine < HorizontalResolution)
		{
			PixelsPerScanLine = HorizontalResolution;
		}
	}

	// <-- Add this new constructor implementation
	MonitorMode::MonitorMode(Efi::GraphicsOutputModeInformation* info, VOID_PTR fbBase) :
		Version(info->Version),
		HorizontalResolution(info->HorizontalResolution),
		VerticalResolution(info->VerticalResolution),
		PixelsPerScanLine(info->PixelsPerScanLine),
		Format((PixelFormat)info->PixelFormat),
		BitMask(PixelBitMask(info->PixelInformation)),
		FrameBufferBase(fbBase)
	{
		if (PixelsPerScanLine < HorizontalResolution)
		{
			PixelsPerScanLine = HorizontalResolution;
		}

		UINT32 bytesPerPixel = (Format == PixelFormat::BltOnly) ? 0 : 4;
		FrameBufferSize = (UINTN)PixelsPerScanLine * (UINTN)VerticalResolution * bytesPerPixel;
	}
}