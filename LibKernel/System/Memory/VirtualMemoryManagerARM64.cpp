#include <System/Memory/VirtualMemoryManager.h>
#include <System/Memory/VirtualMemoryManagerARM64.h>
#include <System/Memory/KernelHeapAllocator.h>
#include <System/Synchronization/SpinLock.h>

#if defined(KERNEL_ARCH_ARM64)

extern "C" UINT64 VmmArm64ReadCurrentEl();
extern "C" UINT64 VmmArm64ReadTtbr0();
extern "C" UINT64 VmmArm64ReadMair();
extern "C" UINT64 VmmArm64ReadSctlr();
extern "C" VOID VmmArm64SwitchTtbr0(UINT64 rootPhysicalAddress);
extern "C" VOID VmmArm64InvalidatePage(UINT64 virtualAddress);
extern "C" VOID VmmArm64CleanDataCache(UINT64 virtualAddress);
extern "C" VOID VmmArm64InvalidateInstructionCache(UINT64 virtualAddress);

namespace
{
	using Kernel::Memory::PagePermissions;
	using Kernel::Memory::KernelStackStatus;
	using Kernel::Memory::VirtualMemoryStatus;

	constexpr UINT64 PageSize = 4096;
	constexpr UINT64 PageOffsetMask = PageSize - 1;
	constexpr UINT64 EntriesPerTable = 512;
	constexpr UINT64 TableIndexMask = EntriesPerTable - 1;
	constexpr UINT64 DescriptorValid = 1ull << 0;
	constexpr UINT64 DescriptorTable = 1ull << 1;
	constexpr UINT64 DescriptorTypeMask = DescriptorValid | DescriptorTable;
	constexpr UINT64 PageOwnedUserFrame = 1ull << 55;
	constexpr UINT64 PageAccessUser = 1ull << 6;
	constexpr UINT64 PageAccessReadOnly = 1ull << 7;
	constexpr UINT64 PageShareabilityInner = 3ull << 8;
	constexpr UINT64 PageShareabilityOuter = 2ull << 8;
	constexpr UINT64 PageAccessFlag = 1ull << 10;
	constexpr UINT64 PageNotGlobal = 1ull << 11;
	constexpr UINT64 PagePrivilegedExecuteNever = 1ull << 53;
	constexpr UINT64 PageUserExecuteNever = 1ull << 54;
	constexpr UINT64 TablePrivilegedExecuteNever = 1ull << 59;
	constexpr UINT64 TcrT0SizeMask = 0x3Full;
	constexpr UINT64 TcrT0SizeMinimum = 16;
	constexpr UINT64 TcrT0SizeMaximum = 24;
	constexpr UINT64 TcrEpd0 = 1ull << 7;
	constexpr UINT64 TcrTg0Mask = 3ull << 14;
	constexpr UINT64 TcrTg0FourKilobyte = 0;
	constexpr UINT64 TcrIpsMask = 7ull << 32;
	constexpr UINT64 TcrTbi0 = 1ull << 37;
	constexpr UINT64 TcrDs = 1ull << 59;
	constexpr UINT64 SctlrMmuEnable = 1ull << 0;
	constexpr UINT64 CurrentElMask = 3ull << 2;
	constexpr UINT64 CurrentElEl1 = 1ull << 2;
	constexpr UINT64 Pml4EntrySpan = 1ull << 39;
	constexpr UINT64 Level1EntrySpan = 1ull << 30;
	constexpr UINTN KernelRangeSlotCount = 256;
	constexpr UINTN KernelRangeSlotPageCount = 1024;
	constexpr UINTN KernelRangeMaximumPageCount = KernelRangeSlotPageCount - 2;
	constexpr UINTN KernelRangeMappedBitmapWordCount = KernelRangeSlotPageCount / 64;
	constexpr UINT64 KernelRangeArenaSize =
		static_cast<UINT64>(KernelRangeSlotCount) * KernelRangeSlotPageCount * PageSize;
	static_assert(KernelRangeArenaSize == Level1EntrySpan);

	struct KernelRangeSlot
	{
		UINT64 MappedPages[KernelRangeMappedBitmapWordCount]{};
		UINTN UsablePageCount = 0;
		UINT32 Generation = 0;
		BOOLEAN InUse = FALSE;
	};

	Kernel::System::Synchronization::SpinLock VirtualMemoryLock;
	KernelRangeSlot KernelRangeSlots[KernelRangeSlotCount]{};
	UINT64 KernelRootPhysicalAddress = 0;
	UINT64 PhysicalAddressMask = 0;
	UINTN RootEntryCount = EntriesPerTable;
	UINTN UserPml4Index = 0;
	UINT16 UserLevel1Index = 0;
	BOOLEAN UserUsesPrivateLevel1 = FALSE;
	UINTN KernelRangeRootIndex = EntriesPerTable;
	UINTN KernelRangeLevel1Index = EntriesPerTable;
	UINT64 KernelRangeArenaBase = 0;
	UINT8 NormalMemoryAttributeIndex = 0;
	UINT8 DeviceMemoryAttributeIndex = 0;
	BOOLEAN HasDeviceMemoryAttribute = FALSE;
	UINT64 NextAddressSpaceGeneration = 1;
	BOOLEAN IsInitialized = FALSE;

	KernelStackStatus MapKernelStackStatus(VirtualMemoryStatus status)
	{
		switch (status)
		{
		case VirtualMemoryStatus::UnsupportedArchitecture:
			return KernelStackStatus::UnsupportedArchitecture;
		case VirtualMemoryStatus::NotInitialized:
			return KernelStackStatus::NotInitialized;
		case VirtualMemoryStatus::OutOfMemory:
			return KernelStackStatus::OutOfMemory;
		case VirtualMemoryStatus::InvalidParameters:
			return KernelStackStatus::InvalidParameters;
		default:
			return KernelStackStatus::MappingFailure;
		}
	}

	UINT64* GetPageTable(UINT64 physicalAddress)
	{
		return reinterpret_cast<UINT64*>(static_cast<UINTN>(physicalAddress & PhysicalAddressMask));
	}

	UINT64 GetCurrentRoot()
	{
		return VmmArm64ReadTtbr0() & PhysicalAddressMask;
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

	BOOLEAN IsTableDescriptor(UINT64 entry)
	{
		return (entry & DescriptorTypeMask) == DescriptorTypeMask;
	}

	UINT64* GetOrCreateChildTable(UINT64& parentEntry, BOOLEAN& created, VirtualMemoryStatus* status)
	{
		created = FALSE;
		if ((parentEntry & DescriptorValid) == 0)
		{
			UINT64* child = AllocatePageTable();
			if (child == nullptr)
			{
				*status = VirtualMemoryStatus::OutOfMemory;
				return nullptr;
			}
			parentEntry = static_cast<UINT64>(reinterpret_cast<UINTN>(child)) |
				DescriptorTypeMask | TablePrivilegedExecuteNever;
			created = TRUE;
		}
		else if (!IsTableDescriptor(parentEntry))
		{
			*status = VirtualMemoryStatus::InvalidParameters;
			return nullptr;
		}

		*status = VirtualMemoryStatus::Success;
		return GetPageTable(parentEntry);
	}

	BOOLEAN ReleaseNewChildTable(UINT64& parentEntry, BOOLEAN wasCreated)
	{
		if (!wasCreated)
			return TRUE;

		const UINT64 childEntry = parentEntry;
		parentEntry = 0;
		if (FreePageTable(childEntry) == VirtualMemoryStatus::Success)
			return TRUE;

		parentEntry = childEntry;
		return FALSE;
	}

	VirtualMemoryStatus ReleaseEmptyChildTable(UINT64& parentEntry, UINT64 virtualAddress, BOOLEAN invalidate)
	{
		if (!IsTableDescriptor(parentEntry))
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
			VmmArm64InvalidatePage(virtualAddress);
		const VirtualMemoryStatus freeStatus = FreePageTable(childEntry);
		if (freeStatus != VirtualMemoryStatus::Success)
		{
			parentEntry = childEntry;
			if (invalidate)
				VmmArm64InvalidatePage(virtualAddress);
		}
		return freeStatus;
	}

	BOOLEAN IsKernelAddressMapped(UINT64 virtualAddress)
	{
		const auto* root = GetPageTable(KernelRootPhysicalAddress);
		const UINTN rootIndex = static_cast<UINTN>((virtualAddress >> 39) & TableIndexMask);
		const UINT64 rootEntry = root[rootIndex];
		if ((rootEntry & DescriptorValid) == 0)
			return FALSE;
		if (!IsTableDescriptor(rootEntry) || (rootEntry & PageAccessUser) != 0)
			return TRUE;

		const auto* level1 = GetPageTable(rootEntry);
		const UINTN level1Index = static_cast<UINTN>((virtualAddress >> 30) & TableIndexMask);
		const UINT64 level1Entry = level1[level1Index];
		if ((level1Entry & DescriptorValid) == 0)
			return FALSE;
		if (!IsTableDescriptor(level1Entry) || (level1Entry & PageAccessUser) != 0)
			return TRUE;

		const auto* level2 = GetPageTable(level1Entry);
		const UINTN level2Index = static_cast<UINTN>((virtualAddress >> 21) & TableIndexMask);
		const UINT64 level2Entry = level2[level2Index];
		if ((level2Entry & DescriptorValid) == 0)
			return FALSE;
		if (!IsTableDescriptor(level2Entry) || (level2Entry & PageAccessUser) != 0)
			return TRUE;

		const auto* level3 = GetPageTable(level2Entry);
		const UINTN level3Index = static_cast<UINTN>((virtualAddress >> 12) & TableIndexMask);
		return (level3[level3Index] & DescriptorValid) != 0;
	}

	UINT64* GetKernelPageTableEntry(UINT64 virtualAddress, BOOLEAN create, VirtualMemoryStatus* status)
	{
		const UINTN rootIndex = static_cast<UINTN>((virtualAddress >> 39) & TableIndexMask);
		const UINTN level1Index = static_cast<UINTN>((virtualAddress >> 30) & TableIndexMask);
		const UINTN level2Index = static_cast<UINTN>((virtualAddress >> 21) & TableIndexMask);
		const UINTN level3Index = static_cast<UINTN>((virtualAddress >> 12) & TableIndexMask);
		if (rootIndex != KernelRangeRootIndex || level1Index != KernelRangeLevel1Index)
		{
			*status = VirtualMemoryStatus::AddressOutOfRange;
			return nullptr;
		}

		auto* root = GetPageTable(KernelRootPhysicalAddress);
		if (!IsTableDescriptor(root[rootIndex]) || (root[rootIndex] & PageAccessUser) != 0)
		{
			*status = VirtualMemoryStatus::InvalidBootInformation;
			return nullptr;
		}
		auto* level1 = GetPageTable(root[rootIndex]);
		VirtualMemoryStatus childStatus = VirtualMemoryStatus::Success;
		BOOLEAN createdLevel2 = FALSE;
		UINT64* level2 = create ? GetOrCreateChildTable(level1[level1Index], createdLevel2, &childStatus) :
			(IsTableDescriptor(level1[level1Index]) && (level1[level1Index] & PageAccessUser) == 0
				? GetPageTable(level1[level1Index]) : nullptr);
		if (level2 == nullptr)
		{
			*status = create ? childStatus : VirtualMemoryStatus::AddressNotMapped;
			return nullptr;
		}

		BOOLEAN createdLevel3 = FALSE;
		UINT64* level3 = create ? GetOrCreateChildTable(level2[level2Index], createdLevel3, &childStatus) :
			(IsTableDescriptor(level2[level2Index]) && (level2[level2Index] & PageAccessUser) == 0
				? GetPageTable(level2[level2Index]) : nullptr);
		if (level3 == nullptr)
		{
			const BOOLEAN releasedLevel2 = ReleaseNewChildTable(level1[level1Index], createdLevel2);
			*status = releasedLevel2 ? (create ? childStatus : VirtualMemoryStatus::AddressNotMapped) :
				VirtualMemoryStatus::AllocatorFailure;
			return nullptr;
		}

		*status = VirtualMemoryStatus::Success;
		return &level3[level3Index];
	}

	VirtualMemoryStatus InitializeKernelRangeArena(UINT64* kernelRoot)
	{
		for (UINTN pass = 0; pass < 2; ++pass)
		{
			for (INTN rootIndex = static_cast<INTN>(RootEntryCount) - 1; rootIndex >= 0; --rootIndex)
			{
				const UINTN currentRootIndex = static_cast<UINTN>(rootIndex);
				const BOOLEAN isUserRoot = currentRootIndex == UserPml4Index;
				if ((pass == 0 && isUserRoot) ||
					(pass == 1 && (!isUserRoot || !UserUsesPrivateLevel1)))
					continue;

				UINT64 rootEntry = kernelRoot[currentRootIndex];
				UINT64* level1 = nullptr;
				if ((rootEntry & DescriptorValid) == 0)
				{
					level1 = AllocatePageTable();
					if (level1 == nullptr)
						return VirtualMemoryStatus::OutOfMemory;
					rootEntry = static_cast<UINT64>(reinterpret_cast<UINTN>(level1)) |
						DescriptorTypeMask | TablePrivilegedExecuteNever;
					kernelRoot[currentRootIndex] = rootEntry;
				}
				else if (IsTableDescriptor(rootEntry) && (rootEntry & PageAccessUser) == 0)
					level1 = GetPageTable(rootEntry);
				else
					continue;

				for (INTN level1Index = static_cast<INTN>(EntriesPerTable) - 1; level1Index >= 0; --level1Index)
				{
					if ((isUserRoot && static_cast<UINTN>(level1Index) == UserLevel1Index) ||
						(level1[level1Index] & DescriptorValid) != 0)
						continue;

					UINT64* level2 = AllocatePageTable();
					if (level2 == nullptr)
						return VirtualMemoryStatus::OutOfMemory;
					level1[level1Index] = static_cast<UINT64>(reinterpret_cast<UINTN>(level2)) |
						DescriptorTypeMask | TablePrivilegedExecuteNever;
					KernelRangeRootIndex = currentRootIndex;
					KernelRangeLevel1Index = static_cast<UINTN>(level1Index);
					KernelRangeArenaBase = static_cast<UINT64>(rootIndex) * Pml4EntrySpan +
						static_cast<UINT64>(level1Index) * Level1EntrySpan;
					return VirtualMemoryStatus::Success;
				}
			}
		}
		return VirtualMemoryStatus::KernelRangeUnavailable;
	}

	VirtualMemoryStatus ReleaseClonedPageTableTree(UINT64 tablePhysicalAddress, UINTN level,
		UINT64 clonedRootPhysicalAddress)
	{
		auto* table = GetPageTable(tablePhysicalAddress);
		if (level < 3)
		{
			for (UINTN index = 0; index < EntriesPerTable; ++index)
			{
				const UINT64 entry = table[index];
				if ((entry & DescriptorValid) == 0 || !IsTableDescriptor(entry))
					continue;

				const UINT64 childAddress = entry & PhysicalAddressMask;
				if (childAddress == clonedRootPhysicalAddress)
					continue;
				const VirtualMemoryStatus childStatus = ReleaseClonedPageTableTree(
					childAddress, level + 1, clonedRootPhysicalAddress);
				if (childStatus != VirtualMemoryStatus::Success)
					return childStatus;
			}
		}
		return FreePageTable(tablePhysicalAddress);
	}

	VirtualMemoryStatus ClonePageTableTree(UINT64 sourcePhysicalAddress, UINTN level,
		UINT64 sourceRootPhysicalAddress, UINT64 clonedRootPhysicalAddress, UINT64* clonedPhysicalAddress)
	{
		if (clonedPhysicalAddress == nullptr || level > 3)
			return VirtualMemoryStatus::InvalidParameters;
		*clonedPhysicalAddress = 0;

		auto* source = GetPageTable(sourcePhysicalAddress);
		auto* clone = AllocatePageTable();
		if (clone == nullptr)
			return VirtualMemoryStatus::OutOfMemory;

		const UINT64 cloneAddress = static_cast<UINT64>(reinterpret_cast<UINTN>(clone));
		if (clonedRootPhysicalAddress == 0)
			clonedRootPhysicalAddress = cloneAddress;

		const UINTN entryCount = level == 0 ? RootEntryCount : EntriesPerTable;
		for (UINTN index = 0; index < entryCount; ++index)
		{
			const UINT64 entry = source[index];
			if ((entry & DescriptorValid) == 0)
				continue;

			if (level < 3 && IsTableDescriptor(entry))
			{
				const UINT64 childSourceAddress = entry & PhysicalAddressMask;
				UINT64 childCloneAddress = clonedRootPhysicalAddress;
				if (childSourceAddress != sourceRootPhysicalAddress)
				{
					const VirtualMemoryStatus childStatus = ClonePageTableTree(childSourceAddress, level + 1,
						sourceRootPhysicalAddress, clonedRootPhysicalAddress, &childCloneAddress);
					if (childStatus != VirtualMemoryStatus::Success)
					{
						const VirtualMemoryStatus cleanupStatus = ReleaseClonedPageTableTree(
							cloneAddress, level, clonedRootPhysicalAddress);
						return cleanupStatus == VirtualMemoryStatus::Success ? childStatus : cleanupStatus;
					}
				}
				clone[index] = (entry & ~PhysicalAddressMask) | childCloneAddress;
				continue;
			}

			if (level == 0 || (level == 3 && !IsTableDescriptor(entry)))
			{
				const VirtualMemoryStatus cleanupStatus = ReleaseClonedPageTableTree(
					cloneAddress, level, clonedRootPhysicalAddress);
				return cleanupStatus == VirtualMemoryStatus::Success
					? VirtualMemoryStatus::UnsupportedPageTableStructure
					: cleanupStatus;
			}

			clone[index] = entry & ~(PageAccessUser | PageOwnedUserFrame);
		}

		*clonedPhysicalAddress = cloneAddress;
		return VirtualMemoryStatus::Success;
	}

	VirtualMemoryStatus FreeUserPageTableBranch(UINT64 tablePhysicalAddress, UINTN level)
	{
		auto* table = GetPageTable(tablePhysicalAddress);
		for (UINTN index = 0; index < EntriesPerTable; ++index)
		{
			const UINT64 entry = table[index];
			if ((entry & DescriptorValid) == 0)
				continue;

			if (level < 3)
			{
				if (!IsTableDescriptor(entry))
					return VirtualMemoryStatus::InvalidParameters;

				const UINT64 childAddress = entry & PhysicalAddressMask;
				const VirtualMemoryStatus childStatus = FreeUserPageTableBranch(childAddress, level + 1);
				if (childStatus != VirtualMemoryStatus::Success)
					return childStatus;
				const VirtualMemoryStatus freeStatus = FreePageTable(childAddress);
				if (freeStatus != VirtualMemoryStatus::Success)
					return freeStatus;
				table[index] = 0;
				continue;
			}

			if (!IsTableDescriptor(entry))
				return VirtualMemoryStatus::InvalidParameters;
			if ((entry & PageOwnedUserFrame) != 0 &&
				Kernel::Memory::PageAllocator::FreePages(
					reinterpret_cast<VOID_PTR>(static_cast<UINTN>(entry & PhysicalAddressMask)), 1) !=
				Kernel::Memory::Status::Success)
				return VirtualMemoryStatus::AllocatorFailure;
			table[index] = 0;
		}
		return VirtualMemoryStatus::Success;
	}
}

namespace Kernel::Memory
{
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

	BOOLEAN VirtualMemoryManager::IsValidKernelVirtualRange(const KernelVirtualRange& range)
	{
		if (!range.Valid || range.SlotIndex >= KernelRangeSlotCount)
			return FALSE;
		const KernelRangeSlot& slot = KernelRangeSlots[range.SlotIndex];
		const UINT64 expectedBase = KernelRangeArenaBase +
			static_cast<UINT64>(range.SlotIndex) * KernelRangeSlotPageCount * PageSize;
		return slot.InUse && slot.Generation == range.Generation &&
			slot.UsablePageCount == range.UsablePageCount && range.ReservedBaseAddress == expectedBase;
	}

	UINT64* VirtualMemoryManager::GetUserPageTable(const AddressSpace& addressSpace, UINT64 virtualAddress,
		BOOLEAN create, VirtualMemoryStatus* status)
	{
		const UINTN rootIndex = static_cast<UINTN>((virtualAddress >> 39) & TableIndexMask);
		const UINTN level1Index = static_cast<UINTN>((virtualAddress >> 30) & TableIndexMask);
		const UINTN level2Index = static_cast<UINTN>((virtualAddress >> 21) & TableIndexMask);
		const UINTN level3Index = static_cast<UINTN>((virtualAddress >> 12) & TableIndexMask);
		auto* root = GetPageTable(addressSpace.PageTableRoot);

		BOOLEAN createdLevel1 = FALSE;
		VirtualMemoryStatus childStatus = VirtualMemoryStatus::Success;
		UINT64* level1 = create ? GetOrCreateChildTable(root[rootIndex], createdLevel1, &childStatus) :
			(IsTableDescriptor(root[rootIndex]) ? GetPageTable(root[rootIndex]) : nullptr);
		if (level1 == nullptr)
		{
			*status = create ? childStatus : VirtualMemoryStatus::AddressNotMapped;
			return nullptr;
		}

		BOOLEAN createdLevel2 = FALSE;
		UINT64* level2 = create ? GetOrCreateChildTable(level1[level1Index], createdLevel2, &childStatus) :
			(IsTableDescriptor(level1[level1Index]) ? GetPageTable(level1[level1Index]) : nullptr);
		if (level2 == nullptr)
		{
			if (!ReleaseNewChildTable(root[rootIndex], createdLevel1))
				*status = VirtualMemoryStatus::AllocatorFailure;
			else
				*status = create ? childStatus : VirtualMemoryStatus::AddressNotMapped;
			return nullptr;
		}

		BOOLEAN createdLevel3 = FALSE;
		UINT64* level3 = create ? GetOrCreateChildTable(level2[level2Index], createdLevel3, &childStatus) :
			(IsTableDescriptor(level2[level2Index]) ? GetPageTable(level2[level2Index]) : nullptr);
		if (level3 == nullptr)
		{
			const BOOLEAN releasedLevel2 = ReleaseNewChildTable(level1[level1Index], createdLevel2);
			const BOOLEAN releasedLevel1 = ReleaseNewChildTable(root[rootIndex], createdLevel1);
			*status = releasedLevel2 && releasedLevel1
				? (create ? childStatus : VirtualMemoryStatus::AddressNotMapped)
				: VirtualMemoryStatus::AllocatorFailure;
			return nullptr;
		}

		*status = VirtualMemoryStatus::Success;
		return &level3[level3Index];
	}

	BOOLEAN VirtualMemoryManager::IsValidUserAddressSpace(const AddressSpace& addressSpace)
	{
		const UINT64 expectedBase = static_cast<UINT64>(UserPml4Index) * Pml4EntrySpan +
			(UserUsesPrivateLevel1 ? static_cast<UINT64>(UserLevel1Index) * Level1EntrySpan : 0);
		const UINT64 expectedSize = UserUsesPrivateLevel1 ? Level1EntrySpan : Pml4EntrySpan;
		return addressSpace.IsValid && addressSpace.PageTableRoot != 0 &&
			addressSpace.UserPml4Index == UserPml4Index &&
			addressSpace.UserPml4Index < RootEntryCount &&
			addressSpace.UserLevel1Index == UserLevel1Index &&
			addressSpace.UserUsesPrivateLevel1 == UserUsesPrivateLevel1 &&
			addressSpace.UserAddressBase == expectedBase && addressSpace.UserAddressSize == expectedSize;
	}

	VirtualMemoryStatus VirtualMemoryManager::Initialize(const Kernel::System::Boot::BootInformation* bootInformation)
	{
		Kernel::System::Synchronization::ScopedLock lock(VirtualMemoryLock);
		if (IsInitialized)
			return VirtualMemoryStatus::AlreadyInitialized;
		if (!MyOS::BootProtocol::IsValidHeader(bootInformation) ||
			bootInformation->CpuArchitecture != Kernel::System::Boot::Architecture::Arm64)
			return VirtualMemoryStatus::InvalidBootInformation;

		if ((VmmArm64ReadCurrentEl() & CurrentElMask) != CurrentElEl1 ||
			(VmmArm64ReadSctlr() & SctlrMmuEnable) == 0)
			return VirtualMemoryStatus::UnsupportedHardware;

		const UINT64 tcr = VmmArm64ReadTcr();
		const UINT64 t0Size = tcr & TcrT0SizeMask;
		if (t0Size < TcrT0SizeMinimum || t0Size > TcrT0SizeMaximum ||
			(tcr & TcrTg0Mask) != TcrTg0FourKilobyte ||
			(tcr & (TcrEpd0 | TcrTbi0 | TcrDs)) != 0)
			return VirtualMemoryStatus::UnsupportedPagingMode;
		const UINTN virtualAddressBits = static_cast<UINTN>(64 - t0Size);
		RootEntryCount = static_cast<UINTN>(1ull << (virtualAddressBits - 39));

		UINT64 physicalAddressBits = 0;
		switch ((tcr & TcrIpsMask) >> 32)
		{
		case 0: physicalAddressBits = 32; break;
		case 1: physicalAddressBits = 36; break;
		case 2: physicalAddressBits = 40; break;
		case 3: physicalAddressBits = 42; break;
		case 4: physicalAddressBits = 44; break;
		case 5: physicalAddressBits = 48; break;
		default: return VirtualMemoryStatus::UnsupportedHardware;
		}
		PhysicalAddressMask = ((1ull << physicalAddressBits) - 1) & 0x0000FFFFFFFFF000ull;

		const UINT64 mair = VmmArm64ReadMair();
		BOOLEAN foundNormalMemoryAttribute = FALSE;
		BOOLEAN foundDeviceNgnRnE = FALSE;
		BOOLEAN foundDeviceNgnRE = FALSE;
		UINT8 deviceNgnREIndex = 0;
		for (UINT8 index = 0; index < 8; ++index)
		{
			const UINT8 attribute = static_cast<UINT8>((mair >> (index * 8)) & 0xFFu);
			if (attribute == 0xFFu && !foundNormalMemoryAttribute)
			{
				NormalMemoryAttributeIndex = index;
				foundNormalMemoryAttribute = TRUE;
			}
			if (attribute == 0x00u && !foundDeviceNgnRnE)
			{
				DeviceMemoryAttributeIndex = index;
				foundDeviceNgnRnE = TRUE;
			}
			else if (attribute == 0x04u && !foundDeviceNgnRE)
			{
				deviceNgnREIndex = index;
				foundDeviceNgnRE = TRUE;
			}
		}
		if (!foundNormalMemoryAttribute)
			return VirtualMemoryStatus::UnsupportedHardware;
		HasDeviceMemoryAttribute = foundDeviceNgnRnE || foundDeviceNgnRE;
		if (!foundDeviceNgnRnE && foundDeviceNgnRE)
			DeviceMemoryAttributeIndex = deviceNgnREIndex;

		const UINT64 bootRoot = VmmArm64ReadTtbr0() & PhysicalAddressMask;
		if (bootRoot == 0 || (bootRoot & PageOffsetMask) != 0 || (bootRoot & ~PhysicalAddressMask) != 0 ||
			((bootInformation->Flags & Kernel::System::Boot::BootInformationFlags::HasPageTableRoot) !=
				Kernel::System::Boot::BootInformationFlags::None && bootInformation->PageTableRoot != bootRoot))
			return VirtualMemoryStatus::InvalidBootInformation;

		UINT64 clonedKernelRootAddress = 0;
		const VirtualMemoryStatus cloneStatus = ClonePageTableTree(
			bootRoot, 0, bootRoot, 0, &clonedKernelRootAddress);
		if (cloneStatus != VirtualMemoryStatus::Success)
			return cloneStatus;

		auto* kernelRoot = GetPageTable(clonedKernelRootAddress);
		BOOLEAN foundUserRange = FALSE;
		for (INTN index = static_cast<INTN>(RootEntryCount) - 1; index > 0; --index)
		{
			if ((kernelRoot[index] & DescriptorValid) == 0)
			{
				UserPml4Index = static_cast<UINTN>(index);
				UserLevel1Index = 0;
				UserUsesPrivateLevel1 = FALSE;
				foundUserRange = TRUE;
				break;
			}
		}
		for (INTN rootIndex = static_cast<INTN>(RootEntryCount) - 1; !foundUserRange && rootIndex >= 0;
			--rootIndex)
		{
			const UINT64 rootEntry = kernelRoot[rootIndex];
			if (!IsTableDescriptor(rootEntry) || (rootEntry & PageAccessUser) != 0)
				continue;
			auto* level1 = GetPageTable(rootEntry);
			const INTN firstLevel1Index = rootIndex == 0 ? 1 : 0;
			for (INTN level1Index = static_cast<INTN>(EntriesPerTable) - 1;
				level1Index >= firstLevel1Index; --level1Index)
			{
				if ((level1[level1Index] & DescriptorValid) != 0)
					continue;
				UserPml4Index = static_cast<UINTN>(rootIndex);
				UserLevel1Index = static_cast<UINT16>(level1Index);
				UserUsesPrivateLevel1 = TRUE;
				foundUserRange = TRUE;
				break;
			}
		}
		if (!foundUserRange)
		{
			const VirtualMemoryStatus releaseStatus = ReleaseClonedPageTableTree(
				clonedKernelRootAddress, 0, clonedKernelRootAddress);
			return releaseStatus == VirtualMemoryStatus::Success
				? VirtualMemoryStatus::NoUserAddressRange
				: releaseStatus;
		}
		VirtualMemoryStatus kernelRangeStatus = InitializeKernelRangeArena(kernelRoot);
		if (kernelRangeStatus == VirtualMemoryStatus::KernelRangeUnavailable && !UserUsesPrivateLevel1)
		{
			auto* privateUserLevel1 = AllocatePageTable();
			if (privateUserLevel1 == nullptr)
				kernelRangeStatus = VirtualMemoryStatus::OutOfMemory;
			else
			{
				kernelRoot[UserPml4Index] = static_cast<UINT64>(reinterpret_cast<UINTN>(privateUserLevel1)) |
					DescriptorTypeMask | TablePrivilegedExecuteNever;
				for (INTN level1Index = static_cast<INTN>(EntriesPerTable) - 1; level1Index >= 0; --level1Index)
				{
					if ((privateUserLevel1[level1Index] & DescriptorValid) != 0)
						continue;
					UserLevel1Index = static_cast<UINT16>(level1Index);
					UserUsesPrivateLevel1 = TRUE;
					break;
				}
				kernelRangeStatus = UserUsesPrivateLevel1
					? InitializeKernelRangeArena(kernelRoot) : VirtualMemoryStatus::NoUserAddressRange;
			}
		}
		if (kernelRangeStatus != VirtualMemoryStatus::Success)
		{
			const VirtualMemoryStatus releaseStatus = ReleaseClonedPageTableTree(
				clonedKernelRootAddress, 0, clonedKernelRootAddress);
			return releaseStatus == VirtualMemoryStatus::Success ? kernelRangeStatus : releaseStatus;
		}

		KernelRootPhysicalAddress = clonedKernelRootAddress;
		VmmArm64SwitchTtbr0(KernelRootPhysicalAddress);
		IsInitialized = TRUE;
		return VirtualMemoryStatus::Success;
	}

	VirtualMemoryStatus VirtualMemoryManager::CreateAddressSpace(AddressSpace& addressSpace)
	{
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
			root[index] = kernelRoot[index];
		if (UserUsesPrivateLevel1)
		{
			const UINT64 rootEntry = root[UserPml4Index];
			if (!IsTableDescriptor(rootEntry))
			{
				const VirtualMemoryStatus freeStatus = FreePageTable(
					static_cast<UINT64>(reinterpret_cast<UINTN>(root)));
				return freeStatus == VirtualMemoryStatus::Success
					? VirtualMemoryStatus::InvalidBootInformation : freeStatus;
			}
			auto* privateLevel1 = AllocatePageTable();
			if (privateLevel1 == nullptr)
			{
				const VirtualMemoryStatus freeStatus = FreePageTable(
					static_cast<UINT64>(reinterpret_cast<UINTN>(root)));
				return freeStatus == VirtualMemoryStatus::Success
					? VirtualMemoryStatus::OutOfMemory : freeStatus;
			}
			const auto* kernelLevel1 = GetPageTable(rootEntry);
			for (UINTN index = 0; index < EntriesPerTable; ++index)
				privateLevel1[index] = kernelLevel1[index];
			root[UserPml4Index] = (rootEntry & ~PhysicalAddressMask) |
				static_cast<UINT64>(reinterpret_cast<UINTN>(privateLevel1));
		}

		addressSpace.PageTableRoot = static_cast<UINT64>(reinterpret_cast<UINTN>(root));
		addressSpace.UserPml4Index = static_cast<UINT16>(UserPml4Index);
		addressSpace.UserLevel1Index = UserLevel1Index;
		addressSpace.UserUsesPrivateLevel1 = UserUsesPrivateLevel1;
		addressSpace.UserAddressBase = static_cast<UINT64>(UserPml4Index) * Pml4EntrySpan +
			(UserUsesPrivateLevel1 ? static_cast<UINT64>(UserLevel1Index) * Level1EntrySpan : 0);
		addressSpace.UserAddressSize = UserUsesPrivateLevel1 ? Level1EntrySpan : Pml4EntrySpan;
		addressSpace.Generation = NextAddressSpaceGeneration++;
		if (NextAddressSpaceGeneration == 0)
			NextAddressSpaceGeneration = 1;
		addressSpace.IsValid = TRUE;
		return VirtualMemoryStatus::Success;
	}

	VirtualMemoryStatus VirtualMemoryManager::DestroyAddressSpace(AddressSpace& addressSpace)
	{
		Kernel::System::Synchronization::ScopedLock lock(VirtualMemoryLock);
		if (!IsInitialized)
			return VirtualMemoryStatus::NotInitialized;
		if (!IsValidUserAddressSpace(addressSpace))
			return VirtualMemoryStatus::InvalidParameters;
		if (GetCurrentRoot() == addressSpace.PageTableRoot)
			return VirtualMemoryStatus::AddressSpaceActive;

		auto* root = GetPageTable(addressSpace.PageTableRoot);
		const UINT64 userBranchEntry = root[UserPml4Index];
		if (addressSpace.UserUsesPrivateLevel1)
		{
			if (!IsTableDescriptor(userBranchEntry))
				return VirtualMemoryStatus::InvalidParameters;
			auto* privateLevel1 = GetPageTable(userBranchEntry);
			const UINT64 userBranch = privateLevel1[UserLevel1Index];
			if ((userBranch & DescriptorValid) != 0)
			{
				if (!IsTableDescriptor(userBranch))
					return VirtualMemoryStatus::InvalidParameters;
				const VirtualMemoryStatus branchStatus = FreeUserPageTableBranch(
					userBranch & PhysicalAddressMask, 2);
				if (branchStatus != VirtualMemoryStatus::Success)
					return branchStatus;
				privateLevel1[UserLevel1Index] = 0;
				const VirtualMemoryStatus branchFreeStatus = FreePageTable(userBranch);
				if (branchFreeStatus != VirtualMemoryStatus::Success)
				{
					privateLevel1[UserLevel1Index] = userBranch;
					return branchFreeStatus;
				}
			}
			root[UserPml4Index] = 0;
			const VirtualMemoryStatus privateLevel1FreeStatus = FreePageTable(userBranchEntry);
			if (privateLevel1FreeStatus != VirtualMemoryStatus::Success)
			{
				root[UserPml4Index] = userBranchEntry;
				return privateLevel1FreeStatus;
			}
		}
		else if ((userBranchEntry & DescriptorValid) != 0)
		{
			if (!IsTableDescriptor(userBranchEntry))
				return VirtualMemoryStatus::InvalidParameters;
			const UINT64 branchAddress = userBranchEntry & PhysicalAddressMask;
			const VirtualMemoryStatus branchStatus = FreeUserPageTableBranch(branchAddress, 1);
			if (branchStatus != VirtualMemoryStatus::Success)
				return branchStatus;
			root[UserPml4Index] = 0;
			const VirtualMemoryStatus branchFreeStatus = FreePageTable(branchAddress);
			if (branchFreeStatus != VirtualMemoryStatus::Success)
			{
				root[UserPml4Index] = userBranchEntry;
				return branchFreeStatus;
			}
		}

		const VirtualMemoryStatus rootStatus = FreePageTable(addressSpace.PageTableRoot);
		if (rootStatus != VirtualMemoryStatus::Success)
			return rootStatus;

		addressSpace.PageTableRoot = 0;
		addressSpace.UserAddressBase = 0;
		addressSpace.UserAddressSize = 0;
		addressSpace.UserPml4Index = 0;
		addressSpace.UserLevel1Index = 0;
		addressSpace.UserUsesPrivateLevel1 = FALSE;
		addressSpace.Generation = 0;
		addressSpace.IsValid = FALSE;
		return VirtualMemoryStatus::Success;
	}

	VirtualMemoryStatus VirtualMemoryManager::MapUserPage(AddressSpace& addressSpace, UINT64 virtualAddress,
		UserPage&& page, PagePermissions permissions)
	{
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
		if ((*pageEntry & DescriptorValid) != 0)
			return VirtualMemoryStatus::AddressAlreadyMapped;

		UINT64 entry = physicalAddress | DescriptorTypeMask | PageOwnedUserFrame | PageAccessUser |
			PageShareabilityInner | PageAccessFlag | PageNotGlobal | PagePrivilegedExecuteNever |
			(static_cast<UINT64>(NormalMemoryAttributeIndex) << 2);
		if ((permissionBits & static_cast<UINT8>(PagePermissions::Writable)) == 0)
			entry |= PageAccessReadOnly;
		if ((permissionBits & static_cast<UINT8>(PagePermissions::Executable)) == 0)
			entry |= PageUserExecuteNever;
		else
			VmmArm64CleanDataCache(physicalAddress);

		*pageEntry = entry;
		const UINT64 currentRoot = GetCurrentRoot();
		const BOOLEAN isExecutable =
			(permissionBits & static_cast<UINT8>(PagePermissions::Executable)) != 0;
		if (currentRoot == addressSpace.PageTableRoot)
			VmmArm64InvalidatePage(virtualAddress);
		if (isExecutable)
		{
			if (currentRoot != addressSpace.PageTableRoot)
				VmmArm64SwitchTtbr0(addressSpace.PageTableRoot);
			VmmArm64InvalidateInstructionCache(virtualAddress);
			if (currentRoot != addressSpace.PageTableRoot)
				VmmArm64SwitchTtbr0(currentRoot);
		}
		page.Address = nullptr;
		return VirtualMemoryStatus::Success;
	}

	VirtualMemoryStatus VirtualMemoryManager::UnmapUserPage(AddressSpace& addressSpace, UINT64 virtualAddress)
	{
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
		if ((*pageEntry & DescriptorValid) == 0)
			return VirtualMemoryStatus::AddressNotMapped;

		const UINT64 unmappedEntry = *pageEntry;
		*pageEntry = 0;
		const BOOLEAN isActive = GetCurrentRoot() == addressSpace.PageTableRoot;
		if (isActive)
			VmmArm64InvalidatePage(virtualAddress);

		const BOOLEAN pageFreeFailed = (unmappedEntry & PageOwnedUserFrame) != 0 &&
			Kernel::Memory::PageAllocator::FreePages(
				reinterpret_cast<VOID_PTR>(static_cast<UINTN>(unmappedEntry & PhysicalAddressMask)), 1) !=
			Kernel::Memory::Status::Success;

		auto* root = GetPageTable(addressSpace.PageTableRoot);
		const UINTN rootIndex = static_cast<UINTN>((virtualAddress >> 39) & TableIndexMask);
		const UINTN level1Index = static_cast<UINTN>((virtualAddress >> 30) & TableIndexMask);
		const UINTN level2Index = static_cast<UINTN>((virtualAddress >> 21) & TableIndexMask);
		auto* level1 = GetPageTable(root[rootIndex]);
		auto* level2 = GetPageTable(level1[level1Index]);

		VirtualMemoryStatus cleanupStatus = ReleaseEmptyChildTable(level2[level2Index], virtualAddress, isActive);
		if (cleanupStatus == VirtualMemoryStatus::Success)
			cleanupStatus = ReleaseEmptyChildTable(level1[level1Index], virtualAddress, isActive);
		if (cleanupStatus == VirtualMemoryStatus::Success && !addressSpace.UserUsesPrivateLevel1)
			cleanupStatus = ReleaseEmptyChildTable(root[rootIndex], virtualAddress, isActive);

		if (pageFreeFailed)
			return VirtualMemoryStatus::AllocatorFailure;
		return cleanupStatus;
	}

	VirtualMemoryStatus VirtualMemoryManager::GetUserPagePermissions(const AddressSpace& addressSpace,
		UINT64 virtualAddress, PagePermissions* permissions)
	{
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
		if ((*pageEntry & DescriptorValid) == 0)
			return VirtualMemoryStatus::AddressNotMapped;
		if ((*pageEntry & (PageAccessUser | PageOwnedUserFrame)) != (PageAccessUser | PageOwnedUserFrame))
			return VirtualMemoryStatus::InvalidParameters;

		UINT8 permissionBits = 0;
		if ((*pageEntry & PageAccessReadOnly) == 0)
			permissionBits |= static_cast<UINT8>(PagePermissions::Writable);
		if ((*pageEntry & PageUserExecuteNever) == 0)
			permissionBits |= static_cast<UINT8>(PagePermissions::Executable);
		*permissions = static_cast<PagePermissions>(permissionBits);
		return VirtualMemoryStatus::Success;
	}

	VirtualMemoryStatus VirtualMemoryManager::ProtectUserPageRange(AddressSpace& addressSpace,
		UINT64 baseAddress, UINTN pageCount, PagePermissions permissions)
	{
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
			if ((*pageEntry & DescriptorValid) == 0)
				return VirtualMemoryStatus::AddressNotMapped;
			if ((*pageEntry & (PageAccessUser | PageOwnedUserFrame)) != (PageAccessUser | PageOwnedUserFrame))
				return VirtualMemoryStatus::InvalidParameters;
		}

		const BOOLEAN isActive = GetCurrentRoot() == addressSpace.PageTableRoot;
		for (UINTN pageIndex = 0; pageIndex < pageCount; ++pageIndex)
		{
			const UINT64 virtualAddress = baseAddress + static_cast<UINT64>(pageIndex) * PageSize;
			VirtualMemoryStatus tableStatus = VirtualMemoryStatus::Success;
			UINT64* pageEntry = GetUserPageTable(addressSpace, virtualAddress, FALSE, &tableStatus);
			const UINT64 physicalAddress = *pageEntry & PhysicalAddressMask;
			if ((permissionBits & static_cast<UINT8>(PagePermissions::Executable)) != 0)
				VmmArm64CleanDataCache(physicalAddress);
			UINT64 updatedEntry = *pageEntry & ~(PageAccessReadOnly | PageUserExecuteNever);
			if ((permissionBits & static_cast<UINT8>(PagePermissions::Writable)) == 0)
				updatedEntry |= PageAccessReadOnly;
			if ((permissionBits & static_cast<UINT8>(PagePermissions::Executable)) == 0)
				updatedEntry |= PageUserExecuteNever;
			*pageEntry = updatedEntry;
			if (isActive)
				VmmArm64InvalidatePage(virtualAddress);
			if ((permissionBits & static_cast<UINT8>(PagePermissions::Executable)) != 0)
				VmmArm64InvalidateInstructionCache(virtualAddress);
		}
		return VirtualMemoryStatus::Success;
	}

	VirtualMemoryStatus VirtualMemoryManager::TranslateUserAddress(const AddressSpace& addressSpace,
		UINT64 virtualAddress, UINT64* physicalAddress)
	{
		Kernel::System::Synchronization::ScopedLock lock(VirtualMemoryLock);
		if (!IsInitialized)
			return VirtualMemoryStatus::NotInitialized;
		if (!IsValidUserAddressSpace(addressSpace) || physicalAddress == nullptr)
			return VirtualMemoryStatus::InvalidParameters;
		if (virtualAddress < addressSpace.UserAddressBase ||
			virtualAddress - addressSpace.UserAddressBase >= addressSpace.UserAddressSize)
			return VirtualMemoryStatus::AddressOutOfRange;

		const auto* root = GetPageTable(addressSpace.PageTableRoot);
		const UINTN rootIndex = static_cast<UINTN>((virtualAddress >> 39) & TableIndexMask);
		const UINTN level1Index = static_cast<UINTN>((virtualAddress >> 30) & TableIndexMask);
		const UINTN level2Index = static_cast<UINTN>((virtualAddress >> 21) & TableIndexMask);
		const UINTN level3Index = static_cast<UINTN>((virtualAddress >> 12) & TableIndexMask);
		const UINT64 rootEntry = root[rootIndex];
		if (!IsTableDescriptor(rootEntry))
			return VirtualMemoryStatus::AddressNotMapped;

		const auto* level1 = GetPageTable(rootEntry);
		const UINT64 level1Entry = level1[level1Index];
		if ((level1Entry & DescriptorValid) == 0)
			return VirtualMemoryStatus::AddressNotMapped;
		if (!IsTableDescriptor(level1Entry))
		{
			if ((level1Entry & PageAccessUser) == 0)
				return VirtualMemoryStatus::AddressNotMapped;
			const UINT64 largePageMask = (1ull << 30) - 1;
			*physicalAddress = (level1Entry & PhysicalAddressMask & ~largePageMask) |
				(virtualAddress & largePageMask);
			return VirtualMemoryStatus::Success;
		}

		const auto* level2 = GetPageTable(level1Entry);
		const UINT64 level2Entry = level2[level2Index];
		if ((level2Entry & DescriptorValid) == 0)
			return VirtualMemoryStatus::AddressNotMapped;
		if (!IsTableDescriptor(level2Entry))
		{
			if ((level2Entry & PageAccessUser) == 0)
				return VirtualMemoryStatus::AddressNotMapped;
			const UINT64 largePageMask = (1ull << 21) - 1;
			*physicalAddress = (level2Entry & PhysicalAddressMask & ~largePageMask) |
				(virtualAddress & largePageMask);
			return VirtualMemoryStatus::Success;
		}

		const auto* level3 = GetPageTable(level2Entry);
		const UINT64 level3Entry = level3[level3Index];
		if (!IsTableDescriptor(level3Entry) || (level3Entry & PageAccessUser) == 0)
			return VirtualMemoryStatus::AddressNotMapped;
		*physicalAddress = (level3Entry & PhysicalAddressMask) | (virtualAddress & PageOffsetMask);
		return VirtualMemoryStatus::Success;
	}

	VirtualMemoryStatus VirtualMemoryManager::TranslateKernelAddress(UINT64 virtualAddress,
		UINT64* physicalAddress)
	{
		if (physicalAddress == nullptr)
			return VirtualMemoryStatus::InvalidParameters;
		*physicalAddress = 0;
		Kernel::System::Synchronization::ScopedLock lock(VirtualMemoryLock);
		if (!IsInitialized)
			return VirtualMemoryStatus::NotInitialized;
		if (virtualAddress >= static_cast<UINT64>(RootEntryCount) * Pml4EntrySpan)
			return VirtualMemoryStatus::AddressOutOfRange;

		const UINTN rootIndex = static_cast<UINTN>((virtualAddress >> 39) & TableIndexMask);
		const UINTN level1Index = static_cast<UINTN>((virtualAddress >> 30) & TableIndexMask);
		const UINTN level2Index = static_cast<UINTN>((virtualAddress >> 21) & TableIndexMask);
		const UINTN level3Index = static_cast<UINTN>((virtualAddress >> 12) & TableIndexMask);
		const auto* root = GetPageTable(KernelRootPhysicalAddress);
		const UINT64 rootEntry = root[rootIndex];
		if (!IsTableDescriptor(rootEntry) || (rootEntry & PageAccessUser) != 0)
			return VirtualMemoryStatus::AddressNotMapped;

		const auto* level1 = GetPageTable(rootEntry);
		const UINT64 level1Entry = level1[level1Index];
		if ((level1Entry & DescriptorValid) == 0 || (level1Entry & PageAccessUser) != 0)
			return VirtualMemoryStatus::AddressNotMapped;
		if (!IsTableDescriptor(level1Entry))
		{
			const UINT64 largePageMask = Level1EntrySpan - 1;
			*physicalAddress = (level1Entry & PhysicalAddressMask & ~largePageMask) |
				(virtualAddress & largePageMask);
			return VirtualMemoryStatus::Success;
		}

		const auto* level2 = GetPageTable(level1Entry);
		const UINT64 level2Entry = level2[level2Index];
		if ((level2Entry & DescriptorValid) == 0 || (level2Entry & PageAccessUser) != 0)
			return VirtualMemoryStatus::AddressNotMapped;
		if (!IsTableDescriptor(level2Entry))
		{
			const UINT64 largePageMask = (1ull << 21) - 1;
			*physicalAddress = (level2Entry & PhysicalAddressMask & ~largePageMask) |
				(virtualAddress & largePageMask);
			return VirtualMemoryStatus::Success;
		}

		const auto* level3 = GetPageTable(level2Entry);
		const UINT64 level3Entry = level3[level3Index];
		if (!IsTableDescriptor(level3Entry) || (level3Entry & PageAccessUser) != 0)
			return VirtualMemoryStatus::AddressNotMapped;
		*physicalAddress = (level3Entry & PhysicalAddressMask) | (virtualAddress & PageOffsetMask);
		return VirtualMemoryStatus::Success;
	}

	extern "C" BOOLEAN VmmArm64IsDeviceMemoryRange(UINT64 virtualAddress, UINT64 byteCount)
	{
		if (byteCount == 0 || byteCount > 2 * PageSize ||
			virtualAddress > ~static_cast<UINT64>(0) - (byteCount - 1))
			return FALSE;

		Kernel::System::Synchronization::ScopedLock lock(VirtualMemoryLock);
		if (!IsInitialized)
			return FALSE;

		const UINT64 lastAddress = virtualAddress + byteCount - 1;
		const UINT64 firstPage = virtualAddress & ~PageOffsetMask;
		const UINT64 lastPage = lastAddress & ~PageOffsetMask;
		const UINT64 kernelAddressLimit = static_cast<UINT64>(RootEntryCount) * Pml4EntrySpan;
		const UINT64 mair = VmmArm64ReadMair();
		for (UINT64 page = firstPage;; page += PageSize)
		{
			if (page >= kernelAddressLimit)
				return FALSE;

			const UINTN rootIndex = static_cast<UINTN>((page >> 39) & TableIndexMask);
			const UINTN level1Index = static_cast<UINTN>((page >> 30) & TableIndexMask);
			const UINTN level2Index = static_cast<UINTN>((page >> 21) & TableIndexMask);
			const UINTN level3Index = static_cast<UINTN>((page >> 12) & TableIndexMask);
			const auto* root = GetPageTable(KernelRootPhysicalAddress);
			const UINT64 rootEntry = root[rootIndex];
			if (!IsTableDescriptor(rootEntry) || (rootEntry & PageAccessUser) != 0)
				return FALSE;

			const auto* level1 = GetPageTable(rootEntry);
			const UINT64 level1Entry = level1[level1Index];
			if ((level1Entry & DescriptorValid) == 0 || (level1Entry & PageAccessUser) != 0)
				return FALSE;
			UINT64 mappingDescriptor = level1Entry;
			if (IsTableDescriptor(level1Entry))
			{
				const auto* level2 = GetPageTable(level1Entry);
				const UINT64 level2Entry = level2[level2Index];
				if ((level2Entry & DescriptorValid) == 0 || (level2Entry & PageAccessUser) != 0)
					return FALSE;
				mappingDescriptor = level2Entry;
				if (IsTableDescriptor(level2Entry))
				{
					const auto* level3 = GetPageTable(level2Entry);
					mappingDescriptor = level3[level3Index];
					if (!IsTableDescriptor(mappingDescriptor) ||
						(mappingDescriptor & PageAccessUser) != 0)
						return FALSE;
				}
			}

			const UINTN attributeIndex = static_cast<UINTN>((mappingDescriptor >> 2) & 7);
			const UINT8 memoryAttribute = static_cast<UINT8>((mair >> (attributeIndex * 8)) & 0xFF);
			if ((memoryAttribute & 0xF3) != 0)
				return FALSE;
			if (page == lastPage)
				return TRUE;
			if (page > ~static_cast<UINT64>(0) - PageSize)
				return FALSE;
		}
	}

	VirtualMemoryStatus VirtualMemoryManager::GetKernelPagePermissions(UINT64 virtualAddress,
		PagePermissions* permissions)
	{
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
		if ((*pageEntry & DescriptorValid) == 0 || (*pageEntry & PageAccessUser) != 0)
			return VirtualMemoryStatus::AddressNotMapped;

		UINT8 permissionBits = 0;
		if ((*pageEntry & PageAccessReadOnly) == 0)
			permissionBits |= static_cast<UINT8>(PagePermissions::Writable);
		if ((*pageEntry & PagePrivilegedExecuteNever) == 0)
			permissionBits |= static_cast<UINT8>(PagePermissions::Executable);
		*permissions = static_cast<PagePermissions>(permissionBits);
		return VirtualMemoryStatus::Success;
	}

	VirtualMemoryStatus VirtualMemoryManager::ReserveKernelVirtualRange(UINTN usablePageCount,
		KernelVirtualRange& range)
	{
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
	}

	VirtualMemoryStatus VirtualMemoryManager::MapKernelPage(KernelVirtualRange& range, UINTN pageIndex,
		UINT64 physicalAddress, PagePermissions permissions, KernelPageMemoryType memoryType)
	{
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
		if (memoryType == KernelPageMemoryType::Device && !HasDeviceMemoryAttribute)
			return VirtualMemoryStatus::UnsupportedHardware;

		KernelRangeSlot& slot = KernelRangeSlots[range.SlotIndex];
		const UINT64 bitmapMask = 1ull << (pageIndex % 64);
		UINT64& bitmapWord = slot.MappedPages[pageIndex / 64];
		if ((bitmapWord & bitmapMask) != 0)
			return VirtualMemoryStatus::AddressAlreadyMapped;

		const UINT64 virtualAddress = range.ReservedBaseAddress + (pageIndex + 1) * PageSize;
		VirtualMemoryStatus tableStatus = VirtualMemoryStatus::Success;
		UINT64* pageEntry = GetKernelPageTableEntry(virtualAddress, TRUE, &tableStatus);
		if (pageEntry == nullptr)
			return tableStatus;
		if ((*pageEntry & DescriptorValid) != 0)
			return VirtualMemoryStatus::AddressAlreadyMapped;

		const UINT64 shareability = memoryType == KernelPageMemoryType::Device
			? PageShareabilityOuter : PageShareabilityInner;
		const UINT8 attributeIndex = memoryType == KernelPageMemoryType::Device
			? DeviceMemoryAttributeIndex : NormalMemoryAttributeIndex;
		UINT64 entry = physicalAddress | DescriptorTypeMask | shareability | PageAccessFlag |
			PagePrivilegedExecuteNever | PageUserExecuteNever |
			(static_cast<UINT64>(attributeIndex) << 2);
		if ((permissionBits & static_cast<UINT8>(PagePermissions::Writable)) == 0)
			entry |= PageAccessReadOnly;
		*pageEntry = entry;
		bitmapWord |= bitmapMask;
		VmmArm64InvalidatePage(virtualAddress);
		return VirtualMemoryStatus::Success;
	}

	VirtualMemoryStatus VirtualMemoryManager::UnmapKernelPage(KernelVirtualRange& range, UINTN pageIndex)
	{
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

		const UINT64 virtualAddress = range.ReservedBaseAddress + (pageIndex + 1) * PageSize;
		VirtualMemoryStatus tableStatus = VirtualMemoryStatus::Success;
		UINT64* pageEntry = GetKernelPageTableEntry(virtualAddress, FALSE, &tableStatus);
		if (pageEntry == nullptr)
			return tableStatus;
		if ((*pageEntry & DescriptorValid) == 0 || (*pageEntry & PageAccessUser) != 0 ||
			(*pageEntry & PageOwnedUserFrame) != 0)
			return VirtualMemoryStatus::InvalidParameters;

		*pageEntry = 0;
		bitmapWord &= ~bitmapMask;
		VmmArm64InvalidatePage(virtualAddress);

		auto* root = GetPageTable(KernelRootPhysicalAddress);
		const UINTN rootIndex = static_cast<UINTN>((virtualAddress >> 39) & TableIndexMask);
		const UINTN level1Index = static_cast<UINTN>((virtualAddress >> 30) & TableIndexMask);
		const UINTN level2Index = static_cast<UINTN>((virtualAddress >> 21) & TableIndexMask);
		auto* level1 = GetPageTable(root[rootIndex]);
		auto* level2 = GetPageTable(level1[level1Index]);
		return ReleaseEmptyChildTable(level2[level2Index], virtualAddress, TRUE);
	}

	VirtualMemoryStatus VirtualMemoryManager::ReleaseKernelVirtualRange(KernelVirtualRange& range)
	{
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
	}

	KernelStackStatus KernelStack::Allocate(UINTN sizeBytes, UINTN alignmentBytes)
	{
		if (sizeBytes == 0 || alignmentBytes < 16 ||
			(alignmentBytes & (alignmentBytes - 1)) != 0 || alignmentBytes > VirtualMemoryPageSize)
			return KernelStackStatus::InvalidParameters;
		if (VirtualRange.IsValid() || PhysicalPages != nullptr || PageCount != 0 || MappedPageCount != 0 ||
			ExecutionContextReferenceCount != 0)
			return KernelStackStatus::AlreadyAllocated;
		if (sizeBytes > static_cast<UINTN>(-1) - (VirtualMemoryPageSize - 1))
			return KernelStackStatus::InvalidParameters;

		const UINTN pageCount = (sizeBytes + VirtualMemoryPageSize - 1) / VirtualMemoryPageSize;
		if (pageCount > KernelRangeMaximumPageCount || pageCount > static_cast<UINTN>(-1) / sizeof(UINT64))
			return KernelStackStatus::InvalidParameters;
		const VirtualMemoryStatus reserveStatus =
			VirtualMemoryManager::ReserveKernelVirtualRange(pageCount, VirtualRange);
		if (reserveStatus != VirtualMemoryStatus::Success)
			return MapKernelStackStatus(reserveStatus);

		PhysicalPages = static_cast<UINT64*>(Kernel::Memory::KernelHeapAllocator::AllocateZeroed(
			pageCount * sizeof(UINT64)));
		if (PhysicalPages == nullptr)
		{
			const KernelStackStatus allocationStatus =
				Kernel::Memory::KernelHeapAllocator::GetLastStatus() == Kernel::Memory::Status::NotInitialized
				? KernelStackStatus::NotInitialized : KernelStackStatus::OutOfMemory;
			return VirtualMemoryManager::ReleaseKernelVirtualRange(VirtualRange) == VirtualMemoryStatus::Success
				? allocationStatus : KernelStackStatus::MappingFailure;
		}
		PageCount = pageCount;
		RequestedSize = sizeBytes;
		Alignment = alignmentBytes;

		for (UINTN pageIndex = 0; pageIndex < PageCount; ++pageIndex)
		{
			VOID_PTR physicalPage = Kernel::Memory::PageAllocator::AllocatePagesZeroed(1);
			if (physicalPage == nullptr)
			{
				const KernelStackStatus allocationStatus =
					Kernel::Memory::PageAllocator::GetLastStatus() == Kernel::Memory::Status::NotInitialized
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
			if (PhysicalPages[pageIndex] != 0 && Kernel::Memory::PageAllocator::FreePages(
				reinterpret_cast<VOID_PTR>(static_cast<UINTN>(PhysicalPages[pageIndex])), 1) !=
				Kernel::Memory::Status::Success)
				return KernelStackStatus::AllocatorFailure;
			PhysicalPages[pageIndex] = 0;
			--PageCount;
		}
		if (VirtualRange.IsValid() &&
			VirtualMemoryManager::ReleaseKernelVirtualRange(VirtualRange) != VirtualMemoryStatus::Success)
			return KernelStackStatus::MappingFailure;
		if (PhysicalPages != nullptr)
		{
			if (Kernel::Memory::KernelHeapAllocator::Free(PhysicalPages) != Kernel::Memory::Status::Success)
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

	VirtualMemoryStatus VirtualMemoryManager::SwitchAddressSpace(const AddressSpace& addressSpace)
	{
		Kernel::System::Synchronization::ScopedLock lock(VirtualMemoryLock);
		if (!IsInitialized)
			return VirtualMemoryStatus::NotInitialized;
		if (!IsValidUserAddressSpace(addressSpace))
			return VirtualMemoryStatus::InvalidParameters;
		if (GetCurrentRoot() != addressSpace.PageTableRoot)
			VmmArm64SwitchTtbr0(addressSpace.PageTableRoot);
		return VirtualMemoryStatus::Success;
	}

	VirtualMemoryStatus VirtualMemoryManager::SwitchToKernelAddressSpace()
	{
		Kernel::System::Synchronization::ScopedLock lock(VirtualMemoryLock);
		if (!IsInitialized)
			return VirtualMemoryStatus::NotInitialized;
		if (GetCurrentRoot() != KernelRootPhysicalAddress)
			VmmArm64SwitchTtbr0(KernelRootPhysicalAddress);
		return VirtualMemoryStatus::Success;
	}

	UINT64 VirtualMemoryManager::GetCurrentPageTableRoot()
	{
		return IsInitialized ? GetCurrentRoot() : 0;
	}

	UINT64 VirtualMemoryManager::GetKernelPageTableRoot()
	{
		return KernelRootPhysicalAddress;
	}
}

#endif
