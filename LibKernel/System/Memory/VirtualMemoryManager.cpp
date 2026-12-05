#include <System/Memory/VirtualMemoryManager.h>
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

	constexpr UINT64 PageSize = 4096;
	constexpr UINT64 PageOffsetMask = PageSize - 1;
	constexpr UINT64 Pml4IndexMask = 0x1FF;
	constexpr UINT64 EntriesPerTable = 512;
	constexpr UINT64 PageTablePresent = 1ull << 0;
	constexpr UINT64 PageTableWritable = 1ull << 1;
	constexpr UINT64 PageTableUser = 1ull << 2;
	constexpr UINT64 PageTableOwnedUserPage = 1ull << 9;
	constexpr UINT64 PageTableLarge = 1ull << 7;
	constexpr UINT64 PageTableNoExecute = 1ull << 63;
	constexpr UINT64 Cr4FiveLevelPaging = 1ull << 12;
	constexpr UINT64 Cr4ProcessContextIdentifiers = 1ull << 17;
	constexpr UINT64 Cr4PhysicalAddressExtension = 1ull << 5;
	constexpr UINT64 Cr4PageGlobalEnable = 1ull << 7;
	constexpr UINT64 Cr0PagingEnable = 1ull << 31;
	constexpr UINT64 EferLongModeActive = 1ull << 10;
	constexpr UINT64 EferNoExecuteEnable = 1ull << 11;
	constexpr UINT64 CpuidNoExecute = 1u << 20;
	constexpr UINT64 MinimumPhysicalAddressBits = 32;
	constexpr UINT64 MaximumPhysicalAddressBits = 52;
	constexpr UINT64 Pml4EntrySpan = 1ull << 39;

	Kernel::System::Synchronization::SpinLock VirtualMemoryLock;
	UINT64 KernelRootPhysicalAddress = 0;
	UINT64 PhysicalAddressMask = 0;
	UINT8 UserPml4Index = 0;
	BOOLEAN IsInitialized = FALSE;

	UINT64* GetPageTable(UINT64 physicalAddress)
	{
		return reinterpret_cast<UINT64*>(static_cast<UINTN>(physicalAddress & PhysicalAddressMask));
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
