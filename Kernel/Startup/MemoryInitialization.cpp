#include "MemoryInitialization.h"

#include <System/Memory/VirtualMemoryManager.h>
#include <System/MemoryManagement/Allocator.h>

namespace Kernel::Startup
{
	Kernel::System::MemoryManagement::AllocatorStatus InitializePhysicalAllocator(
		const Kernel::System::Boot::BootInformation* bootInformation)
	{
		return Kernel::System::MemoryManagement::Allocator::SetKernelAllocator(bootInformation);
	}

	Kernel::Memory::VirtualMemoryStatus InitializeVirtualMemory(
		const Kernel::System::Boot::BootInformation* bootInformation)
	{
		return Kernel::Memory::VirtualMemoryManager::Initialize(bootInformation);
	}
}