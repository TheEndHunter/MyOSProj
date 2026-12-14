#pragma once

#include <System/Boot/BootInformation.h>
#include <System/Memory/VirtualMemoryManager.h>
#include <System/MemoryManagement/AllocatorStatus.h>

namespace Kernel::Startup
{
	Kernel::System::MemoryManagement::AllocatorStatus InitializePhysicalAllocator(
		const Kernel::System::Boot::BootInformation* bootInformation);

	Kernel::Memory::VirtualMemoryStatus InitializeVirtualMemory(
		const Kernel::System::Boot::BootInformation* bootInformation);
}