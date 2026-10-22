#pragma once
#include <TypeDefs.h>
#include <System/Boot/BootInformation.h>
#include <System/MemoryManagement/AllocatorStatus.h>

namespace Common::System::MemoryManagement
{
	// Bootstrap allocator: initialize after ExitBootServices while RAM is directly addressable.
	// It currently releases only conventional-memory pages; Boot Services pages stay reserved.
	class KernelAllocator
	{
	public:
		static AllocatorStatus Initialize(const Common::System::Boot::BootInformation* bootInformation);
		static AllocatorStatus* GetStatusStorage();

		static VOID_PTR Allocate(UINTN length);
		static VOID_PTR AllocateZeroed(UINTN length);
		static VOID_PTR AllocatePage(UINTN pageCount);
		static VOID_PTR AllocatePageZeroed(UINTN pageCount);
		static VOID Free(VOID_PTR ptr);
		static VOID FreePage(VOID_PTR ptr, UINTN pageCount);
	};
}
