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
		static Status GetLastStatus();
	};
}
