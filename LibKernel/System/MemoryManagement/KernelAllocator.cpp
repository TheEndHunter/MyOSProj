#include <System/MemoryManagement/KernelAllocator.h>
#include <System/Memory/KernelHeapAllocator.h>
#include <System/Memory/PageAllocator.h>

namespace
{
	using Kernel::System::MemoryManagement::AllocatorStatus;
	AllocatorStatus LastStatus = AllocatorStatus::NotInitialized;

	AllocatorStatus ConvertStatus(Kernel::Memory::Status status)
	{
		switch (status)
		{
		case Kernel::Memory::Status::Success:
			return AllocatorStatus::Success;
		case Kernel::Memory::Status::OutOfMemory:
			return AllocatorStatus::NotEnoughPages;
		case Kernel::Memory::Status::NotInitialized:
			return AllocatorStatus::NotInitialized;
		case Kernel::Memory::Status::InvalidBootInformation:
		case Kernel::Memory::Status::AlreadyInitialized:
		case Kernel::Memory::Status::InvalidParameters:
		default:
			return AllocatorStatus::InvalidParameters;
		}
	}

	void UpdateStatus()
	{
		LastStatus = ConvertStatus(Kernel::Memory::PageAllocator::GetLastStatus());
	}
}

namespace Kernel::System::MemoryManagement
{
	AllocatorStatus KernelAllocator::Initialize(const Kernel::System::Boot::BootInformation* bootInformation)
	{
		LastStatus = ConvertStatus(Kernel::Memory::PageAllocator::Initialize(bootInformation));
		if (LastStatus != AllocatorStatus::Success)
			return LastStatus;
		LastStatus = ConvertStatus(Kernel::Memory::KernelHeapAllocator::Initialize());
		return LastStatus;
	}

	AllocatorStatus* KernelAllocator::GetStatusStorage()
	{
		return &LastStatus;
	}

	VOID_PTR KernelAllocator::AllocatePage(UINTN pageCount)
	{
		VOID_PTR result = Kernel::Memory::PageAllocator::AllocatePages(pageCount);
		UpdateStatus();
		return result;
	}

	VOID_PTR KernelAllocator::AllocatePageZeroed(UINTN pageCount)
	{
		VOID_PTR result = Kernel::Memory::PageAllocator::AllocatePagesZeroed(pageCount);
		UpdateStatus();
		return result;
	}

	VOID_PTR KernelAllocator::Allocate(UINTN length)
	{
		VOID_PTR result = Kernel::Memory::KernelHeapAllocator::Allocate(length);
		LastStatus = ConvertStatus(Kernel::Memory::KernelHeapAllocator::GetLastStatus());
		return result;
	}

	VOID_PTR KernelAllocator::AllocateZeroed(UINTN length)
	{
		VOID_PTR result = Kernel::Memory::KernelHeapAllocator::AllocateZeroed(length);
		LastStatus = ConvertStatus(Kernel::Memory::KernelHeapAllocator::GetLastStatus());
		return result;
	}

	VOID KernelAllocator::FreePage(VOID_PTR ptr, UINTN pageCount)
	{
		LastStatus = ConvertStatus(Kernel::Memory::PageAllocator::FreePages(ptr, pageCount));
	}

	VOID KernelAllocator::Free(VOID_PTR ptr)
	{
		LastStatus = ConvertStatus(Kernel::Memory::KernelHeapAllocator::Free(ptr));
	}
}