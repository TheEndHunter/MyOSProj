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

	struct DeviceTreePl011UartRegion
	{
		UINT64 BaseAddress;
		UINT64 Size;
		UINT32 InterruptParentPhandle;
		UINT32 InterruptHardwareId;
		UINT32 InterruptNumber;
		UINT32 InterruptFlags;
		UINT8 InterruptType;
		BOOLEAN HasInterrupt;
	};

	struct DeviceTreeGicV3Region
	{
		UINT64 DistributorBaseAddress;
		UINT64 DistributorSize;
		UINT64 RedistributorBaseAddress;
		UINT64 RedistributorSize;
	};

	enum class DeviceTreeGicVersion : UINT8
	{
		V2 = 2,
		V3 = 3
	};

	struct DeviceTreeGicRegion
	{
		DeviceTreeGicVersion Version;
		UINT64 DistributorBaseAddress;
		UINT64 DistributorSize;
		UINT64 CpuInterfaceBaseAddress;
		UINT64 CpuInterfaceSize;
		UINT64 RedistributorBaseAddress;
		UINT64 RedistributorSize;
	};

	BOOLEAN FindDeviceTreePciEcamRegions(
		UINT64 deviceTreeAddress,
		DeviceTreePciEcamRegion* regions,
		UINTN regionCapacity,
		UINTN* regionCount);
	BOOLEAN FindDeviceTreePl011UartRegion(
		UINT64 deviceTreeAddress,
		DeviceTreePl011UartRegion* region);
	BOOLEAN FindDeviceTreeGicV3Region(
		UINT64 deviceTreeAddress,
		DeviceTreeGicV3Region* region);
	BOOLEAN FindDeviceTreeGicRegion(UINT64 deviceTreeAddress, DeviceTreeGicRegion* region);
}
