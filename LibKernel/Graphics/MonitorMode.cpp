#include <Graphics/MonitorMode.h>

namespace Kernel::Graphics
{
	MonitorMode::MonitorMode()
		: Version(0), HorizontalResolution(0), VerticalResolution(0), Format(PixelFormat::RedGreenBlueReserved8BitPerColor),
		  BitMask(), PixelsPerScanLine(0), FrameBufferSize(0), FrameBufferBase(nullptr)
	{
	}
}
