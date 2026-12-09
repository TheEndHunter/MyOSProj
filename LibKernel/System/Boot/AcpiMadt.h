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

	AcpiMadtStatus FindAcpiMadt(const BootInformation* bootInformation, UINT64* madtAddress);
	AcpiMadtStatus FindAcpiGicV3Region(const BootInformation* bootInformation,
		AcpiGicV3Region* region);
}