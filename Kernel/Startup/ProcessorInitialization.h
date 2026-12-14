#pragma once

#include <System/Boot/BootInformation.h>
#include <TypeDefs.h>

#if defined(KERNEL_ARCH_X64)
#include "GuardedEntryStacks.h"
#include <System/Architecture/CpuArchitecture.h>
#include <System/Architecture/CpuManager.h>
#include <System/MemoryManagement/GDT/GDT.h>

namespace Kernel::Startup
{
	struct X64ProcessorInventoryResult
	{
		Kernel::System::Architecture::CpuManagerStatus Status;
		BOOLEAN PerCpuGdtStatesReady;
	};

	Kernel::System::Architecture::CpuArchitectureStatus InitializeX64BootstrapCpuLocal();
	Kernel::System::MemoryManagement::GDT::GDTStatus InitializeX64BootstrapDescriptors(
		const X64BootstrapDescriptorStackTops& stackTops);
	X64ProcessorInventoryResult InitializeX64ProcessorInventoryAndDescriptors(
		const Kernel::System::Boot::BootInformation* bootInformation);
}
#endif
