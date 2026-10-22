#include <System/Memory/PageAllocator.h>

namespace
{
	constexpr UINTN PageSize = 4096;
	constexpr UINTN AllocationAlignment = 16;
	constexpr UINT64 AllocationMagic = 0x4B4D454D414C4C4F;

	struct FreePageBlock
	{
		FreePageBlock* Next;
		UINTN PageCount;
	};

	struct alignas(AllocationAlignment) AllocationHeader
	{
		UINT64 Magic;
		UINTN PageCount;
	};

	FreePageBlock* FreeBlocks = nullptr;
	BOOLEAN IsInitialized = FALSE;
	Kernel::Memory::Status LastStatus = Kernel::Memory::Status::NotInitialized;

	BOOLEAN InsertFreeRange(UINTN start, UINTN pageCount)
	{
		if (pageCount == 0 || start % PageSize != 0 || pageCount > (static_cast<UINTN>(-1) - start) / PageSize)
			return FALSE;

		const UINTN end = start + pageCount * PageSize;
		FreePageBlock* previous = nullptr;
		FreePageBlock* current = FreeBlocks;
		while (current != nullptr && reinterpret_cast<UINTN>(current) < start)
		{
			previous = current;
			current = current->Next;
		}

		const UINTN previousEnd = previous == nullptr
			? 0
			: reinterpret_cast<UINTN>(previous) + previous->PageCount * PageSize;
		const UINTN currentStart = reinterpret_cast<UINTN>(current);
		if ((previous != nullptr && previousEnd > start) || (current != nullptr && end > currentStart))
			return FALSE;

		if (previous != nullptr && previousEnd == start)
		{
			if (pageCount > static_cast<UINTN>(-1) - previous->PageCount)
				return FALSE;
			if (current != nullptr && end == currentStart)
			{
				const UINTN combinedCount = previous->PageCount + pageCount;
				if (current->PageCount > static_cast<UINTN>(-1) - combinedCount)
					return FALSE;
				previous->PageCount = combinedCount + current->PageCount;
				previous->Next = current->Next;
			}
			else
			{
				previous->PageCount += pageCount;
			}
			return TRUE;
		}

		auto* block = reinterpret_cast<FreePageBlock*>(start);
		block->PageCount = pageCount;
		block->Next = current;
		if (current != nullptr && end == currentStart)
		{
			if (current->PageCount > static_cast<UINTN>(-1) - block->PageCount)
				return FALSE;
			block->PageCount += current->PageCount;
			block->Next = current->Next;
		}

		if (previous == nullptr)
			FreeBlocks = block;
		else
			previous->Next = block;
		return TRUE;
	}

	void ZeroMemory(VOID_PTR buffer, UINTN size)
	{
		auto* bytes = static_cast<UINT8*>(buffer);
		for (UINTN index = 0; index < size; ++index)
			bytes[index] = 0;
	}

	VOID_PTR AllocateHeapPages(UINTN size, BOOLEAN zeroed)
	{
		if (size == 0) size = 1;
		if (size > static_cast<UINTN>(-1) - sizeof(AllocationHeader) - (PageSize - 1))
		{
			LastStatus = Kernel::Memory::Status::OutOfMemory;
			return nullptr;
		}

		const UINTN pageCount = (size + sizeof(AllocationHeader) + PageSize - 1) / PageSize;
		VOID_PTR allocation = zeroed
			? Kernel::Memory::PageAllocator::AllocatePagesZeroed(pageCount)
			: Kernel::Memory::PageAllocator::AllocatePages(pageCount);
		if (allocation == nullptr)
			return nullptr;

		auto* header = static_cast<AllocationHeader*>(allocation);
		header->Magic = AllocationMagic;
		header->PageCount = pageCount;
		return static_cast<UINT8*>(allocation) + sizeof(AllocationHeader);
	}
}

namespace Kernel::Memory
{
	Status PageAllocator::Initialize(const Common::System::Boot::BootInformation* bootInformation)
	{
		if (IsInitialized)
			return LastStatus = Status::AlreadyInitialized;
		if (bootInformation == nullptr ||
			bootInformation->Version != Common::System::Boot::BootInformationVersion ||
			bootInformation->Size < sizeof(Common::System::Boot::BootInformation) ||
			bootInformation->MemoryMap == nullptr || bootInformation->MemoryRegionCount == 0)
			return LastStatus = Status::InvalidBootInformation;

		const UINTN maximumAddress = static_cast<UINTN>(-1);
		for (UINTN index = 0; index < bootInformation->MemoryRegionCount; ++index)
		{
			const auto& region = bootInformation->MemoryMap[index];
			if (region.Type != Common::System::Boot::MemoryRegionType::Usable || region.PageCount == 0)
				continue;
			if (region.BaseAddress > maximumAddress || region.PageCount > maximumAddress)
				return LastStatus = Status::InvalidBootInformation;
			const UINTN start = static_cast<UINTN>(region.BaseAddress);
			const UINTN pageCount = static_cast<UINTN>(region.PageCount);
			if (start % PageSize != 0 || pageCount > (maximumAddress - start) / PageSize)
				return LastStatus = Status::InvalidBootInformation;
		}

		FreeBlocks = nullptr;
		for (UINTN index = 0; index < bootInformation->MemoryRegionCount; ++index)
		{
			const auto& region = bootInformation->MemoryMap[index];
			if (region.Type != Common::System::Boot::MemoryRegionType::Usable || region.PageCount == 0)
				continue;

			UINTN start = static_cast<UINTN>(region.BaseAddress);
			UINTN pageCount = static_cast<UINTN>(region.PageCount);
			if (start == 0)
			{
				start += PageSize;
				--pageCount;
			}
			if (pageCount != 0 && !InsertFreeRange(start, pageCount))
			{
				FreeBlocks = nullptr;
				return LastStatus = Status::InvalidBootInformation;
			}
		}

		if (FreeBlocks == nullptr)
			return LastStatus = Status::OutOfMemory;

		IsInitialized = TRUE;
		return LastStatus = Status::Success;
	}

	VOID_PTR PageAllocator::AllocatePages(UINTN pageCount)
	{
		if (!IsInitialized)
			return LastStatus = Status::NotInitialized, nullptr;
		if (pageCount == 0 || pageCount > static_cast<UINTN>(-1) / PageSize)
			return LastStatus = Status::InvalidParameters, nullptr;

		FreePageBlock* previous = nullptr;
		FreePageBlock* block = FreeBlocks;
		while (block != nullptr)
		{
			if (block->PageCount >= pageCount)
			{
				const UINTN start = reinterpret_cast<UINTN>(block);
				const UINTN remainingPages = block->PageCount - pageCount;
				if (remainingPages == 0)
				{
					if (previous == nullptr)
						FreeBlocks = block->Next;
					else
						previous->Next = block->Next;
				}
				else
				{
					auto* remainder = reinterpret_cast<FreePageBlock*>(start + pageCount * PageSize);
					remainder->PageCount = remainingPages;
					remainder->Next = block->Next;
					if (previous == nullptr)
						FreeBlocks = remainder;
					else
						previous->Next = remainder;
				}
				LastStatus = Status::Success;
				return reinterpret_cast<VOID_PTR>(start);
			}
			previous = block;
			block = block->Next;
		}

		LastStatus = Status::OutOfMemory;
		return nullptr;
	}

	VOID_PTR PageAllocator::AllocatePagesZeroed(UINTN pageCount)
	{
		if (pageCount == 0 || pageCount > static_cast<UINTN>(-1) / PageSize)
			return LastStatus = Status::InvalidParameters, nullptr;
		VOID_PTR allocation = AllocatePages(pageCount);
		if (allocation != nullptr)
			ZeroMemory(allocation, pageCount * PageSize);
		return allocation;
	}

	Status PageAllocator::FreePages(VOID_PTR address, UINTN pageCount)
	{
		if (!IsInitialized)
			return LastStatus = Status::NotInitialized;
		if (address == nullptr || pageCount == 0)
			return LastStatus = Status::InvalidParameters;

		const UINTN start = reinterpret_cast<UINTN>(address);
		if (start % PageSize != 0 || pageCount > (static_cast<UINTN>(-1) - start) / PageSize ||
			!InsertFreeRange(start, pageCount))
			return LastStatus = Status::InvalidParameters;
		return LastStatus = Status::Success;
	}

	VOID_PTR PageAllocator::Allocate(UINTN size)
	{
		return AllocateHeapPages(size, FALSE);
	}

	VOID_PTR PageAllocator::AllocateZeroed(UINTN size)
	{
		return AllocateHeapPages(size, TRUE);
	}

	Status PageAllocator::Free(VOID_PTR address)
	{
		if (address == nullptr)
			return LastStatus = Status::Success;
		if (!IsInitialized)
			return LastStatus = Status::NotInitialized;

		auto* header = reinterpret_cast<AllocationHeader*>(static_cast<UINT8*>(address) - sizeof(AllocationHeader));
		if (header->Magic != AllocationMagic || header->PageCount == 0)
			return LastStatus = Status::InvalidParameters;

		const UINTN pageCount = header->PageCount;
		header->Magic = 0;
		return FreePages(header, pageCount);
	}

	Status PageAllocator::GetLastStatus()
	{
		return LastStatus;
	}
}
