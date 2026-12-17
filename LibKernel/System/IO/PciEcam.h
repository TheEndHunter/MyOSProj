#pragma once

#include <System/Boot/BootInformation.h>

namespace Kernel::IO::Pci
{
	enum class PciEcamStatus : UINT8
	{
		Success,
		InvalidParameters,
		InvalidBootInformation,
		InvalidAcpiTable,
		InvalidDeviceTree,
		NoHostBridge,
		NoDevices,
		BufferTooSmall,
		InvalidAddress,
		UnsupportedHardware,
		MappingFailure
	};

	struct PciEcamRegion
	{
		// Physical ECAM address for StartBus; ACPI MCFG bases are normalized to this bus.
		UINT64 BaseAddress;
		UINT64 Size;
		UINT16 Segment;
		UINT8 StartBus;
		UINT8 EndBus;
	};

	struct PciDeviceIdentity
	{
		UINT16 Segment;
		UINT8 Bus;
		UINT8 Device;
		UINT8 Function;
		UINT16 VendorId;
		UINT16 DeviceId;
		UINT8 RevisionId;
		UINT8 ProgrammingInterface;
		UINT8 Subclass;
		UINT8 ClassCode;
		UINT8 HeaderType;
	};

	class PciEcam
	{
	public:
		static PciEcamStatus DiscoverRegions(
			const Kernel::System::Boot::BootInformation* bootInformation,
			PciEcamRegion* regions,
			UINTN regionCapacity,
			UINTN* regionCount);

		static PciEcamStatus EnumerateDevices(
			const PciEcamRegion* regions,
			UINTN regionCount,
			PciDeviceIdentity* devices,
			UINTN deviceCapacity,
			UINTN* deviceCount);

		// ECAM accesses are mapped as device memory for each bounded configuration window.
		static PciEcamStatus ReadConfig32(
			const PciEcamRegion& region,
			UINT8 bus,
			UINT8 device,
			UINT8 function,
			UINT16 offset,
			UINT32* value);

		static PciEcamStatus WriteConfig32(
			const PciEcamRegion& region,
			UINT8 bus,
			UINT8 device,
			UINT8 function,
			UINT16 offset,
			UINT32 value);
	};
}
