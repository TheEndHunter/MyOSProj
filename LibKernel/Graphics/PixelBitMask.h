#pragma once

#include <TypeDefs.h>

namespace Common::Graphics
{
	struct PixelBitMask
	{
		PixelBitMask();
		PixelBitMask(UINT32 red, UINT32 green, UINT32 blue, UINT32 alpha);

		UINT32 RedMask;
		UINT32 GreenMask;
		UINT32 BlueMask;
		UINT32 AlphaMask;
	};
}
