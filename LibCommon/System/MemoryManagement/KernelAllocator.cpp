#include <System/MemoryManagement/KernelAllocator.h>
#include <MemoryType.h>

namespace
{
	constexpr UINTN PageSize = 4096;
	constexpr UINTN AllocationAlignment = 16;
	constexpr UINT64 AllocationMagic = 0x4B414C4C4F434154;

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
	Common::System::MemoryManagement::AllocatorStatus LastStatus =
		Common::System::MemoryManagement::AllocatorStatus::NotInitialized;

	using Common::System::MemoryManagement::AllocatorStatus;

	BOOLEAN InsertFreeRange(UINTN start, UINTN pageCount)
	{
		if (pageCount == 0 || start % PageSize != 0 || pageCount > (static_cast<UINTN>(-1) - start) / PageSize)
		{
			return FALSE;
		}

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
		{
			return FALSE;
		}

		if (previous != nullptr && previousEnd == start)
		{
			if (pageCount > static_cast<UINTN>(-1) - previous->PageCount)
			{
				return FALSE;
			}
			if (current != nullptr && end == currentStart)
			{
				const UINTN combinedCount = previous->PageCount + pageCount;
				if (current->PageCount > static_cast<UINTN>(-1) - combinedCount)
				{
					return FALSE;
				}
				previous->PageCount = combinedCount + current->PageCount;
				previous->Next = current->Next;
			}
			else
			{
				previous->PageCount += pageCount;
			}
			return TRUE;
		}

		FreePageBlock* block = reinterpret_cast<FreePageBlock*>(start);
		block->PageCount = pageCount;
		block->Next = current;
		if (current != nullptr && end == currentStart)
		{
			if (current->PageCount > static_cast<UINTN>(-1) - block->PageCount)
			{
				return FALSE;
			}
			block->PageCount += current->PageCount;
			block->Next = current->Next;
		}

		if (previous == nullptr)
		{
			FreeBlocks = block;
		}
		else
		{
			previous->Next = block;
		}
		return TRUE;
	}

	void ZeroMemory(VOID_PTR buffer, UINTN size)
	{
		UINT8* bytes = static_cast<UINT8*>(buffer);
		for (UINTN index = 0; index < size; ++index)
		{
			bytes[index] = 0;
		}
	}

	VOID_PTR AllocateHeapPages(UINTN length, BOOLEAN zeroed)
	{
		// The early heap is page-granular; a sub-page free-list can replace it later.
		if (length == 0)
		{
			length = 1;
		}
		if (length > static_cast<UINTN>(-1) - sizeof(AllocationHeader) - (PageSize - 1))
		{
			LastStatus = AllocatorStatus::NotEnoughMemory;
			return nullptr;
		}

		const UINTN totalSize = length + sizeof(AllocationHeader);
		const UINTN pageCount = (totalSize + PageSize - 1) / PageSize;
		VOID_PTR allocation = zeroed
			? Common::System::MemoryManagement::KernelAllocator::AllocatePageZeroed(pageCount)
			: Common::System::MemoryManagement::KernelAllocator::AllocatePage(pageCount);
		if (allocation == nullptr)
		{
			return nullptr;
		}

		AllocationHeader* header = static_cast<AllocationHeader*>(allocation);
		header->Magic = AllocationMagic;
		header->PageCount = pageCount;
		return static_cast<UINT8*>(allocation) + sizeof(AllocationHeader);
	}
}

namespace Common::System::MemoryManagement
{
	AllocatorStatus KernelAllocator::Initialize(const Efi::BootInformation* bootInformation)
	{
		if (IsInitialized || bootInformation == nullptr ||
			bootInformation->Version != Efi::BootInformationVersion ||
			bootInformation->Size < sizeof(Efi::BootInformation) ||
			bootInformation->MemoryMap == nullptr ||
			bootInformation->MemoryDescriptorSize < sizeof(Efi::MemoryDescriptor) ||
			bootInformation->MemoryMapSize == 0 ||
			bootInformation->MemoryMapSize % bootInformation->MemoryDescriptorSize != 0 ||
			bootInformation->MemoryDescriptorVersion != Efi::MemoryDescriptorVersion)
		{
			LastStatus = AllocatorStatus::InvalidParameters;
			return LastStatus;
		}

		FreeBlocks = nullptr;
		const UINT8* mapBytes = reinterpret_cast<const UINT8*>(bootInformation->MemoryMap);
		for (UINTN offset = 0; offset < bootInformation->MemoryMapSize; offset += bootInformation->MemoryDescriptorSize)
		{
			const Efi::MemoryDescriptor* descriptor = reinterpret_cast<const Efi::MemoryDescriptor*>(mapBytes + offset);
			if (descriptor->Type != static_cast<UINT32>(Efi::MemoryType::ConventionalMemory) ||
				(static_cast<UINT64>(descriptor->Attribute) & static_cast<UINT64>(Efi::MemoryAttributes::Runtime)) != 0 ||
				descriptor->NumberOfPages == 0)
			{
				continue;
			}

			if (descriptor->NumberOfPages > static_cast<UINT64>(static_cast<UINTN>(-1)))
			{
				FreeBlocks = nullptr;
				LastStatus = AllocatorStatus::InvalidParameters;
				return LastStatus;
			}

			UINTN start = reinterpret_cast<UINTN>(descriptor->PhysicalStart);
			UINTN pageCount = static_cast<UINTN>(descriptor->NumberOfPages);
			if (start % PageSize != 0 || pageCount > (static_cast<UINTN>(-1) - start) / PageSize)
			{
				FreeBlocks = nullptr;
				LastStatus = AllocatorStatus::InvalidParameters;
				return LastStatus;
			}

			if (start == 0)
			{
				start += PageSize;
				--pageCount;
			}
			if (pageCount != 0 && !InsertFreeRange(start, pageCount))
			{
				FreeBlocks = nullptr;
				LastStatus = AllocatorStatus::InvalidParameters;
				return LastStatus;
			}
		}

		if (FreeBlocks == nullptr)
		{
			LastStatus = AllocatorStatus::NotEnoughPages;
			return LastStatus;
		}

		IsInitialized = TRUE;
		LastStatus = AllocatorStatus::Success;
		return LastStatus;
	}

	AllocatorStatus* KernelAllocator::GetStatusStorage()
	{
		return &LastStatus;
	}

	VOID_PTR KernelAllocator::AllocatePage(UINTN pageCount)
	{
		if (!IsInitialized)
		{
			LastStatus = AllocatorStatus::NotInitialized;
			return nullptr;
		}
		if (pageCount == 0 || pageCount > static_cast<UINTN>(-1) / PageSize)
		{
			LastStatus = AllocatorStatus::InvalidParameters;
			return nullptr;
		}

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
					{
						FreeBlocks = block->Next;
					}
					else
					{
						previous->Next = block->Next;
					}
				}
				else
				{
					FreePageBlock* remainder = reinterpret_cast<FreePageBlock*>(start + pageCount * PageSize);
					remainder->PageCount = remainingPages;
					remainder->Next = block->Next;
					if (previous == nullptr)
					{
						FreeBlocks = remainder;
					}
					else
					{
						previous->Next = remainder;
					}
				}
				LastStatus = AllocatorStatus::Success;
				return reinterpret_cast<VOID_PTR>(start);
			}
			previous = block;
			block = block->Next;
		}

		LastStatus = AllocatorStatus::NotEnoughPages;
		return nullptr;
	}

	VOID_PTR KernelAllocator::AllocatePageZeroed(UINTN pageCount)
	{
		if (pageCount == 0 || pageCount > static_cast<UINTN>(-1) / PageSize)
		{
			LastStatus = AllocatorStatus::InvalidParameters;
			return nullptr;
		}
		VOID_PTR allocation = AllocatePage(pageCount);
		if (allocation != nullptr)
		{
			ZeroMemory(allocation, pageCount * PageSize);
		}
		return allocation;
	}

	VOID_PTR KernelAllocator::Allocate(UINTN length)
	{
		return AllocateHeapPages(length, FALSE);
	}

	VOID_PTR KernelAllocator::AllocateZeroed(UINTN length)
	{
		return AllocateHeapPages(length, TRUE);
	}

	VOID KernelAllocator::FreePage(VOID_PTR ptr, UINTN pageCount)
	{
		if (!IsInitialized)
		{
			LastStatus = AllocatorStatus::NotInitialized;
			return;
		}
		if (ptr == nullptr || pageCount == 0)
		{
			LastStatus = AllocatorStatus::InvalidParameters;
			return;
		}

		const UINTN start = reinterpret_cast<UINTN>(ptr);
		if (start % PageSize != 0 || pageCount > (static_cast<UINTN>(-1) - start) / PageSize ||
			!InsertFreeRange(start, pageCount))
		{
			LastStatus = AllocatorStatus::InvalidParameters;
			return;
		}
		LastStatus = AllocatorStatus::Success;
	}

	VOID KernelAllocator::Free(VOID_PTR ptr)
	{
		if (ptr == nullptr)
		{
			LastStatus = AllocatorStatus::Success;
			return;
		}
		if (!IsInitialized)
		{
			LastStatus = AllocatorStatus::NotInitialized;
			return;
		}

		AllocationHeader* header = reinterpret_cast<AllocationHeader*>(static_cast<UINT8*>(ptr) - sizeof(AllocationHeader));
		if (header->Magic != AllocationMagic || header->PageCount == 0)
		{
			LastStatus = AllocatorStatus::InvalidParameters;
			return;
		}

		const UINTN pageCount = header->PageCount;
		header->Magic = 0;
		FreePage(header, pageCount);
	}
}