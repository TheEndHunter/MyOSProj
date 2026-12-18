#pragma once

#include <System/Boot/BootInformation.h>

namespace Kernel::System::Boot
{
	enum class AcpiMadtStatus : UINT8
	{
		Success,
		AcpiUnavailable,
		NotFound,
		InvalidParameters,
		InvalidTable,
		UnsupportedRevision
	};

	struct AcpiGicV3Region
	{
		UINT64 DistributorBase;
		UINT64 DistributorSize;
		UINT64 RedistributorBase;
		UINT64 RedistributorSize;
	};

	inline constexpr UINTN MaximumAcpiIoApicCount = 16;
	inline constexpr UINTN MaximumAcpiInterruptSourceOverrideCount = 32;

	struct AcpiIoApicDescriptor
	{
		UINT8 Id = 0;
		UINT32 MmioAddress = 0;
		UINT32 GlobalSystemInterruptBase = 0;
	};

	struct AcpiInterruptSourceOverride
	{
		UINT8 Bus = 0;
		UINT8 Source = 0;
		UINT32 GlobalSystemInterrupt = 0;
		UINT16 Flags = 0;
	};

	struct AcpiIoApicConfiguration
	{
		AcpiIoApicDescriptor IoApics[MaximumAcpiIoApicCount]{};
		UINTN IoApicCount = 0;
		AcpiInterruptSourceOverride Overrides[MaximumAcpiInterruptSourceOverrideCount]{};
		UINTN OverrideCount = 0;
	};

	enum class AcpiGicVersion : UINT8
	{
		Unknown = 0,
		V2 = 2,
		V3 = 3,
		V4 = 4
	};

	struct AcpiGicRegion
	{
		AcpiGicVersion Version;
		UINT64 DistributorBase;
		UINT64 DistributorSize;
		UINT64 CpuInterfaceBase;
		UINT64 CpuInterfaceSize;
		UINT64 RedistributorBase;
		UINT64 RedistributorSize;
	};

	AcpiMadtStatus FindAcpiMadt(const BootInformation* bootInformation, UINT64* madtAddress);
	AcpiMadtStatus FindAcpiFadtCmosRtcPresence(const BootInformation* bootInformation,
		BOOLEAN* cmosRtcDeclaredPresent);
	AcpiMadtStatus FindAcpiGicV3Region(const BootInformation* bootInformation,
		AcpiGicV3Region* region);
	AcpiMadtStatus FindAcpiGicRegion(const BootInformation* bootInformation, AcpiGicRegion* region);
	AcpiMadtStatus FindAcpiIoApicConfiguration(const BootInformation* bootInformation,
		AcpiIoApicConfiguration* configuration);
}