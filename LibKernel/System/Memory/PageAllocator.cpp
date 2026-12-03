#include <System/Memory/PageAllocator.h>
#include <System/Synchronization/SpinLock.h>

namespace
{
	constexpr UINTN PageSize = 4096;

	struct FreePageBlock
	{
		FreePageBlock* Next;
		UINTN PageCount;
	};

	FreePageBlock* FreeBlocks = nullptr;
	Kernel::System::Synchronization::SpinLock AllocatorLock;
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

}

namespace Kernel::Memory
{
	Status PageAllocator::Initialize(const Kernel::System::Boot::BootInformation* bootInformation)
	{
		if (IsInitialized)
			return LastStatus = Status::AlreadyInitialized;
		if (!MyOS::BootProtocol::IsValidHeader(bootInformation))
			return LastStatus = Status::InvalidBootInformation;

		const UINTN maximumAddress = static_cast<UINTN>(-1);
		if (bootInformation->MemoryRegionCount > maximumAddress ||
			bootInformation->MemoryMapAddress > maximumAddress ||
			bootInformation->MemoryMapSize > maximumAddress - static_cast<UINTN>(bootInformation->MemoryMapAddress) ||
			bootInformation->ReservedRangeCount > maximumAddress / sizeof(Kernel::System::Boot::ReservedRange) ||
			(bootInformation->ReservedRangeCount != 0 &&
				(bootInformation->ReservedRangesAddress > maximumAddress ||
					bootInformation->ReservedRangeCount * sizeof(Kernel::System::Boot::ReservedRange) >
					maximumAddress - static_cast<UINTN>(bootInformation->ReservedRangesAddress))))
			return LastStatus = Status::InvalidBootInformation;

		const UINTN regionCount = static_cast<UINTN>(bootInformation->MemoryRegionCount);
		const auto* regions = reinterpret_cast<const Kernel::System::Boot::MemoryRegion*>(
			static_cast<UINTN>(bootInformation->MemoryMapAddress));
		const UINTN reservedRangeCount = static_cast<UINTN>(bootInformation->ReservedRangeCount);
		const auto* reservedRanges = reservedRangeCount == 0 ? nullptr :
			reinterpret_cast<const Kernel::System::Boot::ReservedRange*>(static_cast<UINTN>(bootInformation->ReservedRangesAddress));

		for (UINTN index = 0; index < reservedRangeCount; ++index)
		{
			const auto& range = reservedRanges[index];
			if (range.Size == 0 || range.BaseAddress > static_cast<UINT64>(maximumAddress) ||
				range.Size > static_cast<UINT64>(maximumAddress) - range.BaseAddress)
				return LastStatus = Status::InvalidBootInformation;
		}

		for (UINTN index = 0; index < regionCount; ++index)
		{
			const auto& region = regions[index];
			if (region.Type != Kernel::System::Boot::MemoryRegionType::Usable || region.PageCount == 0)
				continue;
			if (region.BaseAddress > maximumAddress || region.PageCount > maximumAddress)
				return LastStatus = Status::InvalidBootInformation;
			const UINTN start = static_cast<UINTN>(region.BaseAddress);
			const UINTN pageCount = static_cast<UINTN>(region.PageCount);
			if (start % PageSize != 0 || pageCount > (maximumAddress - start) / PageSize)
				return LastStatus = Status::InvalidBootInformation;
		}

		FreeBlocks = nullptr;
		for (UINTN index = 0; index < regionCount; ++index)
		{
			const auto& region = regions[index];
			if (region.Type != Kernel::System::Boot::MemoryRegionType::Usable || region.PageCount == 0)
				continue;

			UINTN start = static_cast<UINTN>(region.BaseAddress);
			const UINTN end = start + static_cast<UINTN>(region.PageCount) * PageSize;
			if (start == 0)
			{
				start += PageSize;
				if (start >= end)
					continue;
			}
			UINTN cursor = start;
			while (cursor < end)
			{
				UINTN nextReservedStart = end;
				UINTN coveringReservedEnd = cursor;
				for (UINTN rangeIndex = 0; rangeIndex < reservedRangeCount; ++rangeIndex)
				{
					const auto& range = reservedRanges[rangeIndex];
					const UINTN rangeStart = static_cast<UINTN>(range.BaseAddress) & ~(PageSize - 1);
					const UINTN unroundedRangeEnd = static_cast<UINTN>(range.BaseAddress + range.Size);
					const UINTN rangeEnd = unroundedRangeEnd > maximumAddress - (PageSize - 1)
						? maximumAddress
						: (unroundedRangeEnd + PageSize - 1) & ~(PageSize - 1);
					if (rangeStart <= cursor && rangeEnd > cursor)
					{
						if (rangeEnd > coveringReservedEnd)
							coveringReservedEnd = rangeEnd;
					}
					else if (rangeStart > cursor && rangeStart < nextReservedStart)
					{
						nextReservedStart = rangeStart;
					}
				}

				if (coveringReservedEnd > cursor)
				{
					cursor = coveringReservedEnd < end ? coveringReservedEnd : end;
					continue;
				}

				const UINTN freeEnd = nextReservedStart < end ? nextReservedStart : end;
				if (freeEnd <= cursor || !InsertFreeRange(cursor, (freeEnd - cursor) / PageSize))
				{
					FreeBlocks = nullptr;
					return LastStatus = Status::InvalidBootInformation;
				}
				cursor = freeEnd;
			}
		}

		if (FreeBlocks == nullptr)
			return LastStatus = Status::OutOfMemory;

		IsInitialized = TRUE;
		return LastStatus = Status::Success;
	}

	VOID_PTR PageAllocator::AllocatePages(UINTN pageCount)
	{
		Kernel::System::Synchronization::ScopedLock lock(AllocatorLock);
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
		{
			Kernel::System::Synchronization::ScopedLock lock(AllocatorLock);
			return LastStatus = Status::InvalidParameters, nullptr;
		}
		VOID_PTR allocation = AllocatePages(pageCount);
		if (allocation != nullptr)
		{
			auto* bytes = static_cast<UINT8*>(allocation);
			for (UINTN index = 0; index < pageCount * PageSize; ++index)
				bytes[index] = 0;
		}
		return allocation;
	}

	Status PageAllocator::FreePages(VOID_PTR address, UINTN pageCount)
	{
		Kernel::System::Synchronization::ScopedLock lock(AllocatorLock);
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

	Status PageAllocator::GetLastStatus()
	{
		Kernel::System::Synchronization::ScopedLock lock(AllocatorLock);
		return LastStatus;
	}
}
