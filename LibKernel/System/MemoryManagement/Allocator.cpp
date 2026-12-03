#include <System/MemoryManagement/Allocator.h>
#include <System/MemoryManagement/AllocatorStatus.h>

namespace Kernel::System::MemoryManagement
{
#pragma region Allocator
	BOOLEAN Allocator::_init = FALSE;
	Allocator* Allocator::_allocatorInstance = nullptr;

	Allocator::Allocator(AllocatorStatus* allocStatus, AllocFunc allocFunc, AllocZeroedFunc allocZeroedFunc, AllocPageFunc allocPageFunc, AllocPageZeroedFunc allocPageZeroedFunc, FreeFunc freeFunc, FreePageFunc freePageFunc)
	{
		_lastStatus = allocStatus;
		_allocFunc = allocFunc;
		_allocZeroedFunc = allocZeroedFunc;
		_allocPageFunc = allocPageFunc;
		_allocPageZeroedFunc = allocPageZeroedFunc;
		_freeFunc = freeFunc;
		_freePageFunc = freePageFunc;
		_initialized = TRUE;
	}

	Allocator::Allocator()
	{
		_initialized = FALSE;
		_allocFunc = nullptr;
		_allocZeroedFunc = nullptr;
		_allocPageFunc = nullptr;
		_allocPageZeroedFunc = nullptr;
		_freeFunc = nullptr;
		_freePageFunc = nullptr;
		_lastStatus = nullptr;
	}

	Allocator* Allocator::GetInstance()
	{
		if (!_init)
		{
			return nullptr;
		}
		return _allocatorInstance;
	}

	AllocatorStatus Allocator::SetWithExistingAllocator(Allocator* allocator)
	{
		if (allocator == nullptr)
		{
			if (!_allocatorInstance->IsInitalized())
			{
				return AllocatorStatus::InvalidParameters;
			}
			else
			{
				return AllocatorStatus::NotInitialized;
			}
		}

		_allocatorInstance = allocator;
		_init = TRUE;
		_allocatorInstance->_initialized = TRUE;

		*_allocatorInstance->_lastStatus = AllocatorStatus::Success;
		return *_allocatorInstance->_lastStatus;
	}

	VOID_PTR Allocator::Allocate(UINTN length)
	{
		if (!_initialized)
		{
			return nullptr;
		}

		VOID_PTR p = _allocFunc(length);
		return p;
	}
	VOID_PTR Allocator::AllocateZeroed(UINTN length)
	{
		if (!_initialized)
		{
			*_lastStatus = AllocatorStatus::NotInitialized;
			return nullptr;
		}
		VOID_PTR p = _allocZeroedFunc(length);
		
		return p;
	}
	VOID Allocator::Free(VOID_PTR ptr)
	{
		if (!_initialized)
		{
			*_lastStatus = AllocatorStatus::NotInitialized;
			return;
		}

		_freeFunc(ptr);
		
	}
	VOID_PTR Allocator::AllocatePage(UINTN pageCount)
	{
		if (!_initialized)
		{
			*_lastStatus = AllocatorStatus::NotInitialized;
			return nullptr;
		}

		VOID_PTR p = _allocPageFunc(pageCount);
		
		return p;
	}

	VOID_PTR Allocator::AllocatePageZeroed(UINTN pageCount)
	{
		if (!_initialized)
		{
			*_lastStatus = AllocatorStatus::NotInitialized;
			return nullptr;
		}

		VOID_PTR p = _allocPageZeroedFunc(pageCount);
		
		return p;
	}

	VOID Allocator::FreePage(VOID_PTR ptr, UINTN pageCount)
	{
		if (!_initialized)
		{
			*_lastStatus = AllocatorStatus::NotInitialized;
			return;
		}

		_freePageFunc(ptr, pageCount);
		
	}

	BOOLEAN Allocator::IsInitalized()
	{
		return _initialized;
	}

	AllocatorStatus Allocator::LastStatus()
	{
		return *_lastStatus;
	}

	AllocatorStatus Allocator::SetKernelAllocator(const Kernel::System::Boot::BootInformation* bootInformation)
	{
		const AllocatorStatus initializeStatus = KernelAllocator::Initialize(bootInformation);
		if (initializeStatus != AllocatorStatus::Success)
		{
			return initializeStatus;
		}

		AllocatorStatus* kernelStatus = KernelAllocator::GetStatusStorage();
		if (_allocatorInstance == nullptr)
		{
			VOID_PTR allocatorStorage = KernelAllocator::Allocate(sizeof(Allocator));
			if (allocatorStorage == nullptr)
			{
				return *kernelStatus;
			}
			_allocatorInstance = new(allocatorStorage) Allocator(
				kernelStatus,
				KernelAllocator::Allocate,
				KernelAllocator::AllocateZeroed,
				KernelAllocator::AllocatePage,
				KernelAllocator::AllocatePageZeroed,
				KernelAllocator::Free,
				KernelAllocator::FreePage);
		}
		else
		{
			_allocatorInstance->_lastStatus = kernelStatus;
			_allocatorInstance->_allocFunc = KernelAllocator::Allocate;
			_allocatorInstance->_allocZeroedFunc = KernelAllocator::AllocateZeroed;
			_allocatorInstance->_allocPageFunc = KernelAllocator::AllocatePage;
			_allocatorInstance->_allocPageZeroedFunc = KernelAllocator::AllocatePageZeroed;
			_allocatorInstance->_freeFunc = KernelAllocator::Free;
			_allocatorInstance->_freePageFunc = KernelAllocator::FreePage;
			_allocatorInstance->_initialized = TRUE;
		}

		*_allocatorInstance->_lastStatus = AllocatorStatus::Success;
		_init = TRUE;
		return AllocatorStatus::Success;
	}

#pragma endregion
}

VOID_PTR __cdecl operator new(UINTN length) noexcept(false)
{
	auto* allocator = Kernel::System::MemoryManagement::Allocator::GetInstance();
	if (allocator == nullptr)
	{
		return nullptr;
	}
	if (!allocator->IsInitalized())
	{
		return nullptr;
	}
	return allocator->Allocate(length);
}

VOID_PTR __cdecl operator new[](UINTN length) noexcept(false)
{
	auto* allocator = Kernel::System::MemoryManagement::Allocator::GetInstance();
	if (allocator == nullptr)
	{
		return nullptr;
	}
	if (!allocator->IsInitalized())
	{
		return nullptr;
	}
	return allocator->Allocate(length);
}

VOID_PTR __cdecl operator new(UINTN length, VOID_PTR ptr) noexcept
{
	return ptr;
}

VOID_PTR __cdecl operator new[](UINTN length, VOID_PTR ptr) noexcept
{
	return ptr;
}

void __cdecl operator delete(VOID_PTR ptr) noexcept
{
	auto* allocator = Kernel::System::MemoryManagement::Allocator::GetInstance();
	if (allocator == nullptr)
	{
		return;
	}
	if (!allocator->IsInitalized())
	{
		return;
	}
	return allocator->Free(ptr);
}

void __cdecl operator delete[](VOID_PTR ptr) noexcept
{
	auto* allocator = Kernel::System::MemoryManagement::Allocator::GetInstance();
	if (allocator == nullptr)
	{
		return;
	}
	if (!allocator->IsInitalized())
	{
		return;
	}
	return allocator->Free(ptr);
}

void __cdecl operator delete(VOID_PTR ptr, UINTN length) noexcept
{
	auto* allocator = Kernel::System::MemoryManagement::Allocator::GetInstance();
	if (allocator == nullptr)
	{
		return;
	}
	if (!allocator->IsInitalized())
	{
		return;
	}
	return allocator->Free(ptr);
}

void __cdecl operator delete[](VOID_PTR ptr, UINTN length) noexcept
{
	auto* allocator = Kernel::System::MemoryManagement::Allocator::GetInstance();
	if (allocator == nullptr)
	{
		return;
	}
	if (!allocator->IsInitalized())
	{
		return;
	}
	return allocator->Free(ptr);
}

void __cdecl operator delete(VOID_PTR ptr, VOID_PTR place) noexcept
{
	auto* allocator = Kernel::System::MemoryManagement::Allocator::GetInstance();
	if (allocator == nullptr)
	{
		return;
	}
	if (!allocator->IsInitalized())
	{
		return;
	}
	return allocator->Free(ptr);
}

void __cdecl operator delete[](VOID_PTR ptr, VOID_PTR place) noexcept
{
	auto* allocator = Kernel::System::MemoryManagement::Allocator::GetInstance();
	if (allocator == nullptr)
	{
		return;
	}
	if (!allocator->IsInitalized())
	{
		return;
	}
	return allocator->Free(ptr);
}

