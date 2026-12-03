#pragma once

#include <TypeDefs.h>
#include <System/Boot/BootInformation.h>

namespace Kernel::Memory
{
	enum class Status : UINT8
	{
		Success,
		InvalidBootInformation,
		AlreadyInitialized,
		NotInitialized,
		InvalidParameters,
		OutOfMemory
	};

	class PageAllocator
	{
	public:
		static Status Initialize(const Kernel::System::Boot::BootInformation* bootInformation);
		static VOID_PTR AllocatePages(UINTN pageCount);
		static VOID_PTR AllocatePagesZeroed(UINTN pageCount);
		static Status FreePages(VOID_PTR address, UINTN pageCount);
		static VOID_PTR Allocate(UINTN size);
		static VOID_PTR AllocateZeroed(UINTN size);
		static Status Free(VOID_PTR address);
		static Status GetLastStatus();
	};
}
