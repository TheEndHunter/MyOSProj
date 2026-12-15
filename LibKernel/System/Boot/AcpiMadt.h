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
		InvalidTable
	};

	struct AcpiGicV3Region
	{
		UINT64 DistributorBase;
		UINT64 DistributorSize;
		UINT64 RedistributorBase;
		UINT64 RedistributorSize;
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
	AcpiMadtStatus FindAcpiGicV3Region(const BootInformation* bootInformation,
		AcpiGicV3Region* region);
	AcpiMadtStatus FindAcpiGicRegion(const BootInformation* bootInformation, AcpiGicRegion* region);
}