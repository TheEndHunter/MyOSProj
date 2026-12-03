#pragma once
#include <TypeDefs.h>
#include <System/MemoryManagement/Allocator.h>

VOID_PTR operator new(UINTN length)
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

VOID_PTR operator new[](UINTN length)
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

VOID_PTR operator new(UINTN length, VOID_PTR ptr)
{
	return ptr;
}

VOID_PTR operator new[](UINTN length, VOID_PTR ptr)
{
	return ptr;
}

void operator delete(VOID_PTR ptr)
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

void operator delete[](VOID_PTR ptr)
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

void operator delete(VOID_PTR ptr, UINTN length)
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

void operator delete[](VOID_PTR ptr, UINTN length)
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

void operator delete(VOID_PTR ptr, VOID_PTR place)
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

void operator delete[](VOID_PTR ptr, VOID_PTR place)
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