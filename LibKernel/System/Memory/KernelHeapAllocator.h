#pragma once

#include <System/Memory/PageAllocator.h>

namespace Kernel::Memory
{
	class KernelHeapAllocator
	{
	public:
		static Status Initialize();
		static VOID_PTR Allocate(UINTN size);
		static VOID_PTR AllocateZeroed(UINTN size);
		static Status Free(VOID_PTR address);
		static Status GetLastStatus();
	};
}