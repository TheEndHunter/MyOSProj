#pragma once

#include "UEFIDef.h"
#include <Guid.h>

namespace Efi
{
	constinit const ALIGN(8) Guid DevicePathProtocol_GUID =
		{ 0x09576e91, 0x6d3f, 0x11d2, { 0x8e, 0x39, 0x00, 0xa0, 0xc9, 0x69, 0x72, 0x3b } };

	struct DevicePathProtocol
	{
	public:
		UINT8 Type;
		UINT8 SubType;
		UINT8 Length[2];
	};
}
