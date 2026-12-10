#include <System/Memory/PageAllocator.h>
#include <System/Synchronization/SpinLock.h>
#if defined(_MSC_VER) && (defined(_M_IX86) || defined(_M_X64))
#include <intrin.h>
#endif

#if defined(KERNEL_ARCH_ARM64)
extern "C" VOID VmmArm64CleanInvalidateDataCacheRange(UINT64 address, UINT64 byteCount);
extern "C" VOID VmmArm64DataMemoryBarrier();
#endif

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
#if defined(_DEBUG)
	UINTN UserPageAllocationFailureCountdown = 0;
	BOOLEAN UserPageAllocationFailureArmed = FALSE;
	UINTN PageAllocationFailureCountdown = 0;
	BOOLEAN PageAllocationFailureArmed = FALSE;
#endif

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

	VOID_PTR AllocatePagesFromFreeList(UINTN pageCount, UINT64 addressLimitExclusive, BOOLEAN enforceAddressLimit)
	{
		const UINTN allocationSize = pageCount * PageSize;
		FreePageBlock* previous = nullptr;
		FreePageBlock* block = FreeBlocks;
		while (block != nullptr)
		{
			const UINTN start = reinterpret_cast<UINTN>(block);
			const UINT64 startAddress = static_cast<UINT64>(start);
			if (block->PageCount >= pageCount && (!enforceAddressLimit ||
				(startAddress < addressLimitExclusive && allocationSize <= addressLimitExclusive - startAddress)))
			{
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
					auto* remainder = reinterpret_cast<FreePageBlock*>(start + allocationSize);
					remainder->PageCount = remainingPages;
					remainder->Next = block->Next;
					if (previous == nullptr)
						FreeBlocks = remainder;
					else
						previous->Next = remainder;
				}
				return reinterpret_cast<VOID_PTR>(start);
			}
			previous = block;
			block = block->Next;
		}
		return nullptr;
	}

}

namespace Kernel::Memory
{
	CacheMaintenanceStatus CacheMaintenance::CleanInvalidateDataCache(VOID_PTR address, UINTN byteCount)
	{
		if (byteCount == 0)
			return CacheMaintenanceStatus::Success;
		if (address == nullptr || byteCount > static_cast<UINTN>(-1) - reinterpret_cast<UINTN>(address))
			return CacheMaintenanceStatus::InvalidParameters;

#if defined(_MSC_VER) && (defined(_M_IX86) || defined(_M_X64))
		int cpuInformation[4]{};
		__cpuid(cpuInformation, 1);
		if ((cpuInformation[3] & (1 << 19)) == 0)
			return CacheMaintenanceStatus::UnsupportedArchitecture;

		const UINTN cacheLineSize = static_cast<UINTN>((cpuInformation[1] >> 8) & 0xFF) * 8;
		if (cacheLineSize == 0 || (cacheLineSize & (cacheLineSize - 1)) != 0)
			return CacheMaintenanceStatus::UnsupportedArchitecture;
		const UINTN lineMask = cacheLineSize - 1;
		const UINTN firstLine = reinterpret_cast<UINTN>(address) & ~lineMask;
		const UINTN rangeEnd = reinterpret_cast<UINTN>(address) + byteCount;
		for (UINTN line = firstLine; line < rangeEnd;)
		{
			_mm_clflush(reinterpret_cast<const VOID_PTR>(line));
			if (rangeEnd - line <= cacheLineSize)
				break;
			line += cacheLineSize;
		}
		_mm_mfence();
		return CacheMaintenanceStatus::Success;
#elif defined(KERNEL_ARCH_ARM64)
		VmmArm64CleanInvalidateDataCacheRange(
			static_cast<UINT64>(reinterpret_cast<UINTN>(address)), static_cast<UINT64>(byteCount));
		return CacheMaintenanceStatus::Success;
#else
		return CacheMaintenanceStatus::UnsupportedArchitecture;
#endif
	}

	CacheMaintenanceStatus CacheMaintenance::DataMemoryBarrier()
	{
#if defined(_MSC_VER) && (defined(_M_IX86) || defined(_M_X64))
		_mm_mfence();
		return CacheMaintenanceStatus::Success;
#elif defined(KERNEL_ARCH_ARM64)
		VmmArm64DataMemoryBarrier();
		return CacheMaintenanceStatus::Success;
#else
		return CacheMaintenanceStatus::UnsupportedArchitecture;
#endif
	}

	UserPage::UserPage(UserPage&& other) noexcept : Address(other.Address)
	{
		other.Address = nullptr;
	}

	BOOLEAN UserPage::IsValid() const
	{
		return Address != nullptr;
	}

	VOID_PTR UserPage::GetAddress() const
	{
		return Address;
	}

	UINT64 UserPage::GetPhysicalAddress() const
	{
		return static_cast<UINT64>(reinterpret_cast<UINTN>(Address));
	}

	Status UserPage::Release()
	{
		if (Address == nullptr)
			return Status::InvalidParameters;

		const Status status = PageAllocator::FreePages(Address, 1);
		if (status == Status::Success)
			Address = nullptr;
		return status;
	}

	Status DmaBuffer::Allocate(DmaBuffer& buffer, UINTN pageCount, UINT64 addressLimitExclusive)
	{
		if (buffer.Address != nullptr || buffer.PageCount != 0 || pageCount == 0 ||
			pageCount > static_cast<UINTN>(-1) / PageSize)
			return Status::InvalidParameters;

		VOID_PTR allocation = addressLimitExclusive == 0
			? PageAllocator::AllocatePagesZeroed(pageCount)
			: PageAllocator::AllocatePagesZeroedBelow(pageCount, addressLimitExclusive);
		if (allocation == nullptr)
			return PageAllocator::GetLastStatus();

		buffer.Address = allocation;
		buffer.PageCount = pageCount;
		return Status::Success;
	}

	VOID_PTR DmaBuffer::GetVirtualAddress() const
	{
		return Address;
	}

	UINT64 DmaBuffer::GetPhysicalAddress() const
	{
		return static_cast<UINT64>(reinterpret_cast<UINTN>(Address));
	}

	UINTN DmaBuffer::GetSize() const
	{
		return PageCount * PageSize;
	}

	BOOLEAN DmaBuffer::IsValid() const
	{
		return Address != nullptr && PageCount != 0;
	}

	Status DmaBuffer::PrepareForDevice(DmaDirection direction)
	{
		if (!IsValid() || IsPrepared || (direction != DmaDirection::ToDevice &&
			direction != DmaDirection::FromDevice && direction != DmaDirection::Bidirectional))
			return Status::InvalidParameters;
		if (CacheMaintenance::CleanInvalidateDataCache(Address, GetSize()) != CacheMaintenanceStatus::Success)
			return Status::CacheMaintenanceFailure;
		if (CacheMaintenance::DataMemoryBarrier() != CacheMaintenanceStatus::Success)
			return Status::CacheMaintenanceFailure;
		ActiveDirection = direction;
		IsPrepared = TRUE;
		return Status::Success;
	}

	Status DmaBuffer::CompleteDeviceAccess()
	{
		if (!IsValid() || !IsPrepared)
			return Status::InvalidParameters;
		if ((ActiveDirection == DmaDirection::FromDevice || ActiveDirection == DmaDirection::Bidirectional) &&
			CacheMaintenance::CleanInvalidateDataCache(Address, GetSize()) != CacheMaintenanceStatus::Success)
			return Status::CacheMaintenanceFailure;
		if (CacheMaintenance::DataMemoryBarrier() != CacheMaintenanceStatus::Success)
			return Status::CacheMaintenanceFailure;
		IsPrepared = FALSE;
		return Status::Success;
	}

	Status DmaBuffer::Release()
	{
		if (!IsValid() || IsPrepared)
			return Status::InvalidParameters;
		const Status status = PageAllocator::FreePages(Address, PageCount);
		if (status == Status::Success)
		{
			Address = nullptr;
			PageCount = 0;
		}
		return status;
	}

	Status PageAllocator::AllocateUserPage(UserPage& page)
	{
		Kernel::System::Synchronization::ScopedLock lock(AllocatorLock);
		if (!IsInitialized)
			return LastStatus = Status::NotInitialized;
		if (page.Address != nullptr)
			return LastStatus = Status::InvalidParameters;
#if defined(_DEBUG)
		if (UserPageAllocationFailureArmed && UserPageAllocationFailureCountdown == 0)
		{
			UserPageAllocationFailureArmed = FALSE;
			return LastStatus = Status::OutOfMemory;
		}
#endif

		VOID_PTR allocation = AllocatePagesFromFreeList(1, 0, FALSE);
		if (allocation == nullptr)
			return LastStatus = Status::OutOfMemory;
		for (UINTN index = 0; index < PageSize; ++index)
			static_cast<UINT8*>(allocation)[index] = 0;
		page.Address = allocation;
#if defined(_DEBUG)
		if (UserPageAllocationFailureArmed)
			--UserPageAllocationFailureCountdown;
#endif
		return LastStatus = Status::Success;
	}

#if defined(_DEBUG)
	Status PageAllocator::FailUserPageAllocationAfterForTesting(UINTN successfulAllocationsBeforeFailure)
	{
		Kernel::System::Synchronization::ScopedLock lock(AllocatorLock);
		if (!IsInitialized)
			return LastStatus = Status::NotInitialized;
		UserPageAllocationFailureCountdown = successfulAllocationsBeforeFailure;
		UserPageAllocationFailureArmed = TRUE;
		return LastStatus = Status::Success;
	}

	VOID PageAllocator::ClearUserPageAllocationFailureForTesting()
	{
		Kernel::System::Synchronization::ScopedLock lock(AllocatorLock);
		UserPageAllocationFailureCountdown = 0;
		UserPageAllocationFailureArmed = FALSE;
	}

	Status PageAllocator::FailPageAllocationAfterForTesting(UINTN successfulAllocationsBeforeFailure)
	{
		Kernel::System::Synchronization::ScopedLock lock(AllocatorLock);
		if (!IsInitialized)
			return LastStatus = Status::NotInitialized;
		PageAllocationFailureCountdown = successfulAllocationsBeforeFailure;
		PageAllocationFailureArmed = TRUE;
		return LastStatus = Status::Success;
	}

	VOID PageAllocator::ClearPageAllocationFailureForTesting()
	{
		Kernel::System::Synchronization::ScopedLock lock(AllocatorLock);
		PageAllocationFailureCountdown = 0;
		PageAllocationFailureArmed = FALSE;
	}
#endif

	Status PageAllocator::Initialize(const Kernel::System::Boot::BootInformation* bootInformation)
	{
		if (IsInitialized)
			return LastStatus = Status::AlreadyInitialized;
		if (!MyOS::BootProtocol::IsValidBootInformation(bootInformation))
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
#if defined(_DEBUG)
		if (PageAllocationFailureArmed && PageAllocationFailureCountdown == 0)
		{
			PageAllocationFailureArmed = FALSE;
			return LastStatus = Status::OutOfMemory, nullptr;
		}
#endif
		VOID_PTR allocation = AllocatePagesFromFreeList(pageCount, 0, FALSE);
		LastStatus = allocation == nullptr ? Status::OutOfMemory : Status::Success;
#if defined(_DEBUG)
		if (allocation != nullptr && PageAllocationFailureArmed)
			--PageAllocationFailureCountdown;
#endif
		return allocation;
	}

	VOID_PTR PageAllocator::AllocatePagesBelow(UINTN pageCount, UINT64 addressLimitExclusive)
	{
		Kernel::System::Synchronization::ScopedLock lock(AllocatorLock);
		if (!IsInitialized)
			return LastStatus = Status::NotInitialized, nullptr;
		if (pageCount == 0 || pageCount > static_cast<UINTN>(-1) / PageSize || addressLimitExclusive == 0)
			return LastStatus = Status::InvalidParameters, nullptr;
		VOID_PTR allocation = AllocatePagesFromFreeList(pageCount, addressLimitExclusive, TRUE);
		LastStatus = allocation == nullptr ? Status::OutOfMemory : Status::Success;
		return allocation;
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

	VOID_PTR PageAllocator::AllocatePagesZeroedBelow(UINTN pageCount, UINT64 addressLimitExclusive)
	{
		if (pageCount == 0 || pageCount > static_cast<UINTN>(-1) / PageSize || addressLimitExclusive == 0)
		{
			Kernel::System::Synchronization::ScopedLock lock(AllocatorLock);
			return LastStatus = Status::InvalidParameters, nullptr;
		}
		VOID_PTR allocation = AllocatePagesBelow(pageCount, addressLimitExclusive);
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
