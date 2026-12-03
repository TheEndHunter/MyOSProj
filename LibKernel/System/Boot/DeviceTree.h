#pragma once

#include <TypeDefs.h>

namespace Kernel::System::Boot
{
	struct DeviceTreePciEcamRegion
	{
		UINT64 BaseAddress;
		UINT64 Size;
		UINT16 Segment;
		UINT8 StartBus;
		UINT8 EndBus;
	};

	BOOLEAN FindDeviceTreePciEcamRegions(
		UINT64 deviceTreeAddress,
		DeviceTreePciEcamRegion* regions,
		UINTN regionCapacity,
		UINTN* regionCount);
}
