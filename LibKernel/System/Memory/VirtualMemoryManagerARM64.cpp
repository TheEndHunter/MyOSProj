#include <System/Memory/VirtualMemoryManager.h>
#include <System/Synchronization/SpinLock.h>

#if defined(KERNEL_ARCH_ARM64)

extern "C" UINT64 VmmArm64ReadCurrentEl();
extern "C" UINT64 VmmArm64ReadTtbr0();
extern "C" UINT64 VmmArm64ReadTcr();
extern "C" UINT64 VmmArm64ReadMair();
extern "C" UINT64 VmmArm64ReadSctlr();
extern "C" VOID VmmArm64SwitchTtbr0(UINT64 rootPhysicalAddress);
extern "C" VOID VmmArm64InvalidatePage(UINT64 virtualAddress);
extern "C" VOID VmmArm64CleanDataCache(UINT64 virtualAddress);
extern "C" VOID VmmArm64InvalidateInstructionCache(UINT64 virtualAddress);

namespace
{
	using Kernel::Memory::PagePermissions;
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
	constexpr UINT64 PageAccessFlag = 1ull << 10;
	constexpr UINT64 PageNotGlobal = 1ull << 11;
	constexpr UINT64 PagePrivilegedExecuteNever = 1ull << 53;
	constexpr UINT64 PageUserExecuteNever = 1ull << 54;
	constexpr UINT64 TablePrivilegedExecuteNever = 1ull << 59;
	constexpr UINT64 TcrT0SizeMask = 0x3Full;
	constexpr UINT64 TcrT0Size48Bit = 16;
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

	Kernel::System::Synchronization::SpinLock VirtualMemoryLock;
	UINT64 KernelRootPhysicalAddress = 0;
	UINT64 PhysicalAddressMask = 0;
	UINT8 UserPml4Index = 0;
	UINT8 NormalMemoryAttributeIndex = 0;
	BOOLEAN IsInitialized = FALSE;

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

		for (UINTN index = 0; index < EntriesPerTable; ++index)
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
					? VirtualMemoryStatus::UnsupportedPagingMode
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
		(void)range;
		return FALSE;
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
		return addressSpace.IsValid && addressSpace.PageTableRoot != 0 &&
			addressSpace.UserPml4Index == UserPml4Index &&
			addressSpace.UserAddressBase == static_cast<UINT64>(UserPml4Index) * Pml4EntrySpan &&
			addressSpace.UserAddressSize == Pml4EntrySpan;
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
		if ((tcr & TcrT0SizeMask) != TcrT0Size48Bit || (tcr & TcrTg0Mask) != TcrTg0FourKilobyte ||
			(tcr & (TcrEpd0 | TcrTbi0 | TcrDs)) != 0)
			return VirtualMemoryStatus::UnsupportedPagingMode;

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
		for (UINT8 index = 0; index < 8; ++index)
		{
			if (((mair >> (index * 8)) & 0xFFu) == 0xFFu)
			{
				NormalMemoryAttributeIndex = index;
				foundNormalMemoryAttribute = TRUE;
				break;
			}
		}
		if (!foundNormalMemoryAttribute)
			return VirtualMemoryStatus::UnsupportedHardware;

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
		for (INTN index = 255; index > 0; --index)
		{
			if ((kernelRoot[index] & DescriptorValid) == 0)
			{
				UserPml4Index = static_cast<UINT8>(index);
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

		addressSpace.PageTableRoot = static_cast<UINT64>(reinterpret_cast<UINTN>(root));
		addressSpace.UserPml4Index = UserPml4Index;
		addressSpace.UserAddressBase = static_cast<UINT64>(UserPml4Index) * Pml4EntrySpan;
		addressSpace.UserAddressSize = Pml4EntrySpan;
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
		if ((userBranchEntry & DescriptorValid) != 0)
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
		if (cleanupStatus == VirtualMemoryStatus::Success)
			cleanupStatus = ReleaseEmptyChildTable(root[rootIndex], virtualAddress, isActive);

		if (pageFreeFailed)
			return VirtualMemoryStatus::AllocatorFailure;
		return cleanupStatus;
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
		(void)virtualAddress;
		(void)physicalAddress;
		return VirtualMemoryStatus::UnsupportedArchitecture;
	}

	VirtualMemoryStatus VirtualMemoryManager::ReserveKernelVirtualRange(UINTN usablePageCount,
		KernelVirtualRange& range)
	{
		(void)usablePageCount;
		(void)range;
		return VirtualMemoryStatus::UnsupportedArchitecture;
	}

	VirtualMemoryStatus VirtualMemoryManager::MapKernelPage(KernelVirtualRange& range, UINTN pageIndex,
		UINT64 physicalAddress, PagePermissions permissions)
	{
		(void)range;
		(void)pageIndex;
		(void)physicalAddress;
		(void)permissions;
		return VirtualMemoryStatus::UnsupportedArchitecture;
	}

	VirtualMemoryStatus VirtualMemoryManager::UnmapKernelPage(KernelVirtualRange& range, UINTN pageIndex)
	{
		(void)range;
		(void)pageIndex;
		return VirtualMemoryStatus::UnsupportedArchitecture;
	}

	VirtualMemoryStatus VirtualMemoryManager::ReleaseKernelVirtualRange(KernelVirtualRange& range)
	{
		(void)range;
		return VirtualMemoryStatus::UnsupportedArchitecture;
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
