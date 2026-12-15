#include <System/Memory/VirtualMemoryManager.h>
#include <System/Memory/KernelHeapAllocator.h>
#include <System/Memory/PageAllocator.h>
#include <System/Synchronization/SpinLock.h>

#if defined(KERNEL_ARCH_X64)
#include <intrin.h>
#endif

namespace
{
#if defined(KERNEL_ARCH_X64)
	using Kernel::Memory::PagePermissions;
	using Kernel::Memory::VirtualMemoryStatus;

	constexpr UINT64 PageSize = Kernel::Memory::VirtualMemoryPageSize;
	constexpr UINT64 PageOffsetMask = PageSize - 1;
	constexpr UINT64 Pml4IndexMask = 0x1FF;
	constexpr UINT64 EntriesPerTable = 512;
	constexpr UINT64 PageTablePresent = 1ull << 0;
	constexpr UINT64 PageTableWritable = 1ull << 1;
	constexpr UINT64 PageTableUser = 1ull << 2;
	constexpr UINT64 PageTableWriteThrough = 1ull << 3;
	constexpr UINT64 PageTableCacheDisable = 1ull << 4;
	constexpr UINT64 PageTableOwnedUserPage = 1ull << 9;
	constexpr UINT64 PageTableLarge = 1ull << 7;
	constexpr UINT64 PageTablePat4K = 1ull << 7;
	constexpr UINT64 PageTableNoExecute = 1ull << 63;
	constexpr UINT64 Cr4FiveLevelPaging = 1ull << 12;
	constexpr UINT64 Cr4ProcessContextIdentifiers = 1ull << 17;
	constexpr UINT64 Cr4PhysicalAddressExtension = 1ull << 5;
	constexpr UINT64 Cr4PageGlobalEnable = 1ull << 7;
	constexpr UINT64 Cr0PagingEnable = 1ull << 31;
	constexpr UINT64 EferLongModeActive = 1ull << 10;
	constexpr UINT64 EferNoExecuteEnable = 1ull << 11;
	constexpr UINT64 CpuidNoExecute = 1u << 20;
	constexpr UINT64 CpuidPageAttributeTable = 1u << 16;
	constexpr UINT64 MinimumPhysicalAddressBits = 32;
	constexpr UINT64 MaximumPhysicalAddressBits = 52;
	constexpr UINT64 Pml4EntrySpan = 1ull << 39;
	constexpr UINT64 KernelHighHalfBase = 0xFFFF800000000000ull;
	constexpr UINTN KernelPml4IndexStart = 256;
	constexpr UINTN Pml4IndexCount = 512;
	constexpr UINTN KernelRangeSlotCount = 256;
	constexpr UINTN KernelRangeSlotPageCount = 1024;
	constexpr UINTN KernelRangeMaximumPageCount = KernelRangeSlotPageCount - 2;
	constexpr UINTN KernelRangeMappedBitmapWordCount = KernelRangeSlotPageCount / 64;
	constexpr UINT64 KernelRangeArenaSize =
		static_cast<UINT64>(KernelRangeSlotCount) * KernelRangeSlotPageCount * PageSize;
	static_assert(KernelRangeArenaSize <= Pml4EntrySpan);

	struct KernelRangeSlot
	{
		UINT64 MappedPages[KernelRangeMappedBitmapWordCount]{};
		UINTN UsablePageCount = 0;
		UINT32 Generation = 0;
		BOOLEAN InUse = FALSE;
	};

	Kernel::System::Synchronization::SpinLock VirtualMemoryLock;
	KernelRangeSlot KernelRangeSlots[KernelRangeSlotCount]{};
	UINTN KernelRangePml4Index = 0;
	UINT64 KernelRangeArenaBase = 0;
	UINT64 KernelRootPhysicalAddress = 0;
	UINT64 PhysicalAddressMask = 0;
	UINT8 UncacheableMemoryTypeIndex = 0;
	BOOLEAN HasUncacheableMemoryType = FALSE;
	UINT8 UserPml4Index = 0;
	UINT64 NextAddressSpaceGeneration = 1;
	BOOLEAN IsInitialized = FALSE;

	UINT64* GetPageTable(UINT64 physicalAddress)
	{
		return reinterpret_cast<UINT64*>(static_cast<UINTN>(physicalAddress & PhysicalAddressMask));
	}

	UINT64* AllocatePageTable();
	BOOLEAN ReleaseNewChildTable(UINT64& parentEntry, BOOLEAN wasCreated);

	UINT64* GetOrCreateKernelChildTable(UINT64& parentEntry, BOOLEAN& created,
		VirtualMemoryStatus* status)
	{
		created = FALSE;
		if ((parentEntry & PageTablePresent) == 0)
		{
			UINT64* child = AllocatePageTable();
			if (child == nullptr)
			{
				*status = VirtualMemoryStatus::OutOfMemory;
				return nullptr;
			}
			parentEntry = static_cast<UINT64>(reinterpret_cast<UINTN>(child)) |
				PageTablePresent | PageTableWritable;
			created = TRUE;
		}
		else
		{
			if ((parentEntry & (PageTableLarge | PageTableUser)) != 0)
			{
				*status = VirtualMemoryStatus::InvalidParameters;
				return nullptr;
			}
			parentEntry |= PageTableWritable;
		}
		*status = VirtualMemoryStatus::Success;
		return GetPageTable(parentEntry);
	}

	UINT64* GetKernelPageTableEntry(UINT64 virtualAddress, BOOLEAN create,
		VirtualMemoryStatus* status)
	{
		const UINTN pml4Index = static_cast<UINTN>((virtualAddress >> 39) & Pml4IndexMask);
		if (pml4Index != KernelRangePml4Index || KernelRangePml4Index < KernelPml4IndexStart)
		{
			*status = VirtualMemoryStatus::AddressOutOfRange;
			return nullptr;
		}

		auto* pml4 = GetPageTable(KernelRootPhysicalAddress);
		const UINTN pdptIndex = static_cast<UINTN>((virtualAddress >> 30) & Pml4IndexMask);
		const UINTN pdIndex = static_cast<UINTN>((virtualAddress >> 21) & Pml4IndexMask);
		const UINTN ptIndex = static_cast<UINTN>((virtualAddress >> 12) & Pml4IndexMask);

		if ((pml4[pml4Index] & (PageTablePresent | PageTableUser | PageTableLarge)) != PageTablePresent)
		{
			*status = VirtualMemoryStatus::InvalidBootInformation;
			return nullptr;
		}
		auto* pdpt = GetPageTable(pml4[pml4Index]);

		VirtualMemoryStatus childStatus = VirtualMemoryStatus::Success;
		BOOLEAN createdPd = FALSE;
		UINT64* pd = create ? GetOrCreateKernelChildTable(pdpt[pdptIndex], createdPd, &childStatus) :
			((pdpt[pdptIndex] & (PageTablePresent | PageTableUser | PageTableLarge)) == PageTablePresent
				? GetPageTable(pdpt[pdptIndex]) : nullptr);
		if (pd == nullptr)
		{
			*status = create ? childStatus : VirtualMemoryStatus::AddressNotMapped;
			return nullptr;
		}

		BOOLEAN createdPt = FALSE;
		UINT64* pt = create ? GetOrCreateKernelChildTable(pd[pdIndex], createdPt, &childStatus) :
			((pd[pdIndex] & (PageTablePresent | PageTableUser | PageTableLarge)) == PageTablePresent
				? GetPageTable(pd[pdIndex]) : nullptr);
		if (pt == nullptr)
		{
			const BOOLEAN releasedPd = ReleaseNewChildTable(pdpt[pdptIndex], createdPd);
			*status = releasedPd
				? (create ? childStatus : VirtualMemoryStatus::AddressNotMapped)
				: VirtualMemoryStatus::AllocatorFailure;
			return nullptr;
		}

		*status = VirtualMemoryStatus::Success;
		return &pt[ptIndex];
	}

	BOOLEAN IsKernelAddressMapped(UINT64 virtualAddress)
	{
		const auto* pml4 = GetPageTable(KernelRootPhysicalAddress);
		const UINTN pml4Index = static_cast<UINTN>((virtualAddress >> 39) & Pml4IndexMask);
		if (pml4Index != KernelRangePml4Index)
			return TRUE;
		const UINT64 pml4Entry = pml4[pml4Index];
		if ((pml4Entry & PageTablePresent) == 0)
			return FALSE;
		if ((pml4Entry & (PageTableUser | PageTableLarge)) != 0)
			return TRUE;

		const auto* pdpt = GetPageTable(pml4Entry);
		const UINT64 pdptEntry = pdpt[(virtualAddress >> 30) & Pml4IndexMask];
		if ((pdptEntry & PageTablePresent) == 0)
			return FALSE;
		if ((pdptEntry & PageTableLarge) != 0 || (pdptEntry & PageTableUser) != 0)
			return TRUE;

		const auto* pd = GetPageTable(pdptEntry);
		const UINT64 pdEntry = pd[(virtualAddress >> 21) & Pml4IndexMask];
		if ((pdEntry & PageTablePresent) == 0)
			return FALSE;
		if ((pdEntry & PageTableLarge) != 0 || (pdEntry & PageTableUser) != 0)
			return TRUE;

		const auto* pt = GetPageTable(pdEntry);
		return (pt[(virtualAddress >> 12) & Pml4IndexMask] & PageTablePresent) != 0;
	}

	UINT64* AllocatePageTable()
	{
		auto* page = static_cast<UINT64*>(Kernel::Memory::PageAllocator::AllocatePagesZeroed(1));
		if (page == nullptr)
			return nullptr;

		const UINT64 physicalAddress = static_cast<UINT64>(reinterpret_cast<UINTN>(page));
		if ((physicalAddress & PageOffsetMask) != 0 || (physicalAddress & ~PhysicalAddressMask) != 0)
		{
			Kernel::Memory::PageAllocator::FreePages(page, 1);
			return nullptr;
		}
		return page;
	}

	VirtualMemoryStatus FreePageTable(UINT64 physicalAddress)
	{
		return Kernel::Memory::PageAllocator::FreePages(
			reinterpret_cast<VOID_PTR>(static_cast<UINTN>(physicalAddress & PhysicalAddressMask)), 1) ==
			Kernel::Memory::Status::Success
			? VirtualMemoryStatus::Success
			: VirtualMemoryStatus::AllocatorFailure;
	}

	VirtualMemoryStatus ReleaseEmptyChildTable(UINT64& parentEntry, UINT64 virtualAddress, BOOLEAN invalidate)
	{
		if ((parentEntry & PageTablePresent) == 0 || (parentEntry & PageTableLarge) != 0)
			return VirtualMemoryStatus::Success;

		const UINT64 childEntry = parentEntry;
		const auto* childTable = GetPageTable(childEntry);
		for (UINTN index = 0; index < EntriesPerTable; ++index)
		{
			if (childTable[index] != 0)
				return VirtualMemoryStatus::Success;
		}

		parentEntry = 0;
		if (invalidate)
			__invlpg(reinterpret_cast<VOID_PTR>(static_cast<UINTN>(virtualAddress)));
		const VirtualMemoryStatus freeStatus = FreePageTable(childEntry);
		if (freeStatus != VirtualMemoryStatus::Success)
		{
			parentEntry = childEntry;
			if (invalidate)
				__invlpg(reinterpret_cast<VOID_PTR>(static_cast<UINTN>(virtualAddress)));
		}
		return freeStatus;
	}

	UINT64* GetOrCreateChildTable(UINT64& parentEntry, BOOLEAN& created, VirtualMemoryStatus* status)
	{
		created = FALSE;
		if ((parentEntry & PageTablePresent) == 0)
		{
			UINT64* child = AllocatePageTable();
			if (child == nullptr)
			{
				*status = VirtualMemoryStatus::OutOfMemory;
				return nullptr;
			}
			parentEntry = static_cast<UINT64>(reinterpret_cast<UINTN>(child)) |
				PageTablePresent | PageTableWritable | PageTableUser;
			created = TRUE;
		}
		else
		{
			if ((parentEntry & PageTableLarge) != 0)
			{
				*status = VirtualMemoryStatus::InvalidParameters;
				return nullptr;
			}
			parentEntry |= PageTableWritable | PageTableUser;
		}
		*status = VirtualMemoryStatus::Success;
		return GetPageTable(parentEntry);
	}

	BOOLEAN ReleaseNewChildTable(UINT64& parentEntry, BOOLEAN wasCreated)
	{
		if (!wasCreated)
			return TRUE;
		const UINT64 physicalAddress = parentEntry & PhysicalAddressMask;
		parentEntry = 0;
		return FreePageTable(physicalAddress) == VirtualMemoryStatus::Success;
	}

	VirtualMemoryStatus FreeUserPageTableBranch(UINT64& rootEntry)
	{
		if ((rootEntry & PageTablePresent) == 0)
			return VirtualMemoryStatus::Success;

		auto* pdpt = GetPageTable(rootEntry);
		for (UINTN pdptIndex = 0; pdptIndex < EntriesPerTable; ++pdptIndex)
		{
			UINT64& pdptEntry = pdpt[pdptIndex];
			if ((pdptEntry & PageTablePresent) == 0)
				continue;
			if ((pdptEntry & PageTableLarge) != 0)
				return VirtualMemoryStatus::InvalidParameters;

			auto* pd = GetPageTable(pdptEntry);
			for (UINTN pdIndex = 0; pdIndex < EntriesPerTable; ++pdIndex)
			{
				UINT64& pdEntry = pd[pdIndex];
				if ((pdEntry & PageTablePresent) == 0)
					continue;
				if ((pdEntry & PageTableLarge) != 0)
					return VirtualMemoryStatus::InvalidParameters;

				auto* pageTable = GetPageTable(pdEntry);
				for (UINTN pageIndex = 0; pageIndex < EntriesPerTable; ++pageIndex)
				{
					UINT64& pageEntry = pageTable[pageIndex];
					if ((pageEntry & PageTablePresent) == 0)
						continue;
					if ((pageEntry & PageTableOwnedUserPage) == 0)
						return VirtualMemoryStatus::InvalidParameters;
					const auto freeStatus = Kernel::Memory::PageAllocator::FreePages(
						reinterpret_cast<VOID_PTR>(static_cast<UINTN>(pageEntry & PhysicalAddressMask)), 1);
					if (freeStatus != Kernel::Memory::Status::Success)
						return VirtualMemoryStatus::AllocatorFailure;
					pageEntry = 0;
				}

				const VirtualMemoryStatus pageStatus = FreePageTable(pdEntry);
				if (pageStatus != VirtualMemoryStatus::Success)
					return pageStatus;
				pdEntry = 0;
			}

			const VirtualMemoryStatus directoryStatus = FreePageTable(pdptEntry);
			if (directoryStatus != VirtualMemoryStatus::Success)
				return directoryStatus;
			pdptEntry = 0;
		}

		const VirtualMemoryStatus rootStatus = FreePageTable(rootEntry);
		if (rootStatus != VirtualMemoryStatus::Success)
			return rootStatus;
		rootEntry = 0;
		return VirtualMemoryStatus::Success;
	}

	UINT64 GetCurrentRoot()
	{
		return __readcr3() & PhysicalAddressMask;
	}

	void FlushGlobalTranslationsAndSwitch(UINT64 rootPhysicalAddress)
	{
		const UINT64 cr4 = __readcr4();
		if ((cr4 & Cr4PageGlobalEnable) != 0)
		{
			__writecr4(cr4 & ~Cr4PageGlobalEnable);
			__writecr3(rootPhysicalAddress);
			__writecr4(cr4);
		}
		else
		{
			__writecr3(rootPhysicalAddress);
		}
	}

#endif
}

#if !defined(KERNEL_ARCH_ARM64)
namespace Kernel::Memory
{
#if defined(KERNEL_ARCH_X64)
	static KernelStackStatus MapKernelStackStatus(VirtualMemoryStatus status)
	{
		switch (status)
		{
		case VirtualMemoryStatus::UnsupportedArchitecture: return KernelStackStatus::UnsupportedArchitecture;
		case VirtualMemoryStatus::NotInitialized: return KernelStackStatus::NotInitialized;
		case VirtualMemoryStatus::OutOfMemory: return KernelStackStatus::OutOfMemory;
		case VirtualMemoryStatus::InvalidParameters: return KernelStackStatus::InvalidParameters;
		default: return KernelStackStatus::MappingFailure;
		}
	}
#endif

#if defined(KERNEL_ARCH_X64)
	static VirtualMemoryStatus ReleaseClonedPageTableTree(UINT64 tablePhysicalAddress, UINTN level, UINT64 clonedRootPhysicalAddress);
	static VirtualMemoryStatus ClonePageTableTree(UINT64 sourcePhysicalAddress, UINTN level, UINT64 sourceRootPhysicalAddress, UINT64 clonedRootPhysicalAddress, UINT64* clonedPhysicalAddress);
#endif

	UINT64 AddressSpace::GetUserAddressBase() const
	{
		return UserAddressBase;
	}

	UINT64 AddressSpace::GetUserAddressSize() const
	{
		return UserAddressSize;
	}

	BOOLEAN AddressSpace::IsInitialized() const
	{
		return IsValid;
	}

	KernelVirtualRange::KernelVirtualRange(KernelVirtualRange&& other) noexcept
		: ReservedBaseAddress(other.ReservedBaseAddress), UsablePageCount(other.UsablePageCount),
		SlotIndex(other.SlotIndex), Generation(other.Generation), Valid(other.Valid)
	{
		other.ReservedBaseAddress = 0;
		other.UsablePageCount = 0;
		other.SlotIndex = 0;
		other.Generation = 0;
		other.Valid = FALSE;
	}

	UINT64 KernelVirtualRange::GetReservedBaseAddress() const
	{
		return Valid ? ReservedBaseAddress : 0;
	}

	UINT64 KernelVirtualRange::GetUsableBaseAddress() const
	{
		return Valid ? ReservedBaseAddress + VirtualMemoryPageSize : 0;
	}

	UINT64 KernelVirtualRange::GetUpperGuardAddress() const
	{
		return Valid ? ReservedBaseAddress + (UsablePageCount + 1) * VirtualMemoryPageSize : 0;
	}

	UINTN KernelVirtualRange::GetUsablePageCount() const
	{
		return Valid ? UsablePageCount : 0;
	}

	BOOLEAN KernelVirtualRange::IsValid() const
	{
		return Valid;
	}

	KernelStackStatus KernelStack::Allocate(UINTN sizeBytes, UINTN alignmentBytes)
	{
		if (sizeBytes == 0 || alignmentBytes < 16 ||
			(alignmentBytes & (alignmentBytes - 1)) != 0 || alignmentBytes > VirtualMemoryPageSize)
			return KernelStackStatus::InvalidParameters;
		if (VirtualRange.IsValid() || PhysicalPages != nullptr || PageCount != 0 || MappedPageCount != 0 ||
			ExecutionContextReferenceCount != 0)
			return KernelStackStatus::AlreadyAllocated;
#if !defined(KERNEL_ARCH_X64)
		return KernelStackStatus::UnsupportedArchitecture;
#else
		if (!IsInitialized)
			return KernelStackStatus::NotInitialized;
		if (sizeBytes > static_cast<UINTN>(-1) - (VirtualMemoryPageSize - 1))
			return KernelStackStatus::InvalidParameters;

		const UINTN pageCount = (sizeBytes + VirtualMemoryPageSize - 1) / VirtualMemoryPageSize;
		if (pageCount > KernelRangeMaximumPageCount || pageCount > static_cast<UINTN>(-1) / sizeof(UINT64))
			return KernelStackStatus::InvalidParameters;
		PhysicalPages = static_cast<UINT64*>(KernelHeapAllocator::AllocateZeroed(pageCount * sizeof(UINT64)));
		if (PhysicalPages == nullptr)
			return KernelHeapAllocator::GetLastStatus() == Status::NotInitialized
				? KernelStackStatus::NotInitialized : KernelStackStatus::OutOfMemory;
		PageCount = pageCount;
		RequestedSize = sizeBytes;
		Alignment = alignmentBytes;

		const VirtualMemoryStatus reserveStatus =
			VirtualMemoryManager::ReserveKernelVirtualRange(PageCount, VirtualRange);
		if (reserveStatus != VirtualMemoryStatus::Success)
		{
			const KernelStackStatus releaseStatus = Release();
			return releaseStatus == KernelStackStatus::Success
				? MapKernelStackStatus(reserveStatus) : releaseStatus;
		}

		for (UINTN pageIndex = 0; pageIndex < PageCount; ++pageIndex)
		{
			VOID_PTR physicalPage = PageAllocator::AllocatePagesZeroed(1);
			if (physicalPage == nullptr)
			{
				const KernelStackStatus allocationStatus = PageAllocator::GetLastStatus() == Status::NotInitialized
					? KernelStackStatus::NotInitialized : KernelStackStatus::OutOfMemory;
				const KernelStackStatus releaseStatus = Release();
				return releaseStatus == KernelStackStatus::Success ? allocationStatus : releaseStatus;
			}

			PhysicalPages[pageIndex] = static_cast<UINT64>(reinterpret_cast<UINTN>(physicalPage));
			const VirtualMemoryStatus mapStatus = VirtualMemoryManager::MapKernelPage(VirtualRange, pageIndex,
				PhysicalPages[pageIndex], PagePermissions::Writable);
			if (mapStatus != VirtualMemoryStatus::Success)
			{
				const KernelStackStatus translatedStatus = MapKernelStackStatus(mapStatus);
				const KernelStackStatus releaseStatus = Release();
				return releaseStatus == KernelStackStatus::Success ? translatedStatus : releaseStatus;
			}
			++MappedPageCount;
		}
		return KernelStackStatus::Success;
#endif
	}

	KernelStackStatus KernelStack::Release()
	{
		if (ExecutionContextReferenceCount != 0)
			return KernelStackStatus::ExecutionContextActive;
		BOOLEAN pageTableCleanupFailed = FALSE;
		while (MappedPageCount != 0)
		{
			const UINTN pageIndex = MappedPageCount - 1;
			const VirtualMemoryStatus unmapStatus = VirtualMemoryManager::UnmapKernelPage(VirtualRange, pageIndex);
			if (unmapStatus != VirtualMemoryStatus::Success)
			{
				UINT64 physicalAddress = 0;
				const UINT64 virtualAddress = GetUsableBaseAddress() + pageIndex * VirtualMemoryPageSize;
				if (VirtualMemoryManager::TranslateKernelAddress(virtualAddress, &physicalAddress) !=
					VirtualMemoryStatus::AddressNotMapped)
					return KernelStackStatus::MappingFailure;
				pageTableCleanupFailed = TRUE;
			}
			--MappedPageCount;
		}
		while (PageCount != 0)
		{
			const UINTN pageIndex = PageCount - 1;
			if (PhysicalPages[pageIndex] != 0 && PageAllocator::FreePages(
				reinterpret_cast<VOID_PTR>(static_cast<UINTN>(PhysicalPages[pageIndex])), 1) != Status::Success)
				return KernelStackStatus::AllocatorFailure;
			PhysicalPages[pageIndex] = 0;
			--PageCount;
		}
		if (VirtualRange.IsValid() &&
			VirtualMemoryManager::ReleaseKernelVirtualRange(VirtualRange) != VirtualMemoryStatus::Success)
			return KernelStackStatus::MappingFailure;
		if (PhysicalPages != nullptr)
		{
			if (KernelHeapAllocator::Free(PhysicalPages) != Status::Success)
				return KernelStackStatus::AllocatorFailure;
			PhysicalPages = nullptr;
		}
		RequestedSize = 0;
		Alignment = 0;
		return pageTableCleanupFailed ? KernelStackStatus::MappingFailure : KernelStackStatus::Success;
	}

	KernelStackStatus KernelStack::RetainForExecutionContext()
	{
		if (!IsAllocated() || ExecutionContextReferenceCount == static_cast<UINTN>(-1))
			return KernelStackStatus::InvalidParameters;
		++ExecutionContextReferenceCount;
		return KernelStackStatus::Success;
	}

	KernelStackStatus KernelStack::ReleaseExecutionContextReference()
	{
		if (ExecutionContextReferenceCount == 0)
			return KernelStackStatus::InvalidParameters;
		--ExecutionContextReferenceCount;
		return KernelStackStatus::Success;
	}

	UINT64 KernelStack::GetLowerGuardAddress() const { return VirtualRange.GetReservedBaseAddress(); }
	UINT64 KernelStack::GetUsableBaseAddress() const { return VirtualRange.GetUsableBaseAddress(); }
	UINT64 KernelStack::GetTopAddress() const
	{
		return VirtualRange.IsValid() ? VirtualRange.GetUsableBaseAddress() +
			static_cast<UINT64>(VirtualRange.GetUsablePageCount()) * VirtualMemoryPageSize : 0;
	}
	UINT64 KernelStack::GetUpperGuardAddress() const { return VirtualRange.GetUpperGuardAddress(); }
	UINTN KernelStack::GetRequestedSize() const { return RequestedSize; }
	UINTN KernelStack::GetMappedSize() const { return PageCount * VirtualMemoryPageSize; }
	UINTN KernelStack::GetAlignment() const { return Alignment; }
	UINTN KernelStack::GetExecutionContextReferenceCount() const { return ExecutionContextReferenceCount; }
	BOOLEAN KernelStack::IsAllocated() const
	{
		return VirtualRange.IsValid() && PhysicalPages != nullptr && PageCount != 0 && MappedPageCount == PageCount;
	}
	BOOLEAN KernelStack::HasResources() const
	{
		return VirtualRange.IsValid() || PhysicalPages != nullptr || PageCount != 0 || MappedPageCount != 0;
	}

	BOOLEAN VirtualMemoryManager::IsValidKernelVirtualRange(const KernelVirtualRange& range)
	{
#if defined(KERNEL_ARCH_X64)
		if (!range.Valid || range.SlotIndex >= KernelRangeSlotCount)
			return FALSE;
		const KernelRangeSlot& slot = KernelRangeSlots[range.SlotIndex];
		const UINT64 expectedBase = KernelRangeArenaBase +
			static_cast<UINT64>(range.SlotIndex) * KernelRangeSlotPageCount * PageSize;
		return slot.InUse && slot.Generation == range.Generation &&
			slot.UsablePageCount == range.UsablePageCount && range.ReservedBaseAddress == expectedBase;
#else
		(void)range;
		return FALSE;
#endif
	}

	UINT64* VirtualMemoryManager::GetUserPageTable(const AddressSpace& addressSpace, UINT64 virtualAddress,
		BOOLEAN create, VirtualMemoryStatus* status)
	{
#if defined(KERNEL_ARCH_X64)
		auto* pml4 = GetPageTable(addressSpace.PageTableRoot);
		const UINTN pml4Index = static_cast<UINTN>((virtualAddress >> 39) & Pml4IndexMask);
		const UINTN pdptIndex = static_cast<UINTN>((virtualAddress >> 30) & Pml4IndexMask);
		const UINTN pdIndex = static_cast<UINTN>((virtualAddress >> 21) & Pml4IndexMask);
		const UINTN ptIndex = static_cast<UINTN>((virtualAddress >> 12) & Pml4IndexMask);

		BOOLEAN createdPdpt = FALSE;
		VirtualMemoryStatus childStatus = VirtualMemoryStatus::Success;
		UINT64* pdpt = create ? GetOrCreateChildTable(pml4[pml4Index], createdPdpt, &childStatus) :
			((pml4[pml4Index] & PageTablePresent) != 0 && (pml4[pml4Index] & PageTableUser) != 0
				? GetPageTable(pml4[pml4Index]) : nullptr);
		if (pdpt == nullptr)
		{
			*status = create ? childStatus : VirtualMemoryStatus::AddressNotMapped;
			return nullptr;
		}

		BOOLEAN createdPd = FALSE;
		UINT64* pd = create ? GetOrCreateChildTable(pdpt[pdptIndex], createdPd, &childStatus) :
			((pdpt[pdptIndex] & PageTablePresent) != 0 && (pdpt[pdptIndex] & PageTableLarge) == 0 &&
				(pdpt[pdptIndex] & PageTableUser) != 0 ? GetPageTable(pdpt[pdptIndex]) : nullptr);
		if (pd == nullptr)
		{
			if (!ReleaseNewChildTable(pml4[pml4Index], createdPdpt))
				*status = VirtualMemoryStatus::AllocatorFailure;
			else
				*status = create ? childStatus : VirtualMemoryStatus::AddressNotMapped;
			return nullptr;
		}

		BOOLEAN createdPt = FALSE;
		UINT64* pt = create ? GetOrCreateChildTable(pd[pdIndex], createdPt, &childStatus) :
			((pd[pdIndex] & PageTablePresent) != 0 && (pd[pdIndex] & PageTableLarge) == 0 &&
				(pd[pdIndex] & PageTableUser) != 0 ? GetPageTable(pd[pdIndex]) : nullptr);
		if (pt == nullptr)
		{
			const BOOLEAN releasedPd = ReleaseNewChildTable(pdpt[pdptIndex], createdPd);
			const BOOLEAN releasedPdpt = ReleaseNewChildTable(pml4[pml4Index], createdPdpt);
			*status = releasedPd && releasedPdpt
				? (create ? childStatus : VirtualMemoryStatus::AddressNotMapped)
				: VirtualMemoryStatus::AllocatorFailure;
			return nullptr;
		}

		*status = VirtualMemoryStatus::Success;
		return &pt[ptIndex];
#else
		(void)addressSpace;
		(void)virtualAddress;
		(void)create;
		(void)status;
		return nullptr;
#endif
	}

	BOOLEAN VirtualMemoryManager::IsValidUserAddressSpace(const AddressSpace& addressSpace)
	{
#if defined(KERNEL_ARCH_X64)
		return addressSpace.IsValid && addressSpace.PageTableRoot != 0 &&
			addressSpace.UserPml4Index == UserPml4Index &&
			addressSpace.UserAddressBase == static_cast<UINT64>(UserPml4Index) * Pml4EntrySpan &&
			addressSpace.UserAddressSize == Pml4EntrySpan;
#else
		(void)addressSpace;
		return FALSE;
#endif
	}

	VirtualMemoryStatus VirtualMemoryManager::Initialize(const Kernel::System::Boot::BootInformation* bootInformation)
	{
#if defined(KERNEL_ARCH_X64)
		Kernel::System::Synchronization::ScopedLock lock(VirtualMemoryLock);
		if (IsInitialized)
			return VirtualMemoryStatus::AlreadyInitialized;
		if (!MyOS::BootProtocol::IsValidHeader(bootInformation) ||
			bootInformation->CpuArchitecture != Kernel::System::Boot::Architecture::X64 ||
			(bootInformation->Flags & Kernel::System::Boot::BootInformationFlags::HasPageTableRoot) ==
				Kernel::System::Boot::BootInformationFlags::None)
			return VirtualMemoryStatus::InvalidBootInformation;

		const UINT64 cr4 = __readcr4();
		if ((cr4 & Cr4FiveLevelPaging) != 0)
			return VirtualMemoryStatus::UnsupportedPagingMode;
		if ((cr4 & Cr4ProcessContextIdentifiers) != 0)
			return VirtualMemoryStatus::UnsupportedHardware;
		if ((cr4 & Cr4PhysicalAddressExtension) == 0 || (__readcr0() & Cr0PagingEnable) == 0)
			return VirtualMemoryStatus::UnsupportedPagingMode;
		UINT64 efer = __readmsr(0xC0000080);
		if ((efer & EferLongModeActive) == 0)
			return VirtualMemoryStatus::UnsupportedPagingMode;

		int registers[4]{};
		__cpuid(registers, static_cast<int>(0x80000000u));
		if (static_cast<UINT32>(registers[0]) < 0x80000001u)
			return VirtualMemoryStatus::UnsupportedHardware;
		__cpuid(registers, static_cast<int>(0x80000001u));
		if ((static_cast<UINT32>(registers[3]) & CpuidNoExecute) == 0)
			return VirtualMemoryStatus::UnsupportedHardware;
		__cpuid(registers, static_cast<int>(0x80000000u));
		if (static_cast<UINT32>(registers[0]) < 0x80000008u)
			return VirtualMemoryStatus::UnsupportedHardware;
		__cpuid(registers, static_cast<int>(0x80000008u));
		const UINT64 physicalAddressBits = static_cast<UINT32>(registers[0]) & 0xFFu;
		if (physicalAddressBits < MinimumPhysicalAddressBits || physicalAddressBits > MaximumPhysicalAddressBits)
			return VirtualMemoryStatus::UnsupportedHardware;

		PhysicalAddressMask = ((1ull << physicalAddressBits) - 1) & 0x000FFFFFFFFFF000ull;
		HasUncacheableMemoryType = FALSE;
		__cpuid(registers, 1);
		if ((static_cast<UINT32>(registers[3]) & CpuidPageAttributeTable) != 0)
		{
			const UINT64 pat = __readmsr(0x277);
			for (UINT8 index = 0; index < 8; ++index)
			{
				if (((pat >> (index * 8)) & 0xFFu) == 0)
				{
					UncacheableMemoryTypeIndex = index;
					HasUncacheableMemoryType = TRUE;
					break;
				}
			}
		}
		const UINT64 bootRoot = bootInformation->PageTableRoot;
		if ((bootRoot & PageOffsetMask) != 0 || (bootRoot & ~PhysicalAddressMask) != 0 ||
			( __readcr3() & PhysicalAddressMask) != bootRoot)
			return VirtualMemoryStatus::InvalidBootInformation;

		if ((efer & EferNoExecuteEnable) == 0)
		{
			efer |= EferNoExecuteEnable;
			__writemsr(0xC0000080, efer);
		}

		UINT64 clonedKernelRootAddress = 0;
		const VirtualMemoryStatus cloneStatus = ClonePageTableTree(bootRoot, 4, bootRoot, 0, &clonedKernelRootAddress);
		if (cloneStatus != VirtualMemoryStatus::Success)
			return cloneStatus;
		auto* kernelRoot = GetPageTable(clonedKernelRootAddress);
		if ((kernelRoot[0] & (PageTablePresent | PageTableUser | PageTableLarge)) != PageTablePresent)
		{
			const VirtualMemoryStatus releaseStatus = ReleaseClonedPageTableTree(
				clonedKernelRootAddress, 4, clonedKernelRootAddress);
			return releaseStatus == VirtualMemoryStatus::Success
				? VirtualMemoryStatus::InvalidBootInformation
				: releaseStatus;
		}
		kernelRoot[0] |= PageTableWritable;

		UINTN kernelRangePml4Index = Pml4IndexCount;
		for (UINTN index = KernelPml4IndexStart; index < Pml4IndexCount; ++index)
		{
			if ((kernelRoot[index] & PageTablePresent) != 0)
				continue;

			auto* rangePdpt = AllocatePageTable();
			if (rangePdpt == nullptr)
			{
				const VirtualMemoryStatus releaseStatus = ReleaseClonedPageTableTree(
					clonedKernelRootAddress, 4, clonedKernelRootAddress);
				return releaseStatus == VirtualMemoryStatus::Success
					? VirtualMemoryStatus::OutOfMemory
					: releaseStatus;
			}
			kernelRoot[index] = static_cast<UINT64>(reinterpret_cast<UINTN>(rangePdpt)) |
				PageTablePresent | PageTableWritable;
			kernelRangePml4Index = index;
			break;
		}
		if (kernelRangePml4Index == Pml4IndexCount)
		{
			const VirtualMemoryStatus releaseStatus = ReleaseClonedPageTableTree(
				clonedKernelRootAddress, 4, clonedKernelRootAddress);
			return releaseStatus == VirtualMemoryStatus::Success
				? VirtualMemoryStatus::KernelRangeUnavailable
				: releaseStatus;
		}

		BOOLEAN foundUserRange = FALSE;
		for (INTN index = 255; index > 0; --index)
		{
			if ((kernelRoot[index] & PageTablePresent) == 0)
			{
				UserPml4Index = static_cast<UINT8>(index);
				foundUserRange = TRUE;
				break;
			}
		}
		if (!foundUserRange)
		{
			const VirtualMemoryStatus releaseStatus = ReleaseClonedPageTableTree(
				clonedKernelRootAddress, 4, clonedKernelRootAddress);
			return releaseStatus == VirtualMemoryStatus::Success
				? VirtualMemoryStatus::NoUserAddressRange
				: releaseStatus;
		}

		KernelRangePml4Index = kernelRangePml4Index;
		KernelRangeArenaBase = KernelHighHalfBase +
			static_cast<UINT64>(kernelRangePml4Index - KernelPml4IndexStart) * Pml4EntrySpan;
		KernelRootPhysicalAddress = clonedKernelRootAddress;
		FlushGlobalTranslationsAndSwitch(KernelRootPhysicalAddress);
		IsInitialized = TRUE;
		return VirtualMemoryStatus::Success;
#else
		(void)bootInformation;
		return VirtualMemoryStatus::UnsupportedArchitecture;
#endif
	}

	VirtualMemoryStatus VirtualMemoryManager::CreateAddressSpace(AddressSpace& addressSpace)
	{
#if defined(KERNEL_ARCH_X64)
		Kernel::System::Synchronization::ScopedLock lock(VirtualMemoryLock);
		if (!IsInitialized)
			return VirtualMemoryStatus::NotInitialized;
		if (addressSpace.IsValid)
			return VirtualMemoryStatus::InvalidParameters;

		auto* root = AllocatePageTable();
		if (root == nullptr)
			return VirtualMemoryStatus::OutOfMemory;
		const auto* kernelRoot = GetPageTable(KernelRootPhysicalAddress);
		for (UINTN index = 0; index < EntriesPerTable; ++index)
			root[index] = kernelRoot[index] & ~PageTableUser;

		addressSpace.PageTableRoot = static_cast<UINT64>(reinterpret_cast<UINTN>(root));
		addressSpace.UserPml4Index = UserPml4Index;
		addressSpace.UserAddressBase = static_cast<UINT64>(UserPml4Index) * Pml4EntrySpan;
		addressSpace.UserAddressSize = Pml4EntrySpan;
		addressSpace.Generation = NextAddressSpaceGeneration++;
		if (NextAddressSpaceGeneration == 0)
			NextAddressSpaceGeneration = 1;
		addressSpace.IsValid = TRUE;
		return VirtualMemoryStatus::Success;
#else
		(void)addressSpace;
		return VirtualMemoryStatus::UnsupportedArchitecture;
#endif
	}

	VirtualMemoryStatus VirtualMemoryManager::DestroyAddressSpace(AddressSpace& addressSpace)
	{
#if defined(KERNEL_ARCH_X64)
		Kernel::System::Synchronization::ScopedLock lock(VirtualMemoryLock);
		if (!IsInitialized)
			return VirtualMemoryStatus::NotInitialized;
		if (!IsValidUserAddressSpace(addressSpace))
			return VirtualMemoryStatus::InvalidParameters;
		if (GetCurrentRoot() == addressSpace.PageTableRoot)
			return VirtualMemoryStatus::AddressSpaceActive;

		auto* root = GetPageTable(addressSpace.PageTableRoot);
		const VirtualMemoryStatus branchStatus = FreeUserPageTableBranch(root[UserPml4Index]);
		if (branchStatus != VirtualMemoryStatus::Success)
			return branchStatus;
		const VirtualMemoryStatus rootStatus = FreePageTable(addressSpace.PageTableRoot);
		if (rootStatus != VirtualMemoryStatus::Success)
			return rootStatus;

		addressSpace.PageTableRoot = 0;
		addressSpace.UserAddressBase = 0;
		addressSpace.UserAddressSize = 0;
		addressSpace.UserPml4Index = 0;
		addressSpace.Generation = 0;
		addressSpace.IsValid = FALSE;
		return VirtualMemoryStatus::Success;
#else
		(void)addressSpace;
		return VirtualMemoryStatus::UnsupportedArchitecture;
#endif
	}

	VirtualMemoryStatus VirtualMemoryManager::MapUserPage(AddressSpace& addressSpace, UINT64 virtualAddress,
		UserPage&& page, PagePermissions permissions)
	{
#if defined(KERNEL_ARCH_X64)
		Kernel::System::Synchronization::ScopedLock lock(VirtualMemoryLock);
		if (!IsInitialized)
			return VirtualMemoryStatus::NotInitialized;
		const UINT64 physicalAddress = page.GetPhysicalAddress();
		if (!IsValidUserAddressSpace(addressSpace) || !page.IsValid() ||
			(virtualAddress & PageOffsetMask) != 0 || (physicalAddress & PageOffsetMask) != 0 ||
			physicalAddress == 0 || (physicalAddress & ~PhysicalAddressMask) != 0)
			return VirtualMemoryStatus::InvalidParameters;
		if (virtualAddress < addressSpace.UserAddressBase ||
			virtualAddress - addressSpace.UserAddressBase >= addressSpace.UserAddressSize)
			return VirtualMemoryStatus::AddressOutOfRange;

		const UINT8 permissionBits = static_cast<UINT8>(permissions);
		constexpr UINT8 SupportedPermissionBits = static_cast<UINT8>(PagePermissions::Writable) |
			static_cast<UINT8>(PagePermissions::Executable);
		if ((permissionBits & ~SupportedPermissionBits) != 0 ||
			(permissionBits & SupportedPermissionBits) == SupportedPermissionBits)
			return VirtualMemoryStatus::InvalidParameters;

		VirtualMemoryStatus tableStatus = VirtualMemoryStatus::Success;
		UINT64* pageEntry = GetUserPageTable(addressSpace, virtualAddress, TRUE, &tableStatus);
		if (pageEntry == nullptr)
			return tableStatus;
		if ((*pageEntry & PageTablePresent) != 0)
			return VirtualMemoryStatus::AddressAlreadyMapped;

		UINT64 entry = physicalAddress | PageTablePresent | PageTableUser | PageTableOwnedUserPage;
		if ((permissionBits & static_cast<UINT8>(PagePermissions::Writable)) != 0)
			entry |= PageTableWritable;
		if ((permissionBits & static_cast<UINT8>(PagePermissions::Executable)) == 0)
			entry |= PageTableNoExecute;
		*pageEntry = entry;
		if (GetCurrentRoot() == addressSpace.PageTableRoot)
			__invlpg(reinterpret_cast<VOID_PTR>(static_cast<UINTN>(virtualAddress)));
		page.Address = nullptr;
		return VirtualMemoryStatus::Success;
#else
		(void)addressSpace;
		(void)virtualAddress;
		(void)page;
		(void)permissions;
		return VirtualMemoryStatus::UnsupportedArchitecture;
#endif
	}

	VirtualMemoryStatus VirtualMemoryManager::UnmapUserPage(AddressSpace& addressSpace, UINT64 virtualAddress)
	{
#if defined(KERNEL_ARCH_X64)
		Kernel::System::Synchronization::ScopedLock lock(VirtualMemoryLock);
		if (!IsInitialized)
			return VirtualMemoryStatus::NotInitialized;
		if (!IsValidUserAddressSpace(addressSpace) || (virtualAddress & PageOffsetMask) != 0)
			return VirtualMemoryStatus::InvalidParameters;
		if (virtualAddress < addressSpace.UserAddressBase ||
			virtualAddress - addressSpace.UserAddressBase >= addressSpace.UserAddressSize)
			return VirtualMemoryStatus::AddressOutOfRange;

		VirtualMemoryStatus tableStatus = VirtualMemoryStatus::Success;
		UINT64* pageEntry = GetUserPageTable(addressSpace, virtualAddress, FALSE, &tableStatus);
		if (pageEntry == nullptr)
			return tableStatus;
		if ((*pageEntry & PageTablePresent) == 0)
			return VirtualMemoryStatus::AddressNotMapped;

		const UINT64 unmappedEntry = *pageEntry;
		*pageEntry = 0;
		const BOOLEAN isActive = GetCurrentRoot() == addressSpace.PageTableRoot;
		if (isActive)
			__invlpg(reinterpret_cast<VOID_PTR>(static_cast<UINTN>(virtualAddress)));

		const BOOLEAN pageFreeFailed = (unmappedEntry & PageTableOwnedUserPage) != 0 &&
			Kernel::Memory::PageAllocator::FreePages(
				reinterpret_cast<VOID_PTR>(static_cast<UINTN>(unmappedEntry & PhysicalAddressMask)), 1) !=
			Kernel::Memory::Status::Success;

		auto* pml4 = GetPageTable(addressSpace.PageTableRoot);
		const UINTN pml4Index = static_cast<UINTN>((virtualAddress >> 39) & Pml4IndexMask);
		const UINTN pdptIndex = static_cast<UINTN>((virtualAddress >> 30) & Pml4IndexMask);
		const UINTN pdIndex = static_cast<UINTN>((virtualAddress >> 21) & Pml4IndexMask);
		auto* pdpt = GetPageTable(pml4[pml4Index]);
		auto* pd = GetPageTable(pdpt[pdptIndex]);

		VirtualMemoryStatus cleanupStatus = ReleaseEmptyChildTable(pd[pdIndex], virtualAddress, isActive);
		if (cleanupStatus == VirtualMemoryStatus::Success)
			cleanupStatus = ReleaseEmptyChildTable(pdpt[pdptIndex], virtualAddress, isActive);
		if (cleanupStatus == VirtualMemoryStatus::Success)
			cleanupStatus = ReleaseEmptyChildTable(pml4[pml4Index], virtualAddress, isActive);

		if (pageFreeFailed)
			return VirtualMemoryStatus::AllocatorFailure;
		return cleanupStatus;
#else
		(void)addressSpace;
		(void)virtualAddress;
		return VirtualMemoryStatus::UnsupportedArchitecture;
#endif
	}

	VirtualMemoryStatus VirtualMemoryManager::GetUserPagePermissions(const AddressSpace& addressSpace,
		UINT64 virtualAddress, PagePermissions* permissions)
	{
#if defined(KERNEL_ARCH_X64)
		if (permissions == nullptr)
			return VirtualMemoryStatus::InvalidParameters;
		*permissions = PagePermissions::None;
		Kernel::System::Synchronization::ScopedLock lock(VirtualMemoryLock);
		if (!IsInitialized)
			return VirtualMemoryStatus::NotInitialized;
		if (!IsValidUserAddressSpace(addressSpace) || (virtualAddress & PageOffsetMask) != 0)
			return VirtualMemoryStatus::InvalidParameters;
		if (virtualAddress < addressSpace.UserAddressBase ||
			virtualAddress - addressSpace.UserAddressBase >= addressSpace.UserAddressSize)
			return VirtualMemoryStatus::AddressOutOfRange;

		VirtualMemoryStatus tableStatus = VirtualMemoryStatus::Success;
		const UINT64* pageEntry = GetUserPageTable(addressSpace, virtualAddress, FALSE, &tableStatus);
		if (pageEntry == nullptr)
			return tableStatus;
		if ((*pageEntry & PageTablePresent) == 0)
			return VirtualMemoryStatus::AddressNotMapped;
		if ((*pageEntry & (PageTableUser | PageTableOwnedUserPage)) !=
			(PageTableUser | PageTableOwnedUserPage))
			return VirtualMemoryStatus::InvalidParameters;

		UINT8 permissionBits = 0;
		if ((*pageEntry & PageTableWritable) != 0)
			permissionBits |= static_cast<UINT8>(PagePermissions::Writable);
		if ((*pageEntry & PageTableNoExecute) == 0)
			permissionBits |= static_cast<UINT8>(PagePermissions::Executable);
		*permissions = static_cast<PagePermissions>(permissionBits);
		return VirtualMemoryStatus::Success;
#else
		(void)addressSpace;
		(void)virtualAddress;
		(void)permissions;
		return VirtualMemoryStatus::UnsupportedArchitecture;
#endif
	}

	VirtualMemoryStatus VirtualMemoryManager::ProtectUserPageRange(AddressSpace& addressSpace,
		UINT64 baseAddress, UINTN pageCount, PagePermissions permissions)
	{
#if defined(KERNEL_ARCH_X64)
		Kernel::System::Synchronization::ScopedLock lock(VirtualMemoryLock);
		if (!IsInitialized)
			return VirtualMemoryStatus::NotInitialized;
		const UINT8 permissionBits = static_cast<UINT8>(permissions);
		constexpr UINT8 SupportedPermissionBits = static_cast<UINT8>(PagePermissions::Writable) |
			static_cast<UINT8>(PagePermissions::Executable);
		if (!IsValidUserAddressSpace(addressSpace) || pageCount == 0 ||
			(baseAddress & PageOffsetMask) != 0 || pageCount > static_cast<UINTN>(-1) / PageSize ||
			(permissionBits & ~SupportedPermissionBits) != 0 ||
			(permissionBits & SupportedPermissionBits) == SupportedPermissionBits)
			return VirtualMemoryStatus::InvalidParameters;
		const UINT64 rangeSize = static_cast<UINT64>(pageCount) * PageSize;
		if (baseAddress < addressSpace.UserAddressBase ||
			baseAddress - addressSpace.UserAddressBase >= addressSpace.UserAddressSize ||
			rangeSize > addressSpace.UserAddressSize - (baseAddress - addressSpace.UserAddressBase))
			return VirtualMemoryStatus::AddressOutOfRange;

		for (UINTN pageIndex = 0; pageIndex < pageCount; ++pageIndex)
		{
			VirtualMemoryStatus tableStatus = VirtualMemoryStatus::Success;
			const UINT64* pageEntry = GetUserPageTable(addressSpace,
				baseAddress + static_cast<UINT64>(pageIndex) * PageSize, FALSE, &tableStatus);
			if (pageEntry == nullptr)
				return tableStatus;
			if ((*pageEntry & PageTablePresent) == 0)
				return VirtualMemoryStatus::AddressNotMapped;
			if ((*pageEntry & (PageTableUser | PageTableOwnedUserPage)) !=
				(PageTableUser | PageTableOwnedUserPage))
				return VirtualMemoryStatus::InvalidParameters;
		}

		const BOOLEAN isActive = GetCurrentRoot() == addressSpace.PageTableRoot;
		for (UINTN pageIndex = 0; pageIndex < pageCount; ++pageIndex)
		{
			const UINT64 virtualAddress = baseAddress + static_cast<UINT64>(pageIndex) * PageSize;
			VirtualMemoryStatus tableStatus = VirtualMemoryStatus::Success;
			UINT64* pageEntry = GetUserPageTable(addressSpace, virtualAddress, FALSE, &tableStatus);
			UINT64 updatedEntry = *pageEntry & ~(PageTableWritable | PageTableNoExecute);
			if ((permissionBits & static_cast<UINT8>(PagePermissions::Writable)) != 0)
				updatedEntry |= PageTableWritable;
			if ((permissionBits & static_cast<UINT8>(PagePermissions::Executable)) == 0)
				updatedEntry |= PageTableNoExecute;
			*pageEntry = updatedEntry;
			if (isActive)
				__invlpg(reinterpret_cast<VOID_PTR>(static_cast<UINTN>(virtualAddress)));
		}
		return VirtualMemoryStatus::Success;
#else
		(void)addressSpace;
		(void)baseAddress;
		(void)pageCount;
		(void)permissions;
		return VirtualMemoryStatus::UnsupportedArchitecture;
#endif
	}

	VirtualMemoryStatus VirtualMemoryManager::TranslateUserAddress(const AddressSpace& addressSpace,
		UINT64 virtualAddress, UINT64* physicalAddress)
	{
#if defined(KERNEL_ARCH_X64)
		Kernel::System::Synchronization::ScopedLock lock(VirtualMemoryLock);
		if (!IsInitialized)
			return VirtualMemoryStatus::NotInitialized;
		if (!IsValidUserAddressSpace(addressSpace) || physicalAddress == nullptr)
			return VirtualMemoryStatus::InvalidParameters;
		if (virtualAddress < addressSpace.UserAddressBase ||
			virtualAddress - addressSpace.UserAddressBase >= addressSpace.UserAddressSize)
			return VirtualMemoryStatus::AddressOutOfRange;

		const auto* pml4 = GetPageTable(addressSpace.PageTableRoot);
		const UINTN pml4Index = static_cast<UINTN>((virtualAddress >> 39) & Pml4IndexMask);
		const UINTN pdptIndex = static_cast<UINTN>((virtualAddress >> 30) & Pml4IndexMask);
		const UINTN pdIndex = static_cast<UINTN>((virtualAddress >> 21) & Pml4IndexMask);
		const UINTN ptIndex = static_cast<UINTN>((virtualAddress >> 12) & Pml4IndexMask);
		const UINT64 pml4Entry = pml4[pml4Index];
		if ((pml4Entry & (PageTablePresent | PageTableUser)) != (PageTablePresent | PageTableUser))
			return VirtualMemoryStatus::AddressNotMapped;

		const auto* pdpt = GetPageTable(pml4Entry);
		const UINT64 pdptEntry = pdpt[pdptIndex];
		if ((pdptEntry & (PageTablePresent | PageTableUser)) != (PageTablePresent | PageTableUser))
			return VirtualMemoryStatus::AddressNotMapped;
		if ((pdptEntry & PageTableLarge) != 0)
		{
			const UINT64 largePageMask = (1ull << 30) - 1;
			*physicalAddress = (pdptEntry & PhysicalAddressMask & ~largePageMask) | (virtualAddress & largePageMask);
			return VirtualMemoryStatus::Success;
		}

		const auto* pd = GetPageTable(pdptEntry);
		const UINT64 pdEntry = pd[pdIndex];
		if ((pdEntry & (PageTablePresent | PageTableUser)) != (PageTablePresent | PageTableUser))
			return VirtualMemoryStatus::AddressNotMapped;
		if ((pdEntry & PageTableLarge) != 0)
		{
			const UINT64 largePageMask = (1ull << 21) - 1;
			*physicalAddress = (pdEntry & PhysicalAddressMask & ~largePageMask) | (virtualAddress & largePageMask);
			return VirtualMemoryStatus::Success;
		}

		const auto* pt = GetPageTable(pdEntry);
		const UINT64 ptEntry = pt[ptIndex];
		if ((ptEntry & (PageTablePresent | PageTableUser)) != (PageTablePresent | PageTableUser))
			return VirtualMemoryStatus::AddressNotMapped;
		*physicalAddress = (ptEntry & PhysicalAddressMask) | (virtualAddress & PageOffsetMask);
		return VirtualMemoryStatus::Success;
#else
		(void)addressSpace;
		(void)virtualAddress;
		(void)physicalAddress;
		return VirtualMemoryStatus::UnsupportedArchitecture;
#endif
	}

	VirtualMemoryStatus VirtualMemoryManager::SwitchAddressSpace(const AddressSpace& addressSpace)
	{
#if defined(KERNEL_ARCH_X64)
		Kernel::System::Synchronization::ScopedLock lock(VirtualMemoryLock);
		if (!IsInitialized)
			return VirtualMemoryStatus::NotInitialized;
		if (!IsValidUserAddressSpace(addressSpace))
			return VirtualMemoryStatus::InvalidParameters;
		if (GetCurrentRoot() != addressSpace.PageTableRoot)
			__writecr3(addressSpace.PageTableRoot);
		return VirtualMemoryStatus::Success;
#else
		(void)addressSpace;
		return VirtualMemoryStatus::UnsupportedArchitecture;
#endif
	}

	VirtualMemoryStatus VirtualMemoryManager::TranslateKernelAddress(UINT64 virtualAddress,
		UINT64* physicalAddress)
	{
		if (physicalAddress == nullptr)
			return VirtualMemoryStatus::InvalidParameters;
		*physicalAddress = 0;
#if defined(KERNEL_ARCH_X64)
		Kernel::System::Synchronization::ScopedLock lock(VirtualMemoryLock);
		if (!IsInitialized)
			return VirtualMemoryStatus::NotInitialized;

		const UINTN pml4Index = static_cast<UINTN>((virtualAddress >> 39) & Pml4IndexMask);
		const UINTN pdptIndex = static_cast<UINTN>((virtualAddress >> 30) & Pml4IndexMask);
		const UINTN pdIndex = static_cast<UINTN>((virtualAddress >> 21) & Pml4IndexMask);
		const UINTN ptIndex = static_cast<UINTN>((virtualAddress >> 12) & Pml4IndexMask);
		const auto* pml4 = GetPageTable(KernelRootPhysicalAddress);
		const UINT64 pml4Entry = pml4[pml4Index];
		if ((pml4Entry & (PageTablePresent | PageTableUser)) != PageTablePresent)
			return VirtualMemoryStatus::AddressNotMapped;

		const auto* pdpt = GetPageTable(pml4Entry);
		const UINT64 pdptEntry = pdpt[pdptIndex];
		if ((pdptEntry & (PageTablePresent | PageTableUser)) != PageTablePresent)
			return VirtualMemoryStatus::AddressNotMapped;
		if ((pdptEntry & PageTableLarge) != 0)
		{
			const UINT64 largePageMask = (1ull << 30) - 1;
			*physicalAddress = (pdptEntry & PhysicalAddressMask & ~largePageMask) |
				(virtualAddress & largePageMask);
			return VirtualMemoryStatus::Success;
		}

		const auto* pd = GetPageTable(pdptEntry);
		const UINT64 pdEntry = pd[pdIndex];
		if ((pdEntry & (PageTablePresent | PageTableUser)) != PageTablePresent)
			return VirtualMemoryStatus::AddressNotMapped;
		if ((pdEntry & PageTableLarge) != 0)
		{
			const UINT64 largePageMask = (1ull << 21) - 1;
			*physicalAddress = (pdEntry & PhysicalAddressMask & ~largePageMask) |
				(virtualAddress & largePageMask);
			return VirtualMemoryStatus::Success;
		}

		const auto* pt = GetPageTable(pdEntry);
		const UINT64 ptEntry = pt[ptIndex];
		if ((ptEntry & (PageTablePresent | PageTableUser)) != PageTablePresent)
			return VirtualMemoryStatus::AddressNotMapped;
		*physicalAddress = (ptEntry & PhysicalAddressMask) | (virtualAddress & PageOffsetMask);
		return VirtualMemoryStatus::Success;
#else
		(void)virtualAddress;
		return VirtualMemoryStatus::UnsupportedArchitecture;
#endif
	}

	VirtualMemoryStatus VirtualMemoryManager::GetKernelPagePermissions(UINT64 virtualAddress,
		PagePermissions* permissions)
	{
#if defined(KERNEL_ARCH_X64)
		if (permissions == nullptr)
			return VirtualMemoryStatus::InvalidParameters;
		*permissions = PagePermissions::None;
		Kernel::System::Synchronization::ScopedLock lock(VirtualMemoryLock);
		if (!IsInitialized)
			return VirtualMemoryStatus::NotInitialized;
		if ((virtualAddress & PageOffsetMask) != 0)
			return VirtualMemoryStatus::InvalidParameters;

		VirtualMemoryStatus tableStatus = VirtualMemoryStatus::Success;
		const UINT64* pageEntry = GetKernelPageTableEntry(virtualAddress, FALSE, &tableStatus);
		if (pageEntry == nullptr)
			return tableStatus;
		if ((*pageEntry & (PageTablePresent | PageTableUser)) != PageTablePresent)
			return VirtualMemoryStatus::AddressNotMapped;

		UINT8 permissionBits = 0;
		if ((*pageEntry & PageTableWritable) != 0)
			permissionBits |= static_cast<UINT8>(PagePermissions::Writable);
		if ((*pageEntry & PageTableNoExecute) == 0)
			permissionBits |= static_cast<UINT8>(PagePermissions::Executable);
		*permissions = static_cast<PagePermissions>(permissionBits);
		return VirtualMemoryStatus::Success;
#else
		(void)virtualAddress;
		(void)permissions;
		return VirtualMemoryStatus::UnsupportedArchitecture;
#endif
	}

	VirtualMemoryStatus VirtualMemoryManager::ReserveKernelVirtualRange(UINTN usablePageCount,
		KernelVirtualRange& range)
	{
#if defined(KERNEL_ARCH_X64)
		Kernel::System::Synchronization::ScopedLock lock(VirtualMemoryLock);
		if (!IsInitialized)
			return VirtualMemoryStatus::NotInitialized;
		if (range.Valid || usablePageCount == 0 || usablePageCount > KernelRangeMaximumPageCount)
			return VirtualMemoryStatus::InvalidParameters;

		for (UINTN slotIndex = 0; slotIndex < KernelRangeSlotCount; ++slotIndex)
		{
			KernelRangeSlot& slot = KernelRangeSlots[slotIndex];
			if (slot.InUse)
				continue;

			const UINT64 reservedBase = KernelRangeArenaBase +
				static_cast<UINT64>(slotIndex) * KernelRangeSlotPageCount * PageSize;
			const UINTN reservedPageCount = usablePageCount + 2;
			BOOLEAN available = TRUE;
			for (UINTN pageIndex = 0; pageIndex < reservedPageCount; ++pageIndex)
			{
				if (IsKernelAddressMapped(reservedBase + static_cast<UINT64>(pageIndex) * PageSize))
				{
					available = FALSE;
					break;
				}
			}
			if (!available)
				continue;

			for (UINTN word = 0; word < KernelRangeMappedBitmapWordCount; ++word)
				slot.MappedPages[word] = 0;
			if (++slot.Generation == 0)
				++slot.Generation;
			slot.UsablePageCount = usablePageCount;
			slot.InUse = TRUE;
			range.ReservedBaseAddress = reservedBase;
			range.UsablePageCount = usablePageCount;
			range.SlotIndex = static_cast<UINT32>(slotIndex);
			range.Generation = slot.Generation;
			range.Valid = TRUE;
			return VirtualMemoryStatus::Success;
		}
		return VirtualMemoryStatus::KernelRangeUnavailable;
#else
		(void)usablePageCount;
		(void)range;
		return VirtualMemoryStatus::UnsupportedArchitecture;
#endif
	}

	VirtualMemoryStatus VirtualMemoryManager::MapKernelPage(KernelVirtualRange& range, UINTN pageIndex,
		UINT64 physicalAddress, PagePermissions permissions, KernelPageMemoryType memoryType)
	{
#if defined(KERNEL_ARCH_X64)
		Kernel::System::Synchronization::ScopedLock lock(VirtualMemoryLock);
		if (!IsInitialized)
			return VirtualMemoryStatus::NotInitialized;
		if (!IsValidKernelVirtualRange(range) || pageIndex >= range.UsablePageCount ||
			(physicalAddress & PageOffsetMask) != 0 || physicalAddress == 0 ||
			(physicalAddress & ~PhysicalAddressMask) != 0)
			return VirtualMemoryStatus::InvalidParameters;

		const UINT8 permissionBits = static_cast<UINT8>(permissions);
		constexpr UINT8 SupportedPermissionBits = static_cast<UINT8>(PagePermissions::Writable);
		if ((permissionBits & ~SupportedPermissionBits) != 0 ||
			(memoryType != KernelPageMemoryType::Normal && memoryType != KernelPageMemoryType::Device))
			return VirtualMemoryStatus::InvalidParameters;
		if (memoryType == KernelPageMemoryType::Device && !HasUncacheableMemoryType)
			return VirtualMemoryStatus::UnsupportedHardware;

		KernelRangeSlot& slot = KernelRangeSlots[range.SlotIndex];
		const UINT64 bitmapMask = 1ull << (pageIndex % 64);
		UINT64& bitmapWord = slot.MappedPages[pageIndex / 64];
		if ((bitmapWord & bitmapMask) != 0)
			return VirtualMemoryStatus::AddressAlreadyMapped;

		const UINT64 virtualAddress = range.ReservedBaseAddress +
			(pageIndex + 1) * PageSize;
		VirtualMemoryStatus tableStatus = VirtualMemoryStatus::Success;
		UINT64* pageEntry = GetKernelPageTableEntry(virtualAddress, TRUE, &tableStatus);
		if (pageEntry == nullptr)
			return tableStatus;
		if ((*pageEntry & PageTablePresent) != 0)
			return VirtualMemoryStatus::AddressAlreadyMapped;

		UINT64 entry = physicalAddress | PageTablePresent | PageTableNoExecute;
		if ((permissionBits & static_cast<UINT8>(PagePermissions::Writable)) != 0)
			entry |= PageTableWritable;
		if (memoryType == KernelPageMemoryType::Device)
		{
			if ((UncacheableMemoryTypeIndex & 1) != 0) entry |= PageTableWriteThrough;
			if ((UncacheableMemoryTypeIndex & 2) != 0) entry |= PageTableCacheDisable;
			if ((UncacheableMemoryTypeIndex & 4) != 0) entry |= PageTablePat4K;
		}
		*pageEntry = entry;
		bitmapWord |= bitmapMask;
		__invlpg(reinterpret_cast<VOID_PTR>(static_cast<UINTN>(virtualAddress)));
		return VirtualMemoryStatus::Success;
#else
		(void)range;
		(void)pageIndex;
		(void)physicalAddress;
		(void)permissions;
		(void)memoryType;
		return VirtualMemoryStatus::UnsupportedArchitecture;
#endif
	}

	VirtualMemoryStatus VirtualMemoryManager::UnmapKernelPage(KernelVirtualRange& range, UINTN pageIndex)
	{
#if defined(KERNEL_ARCH_X64)
		Kernel::System::Synchronization::ScopedLock lock(VirtualMemoryLock);
		if (!IsInitialized)
			return VirtualMemoryStatus::NotInitialized;
		if (!IsValidKernelVirtualRange(range) || pageIndex >= range.UsablePageCount)
			return VirtualMemoryStatus::InvalidParameters;

		KernelRangeSlot& slot = KernelRangeSlots[range.SlotIndex];
		const UINT64 bitmapMask = 1ull << (pageIndex % 64);
		UINT64& bitmapWord = slot.MappedPages[pageIndex / 64];
		if ((bitmapWord & bitmapMask) == 0)
			return VirtualMemoryStatus::AddressNotMapped;

		const UINT64 virtualAddress = range.ReservedBaseAddress +
			(pageIndex + 1) * PageSize;
		VirtualMemoryStatus tableStatus = VirtualMemoryStatus::Success;
		UINT64* pageEntry = GetKernelPageTableEntry(virtualAddress, FALSE, &tableStatus);
		if (pageEntry == nullptr)
			return tableStatus;
		if ((*pageEntry & PageTablePresent) == 0 || (*pageEntry & PageTableUser) != 0 ||
			(*pageEntry & PageTableOwnedUserPage) != 0)
			return VirtualMemoryStatus::InvalidParameters;

		*pageEntry = 0;
		bitmapWord &= ~bitmapMask;
		__invlpg(reinterpret_cast<VOID_PTR>(static_cast<UINTN>(virtualAddress)));

		auto* pml4 = GetPageTable(KernelRootPhysicalAddress);
		const UINTN pml4Index = static_cast<UINTN>((virtualAddress >> 39) & Pml4IndexMask);
		const UINTN pdptIndex = static_cast<UINTN>((virtualAddress >> 30) & Pml4IndexMask);
		const UINTN pdIndex = static_cast<UINTN>((virtualAddress >> 21) & Pml4IndexMask);
		auto* pdpt = GetPageTable(pml4[pml4Index]);
		auto* pd = GetPageTable(pdpt[pdptIndex]);
		VirtualMemoryStatus cleanupStatus = ReleaseEmptyChildTable(pd[pdIndex], virtualAddress, TRUE);
		if (cleanupStatus == VirtualMemoryStatus::Success)
			cleanupStatus = ReleaseEmptyChildTable(pdpt[pdptIndex], virtualAddress, TRUE);
		return cleanupStatus;
#else
		(void)range;
		(void)pageIndex;
		return VirtualMemoryStatus::UnsupportedArchitecture;
#endif
	}

	VirtualMemoryStatus VirtualMemoryManager::ReleaseKernelVirtualRange(KernelVirtualRange& range)
	{
#if defined(KERNEL_ARCH_X64)
		Kernel::System::Synchronization::ScopedLock lock(VirtualMemoryLock);
		if (!IsInitialized)
			return VirtualMemoryStatus::NotInitialized;
		if (!IsValidKernelVirtualRange(range))
			return VirtualMemoryStatus::InvalidParameters;

		KernelRangeSlot& slot = KernelRangeSlots[range.SlotIndex];
		for (UINTN word = 0; word < KernelRangeMappedBitmapWordCount; ++word)
		{
			if (slot.MappedPages[word] != 0)
				return VirtualMemoryStatus::KernelRangeStillMapped;
		}
		for (UINTN pageIndex = 0; pageIndex < range.UsablePageCount + 2; ++pageIndex)
		{
			const UINT64 virtualAddress = range.ReservedBaseAddress + pageIndex * PageSize;
			if (IsKernelAddressMapped(virtualAddress))
				return VirtualMemoryStatus::KernelRangeStillMapped;
		}

		slot.UsablePageCount = 0;
		slot.InUse = FALSE;
		range.ReservedBaseAddress = 0;
		range.UsablePageCount = 0;
		range.SlotIndex = 0;
		range.Generation = 0;
		range.Valid = FALSE;
		return VirtualMemoryStatus::Success;
#else
		(void)range;
		return VirtualMemoryStatus::UnsupportedArchitecture;
#endif
	}

	VirtualMemoryStatus VirtualMemoryManager::SwitchToKernelAddressSpace()
	{
#if defined(KERNEL_ARCH_X64)
		Kernel::System::Synchronization::ScopedLock lock(VirtualMemoryLock);
		if (!IsInitialized)
			return VirtualMemoryStatus::NotInitialized;
		if (GetCurrentRoot() != KernelRootPhysicalAddress)
			__writecr3(KernelRootPhysicalAddress);
		return VirtualMemoryStatus::Success;
#else
		return VirtualMemoryStatus::UnsupportedArchitecture;
#endif
	}

	UINT64 VirtualMemoryManager::GetCurrentPageTableRoot()
	{
#if defined(KERNEL_ARCH_X64)
		return IsInitialized ? GetCurrentRoot() : 0;
#else
		return 0;
#endif
	}

	UINT64 VirtualMemoryManager::GetKernelPageTableRoot()
	{
#if defined(KERNEL_ARCH_X64)
		return KernelRootPhysicalAddress;
#else
		return 0;
#endif
	}

#if defined(KERNEL_ARCH_X64)
	VirtualMemoryStatus ReleaseClonedPageTableTree(UINT64 tablePhysicalAddress, UINTN level, UINT64 clonedRootPhysicalAddress)
	{
		auto* table = GetPageTable(tablePhysicalAddress);
		if (level > 1)
		{
			for (UINTN index = 0; index < EntriesPerTable; ++index)
			{
				const UINT64 entry = table[index];
				if ((entry & PageTablePresent) == 0 || (entry & PageTableLarge) != 0)
					continue;
				const UINT64 childAddress = entry & PhysicalAddressMask;
				if (level == 4 && childAddress == clonedRootPhysicalAddress)
					continue;
				const VirtualMemoryStatus childStatus = ReleaseClonedPageTableTree(childAddress, level - 1, clonedRootPhysicalAddress);
				if (childStatus != VirtualMemoryStatus::Success)
					return childStatus;
			}
		}
		return FreePageTable(tablePhysicalAddress);
	}

	VirtualMemoryStatus ClonePageTableTree(UINT64 sourcePhysicalAddress, UINTN level, UINT64 sourceRootPhysicalAddress,
		UINT64 clonedRootPhysicalAddress, UINT64* clonedPhysicalAddress)
	{
		if (sourcePhysicalAddress == 0 || level == 0 || clonedPhysicalAddress == nullptr)
			return VirtualMemoryStatus::InvalidBootInformation;

		const auto* source = GetPageTable(sourcePhysicalAddress);
		auto* cloned = AllocatePageTable();
		if (cloned == nullptr)
			return VirtualMemoryStatus::OutOfMemory;

		const UINT64 clonedAddress = static_cast<UINT64>(reinterpret_cast<UINTN>(cloned));
		if (level == 4)
			clonedRootPhysicalAddress = clonedAddress;

		for (UINTN index = 0; index < EntriesPerTable; ++index)
		{
			const UINT64 entry = source[index];
			if ((entry & PageTablePresent) == 0)
			{
				cloned[index] = entry & ~PageTableUser;
				continue;
			}
			if (level == 4 && (entry & PageTableLarge) != 0)
			{
				const VirtualMemoryStatus releaseStatus = ReleaseClonedPageTableTree(clonedAddress, level, clonedRootPhysicalAddress);
				return releaseStatus == VirtualMemoryStatus::Success
					? VirtualMemoryStatus::InvalidBootInformation
					: releaseStatus;
			}
			if (level == 1 || (entry & PageTableLarge) != 0)
			{
				cloned[index] = entry & ~PageTableUser;
				continue;
			}

			const UINT64 sourceChildAddress = entry & PhysicalAddressMask;
			if (sourceChildAddress == 0)
			{
				const VirtualMemoryStatus releaseStatus = ReleaseClonedPageTableTree(clonedAddress, level, clonedRootPhysicalAddress);
				return releaseStatus == VirtualMemoryStatus::Success
					? VirtualMemoryStatus::InvalidBootInformation
					: releaseStatus;
			}
			// Preserve recursive mappings by redirecting them to the cloned root.
			if (level == 4 && sourceChildAddress == sourceRootPhysicalAddress)
			{
				cloned[index] = (entry & ~(PhysicalAddressMask | PageTableUser)) | clonedRootPhysicalAddress;
				continue;
			}

			UINT64 clonedChildAddress = 0;
			const VirtualMemoryStatus childStatus = ClonePageTableTree(sourceChildAddress, level - 1,
				sourceRootPhysicalAddress, clonedRootPhysicalAddress, &clonedChildAddress);
			if (childStatus != VirtualMemoryStatus::Success)
			{
				const VirtualMemoryStatus releaseStatus = ReleaseClonedPageTableTree(clonedAddress, level, clonedRootPhysicalAddress);
				return releaseStatus == VirtualMemoryStatus::Success ? childStatus : releaseStatus;
			}
			cloned[index] = (entry & ~(PhysicalAddressMask | PageTableUser)) | clonedChildAddress;
		}

		*clonedPhysicalAddress = clonedAddress;
		return VirtualMemoryStatus::Success;
	}
#endif

}
#endif
