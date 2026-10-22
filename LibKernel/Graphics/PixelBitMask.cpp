#include <Graphics/PixelBitMask.h>

namespace Common::Graphics
{
	PixelBitMask::PixelBitMask() : PixelBitMask(0, 0, 0, 0)
	{
	}

	PixelBitMask::PixelBitMask(UINT32 red, UINT32 green, UINT32 blue, UINT32 alpha)
		: RedMask(red), GreenMask(green), BlueMask(blue), AlphaMask(alpha)
	{
	}
}
