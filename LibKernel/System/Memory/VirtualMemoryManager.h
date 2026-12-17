#pragma once

#include <System/Boot/BootInformation.h>
#include <System/Memory/PageAllocator.h>
#include <TypeDefs.h>

namespace Kernel::Memory
{
	constexpr UINTN VirtualMemoryPageSize = 4096;

	enum class VirtualMemoryStatus : UINT8
	{
		Success,
		UnsupportedArchitecture,
		UnsupportedPagingMode,
		UnsupportedHardware,
		InvalidBootInformation,
		NotInitialized,
		AlreadyInitialized,
		InvalidParameters,
		OutOfMemory,
		NoUserAddressRange,
		AddressOutOfRange,
		AddressAlreadyMapped,
		AddressNotMapped,
		AddressSpaceActive,
		KernelRangeUnavailable,
		KernelRangeStillMapped,
		AllocatorFailure,
		UnsupportedPageTableStructure
	};

	enum class PagePermissions : UINT8
	{
		None = 0,
		Writable = 1u << 0,
		Executable = 1u << 1
	};

	enum class KernelPageMemoryType : UINT8
	{
		Normal,
		Device
	};

	// The reservation owns virtual addresses only; physical-page ownership stays with the caller.
	class KernelVirtualRange
	{
		friend class VirtualMemoryManager;

	public:
		KernelVirtualRange() = default;
		KernelVirtualRange(const KernelVirtualRange&) = delete;
		KernelVirtualRange& operator=(const KernelVirtualRange&) = delete;
		KernelVirtualRange(KernelVirtualRange&& other) noexcept;
		KernelVirtualRange& operator=(KernelVirtualRange&&) = delete;

		UINT64 GetReservedBaseAddress() const;
		UINT64 GetUsableBaseAddress() const;
		UINT64 GetUpperGuardAddress() const;
		UINTN GetUsablePageCount() const;
		BOOLEAN IsValid() const;

	private:
		UINT64 ReservedBaseAddress = 0;
		UINTN UsablePageCount = 0;
		UINT32 SlotIndex = 0;
		UINT32 Generation = 0;
		BOOLEAN Valid = FALSE;
	};

	enum class KernelStackStatus : UINT8
	{
		Success,
		UnsupportedArchitecture,
		NotInitialized,
		InvalidParameters,
		AlreadyAllocated,
		OutOfMemory,
		MappingFailure,
		AllocatorFailure,
		ExecutionContextActive
	};

	class KernelStack
	{
	public:
		KernelStack() = default;
		KernelStack(const KernelStack&) = delete;
		KernelStack& operator=(const KernelStack&) = delete;

		KernelStackStatus Allocate(UINTN sizeBytes, UINTN alignmentBytes = 16);
		KernelStackStatus Release();
		KernelStackStatus RetainForExecutionContext();
		KernelStackStatus ReleaseExecutionContextReference();

		UINT64 GetLowerGuardAddress() const;
		UINT64 GetUsableBaseAddress() const;
		UINT64 GetTopAddress() const;
		UINT64 GetUpperGuardAddress() const;
		UINTN GetRequestedSize() const;
		UINTN GetMappedSize() const;
		UINTN GetAlignment() const;
		UINTN GetExecutionContextReferenceCount() const;
		BOOLEAN IsAllocated() const;
		BOOLEAN HasResources() const;

	private:
		KernelVirtualRange VirtualRange;
		UINT64* PhysicalPages = nullptr;
		UINTN PageCount = 0;
		UINTN MappedPageCount = 0;
		UINTN RequestedSize = 0;
		UINTN Alignment = 0;
		UINTN ExecutionContextReferenceCount = 0;
	};

	constexpr PagePermissions operator|(PagePermissions left, PagePermissions right)
	{
		return static_cast<PagePermissions>(static_cast<UINT8>(left) | static_cast<UINT8>(right));
	}

	class AddressSpace
	{
		friend class VirtualMemoryManager;

	public:
		AddressSpace() = default;
		AddressSpace(const AddressSpace&) = delete;
		AddressSpace& operator=(const AddressSpace&) = delete;

		UINT64 GetUserAddressBase() const;
		UINT64 GetUserAddressSize() const;
		BOOLEAN IsInitialized() const;

	private:
		UINT64 PageTableRoot = 0;
		UINT64 UserAddressBase = 0;
		UINT64 UserAddressSize = 0;
		UINT16 UserPml4Index = 0;
		UINT16 UserLevel1Index = 0;
		BOOLEAN UserUsesPrivateLevel1 = FALSE;
		UINT64 Generation = 0;
		BOOLEAN IsValid = FALSE;
	};

	class UserMemoryRange
	{
		friend class VirtualMemoryManager;

	public:
		UserMemoryRange() = default;
		UserMemoryRange(const UserMemoryRange&) = delete;
		UserMemoryRange& operator=(const UserMemoryRange&) = delete;
		UserMemoryRange(UserMemoryRange&& other) noexcept :
			BaseAddress(other.BaseAddress), LogicalSizeBytes(other.LogicalSizeBytes),
			RoundedSizeBytes(other.RoundedSizeBytes), PageCount(other.PageCount),
			CommittedPageCount(other.CommittedPageCount), AddressSpaceGeneration(other.AddressSpaceGeneration),
			Permissions(other.Permissions), Valid(other.Valid)
		{
			other.Reset();
		}
		UserMemoryRange& operator=(UserMemoryRange&&) = delete;

		UINT64 GetBaseAddress() const { return Valid ? BaseAddress : 0; }
		UINTN GetLogicalSizeBytes() const { return Valid ? LogicalSizeBytes : 0; }
		UINTN GetRoundedSizeBytes() const { return Valid ? RoundedSizeBytes : 0; }
		UINTN GetPageCount() const { return Valid ? PageCount : 0; }
		UINTN GetCommittedPageCount() const { return Valid ? CommittedPageCount : 0; }
		BOOLEAN IsValid() const { return Valid; }

	private:
		void Reset()
		{
			BaseAddress = 0;
			LogicalSizeBytes = 0;
			RoundedSizeBytes = 0;
			PageCount = 0;
			CommittedPageCount = 0;
			AddressSpaceGeneration = 0;
			Permissions = PagePermissions::None;
			Valid = FALSE;
		}

		UINT64 BaseAddress = 0;
		UINTN LogicalSizeBytes = 0;
		UINTN RoundedSizeBytes = 0;
		UINTN PageCount = 0;
		UINTN CommittedPageCount = 0;
		UINT64 AddressSpaceGeneration = 0;
		PagePermissions Permissions = PagePermissions::None;
		BOOLEAN Valid = FALSE;
	};

	class VirtualMemoryManager
	{
	public:
		static VirtualMemoryStatus Initialize(const Kernel::System::Boot::BootInformation* bootInformation);
		static VirtualMemoryStatus CreateAddressSpace(AddressSpace& addressSpace);
		static VirtualMemoryStatus DestroyAddressSpace(AddressSpace& addressSpace);
		static VirtualMemoryStatus MapUserPage(AddressSpace& addressSpace, UINT64 virtualAddress,
			UserPage&& page, PagePermissions permissions);
		static VirtualMemoryStatus UnmapUserPage(AddressSpace& addressSpace, UINT64 virtualAddress);
		static VirtualMemoryStatus CommitUserRange(AddressSpace& addressSpace, UINT64 baseAddress,
			UINTN logicalSizeBytes, PagePermissions permissions, UserMemoryRange& range);
		static VirtualMemoryStatus ValidateUserRange(const AddressSpace& addressSpace,
			const UserMemoryRange& range, PagePermissions permissions);
		static VirtualMemoryStatus DecommitUserRange(AddressSpace& addressSpace, UserMemoryRange& range);
		static VirtualMemoryStatus ProtectUserRange(AddressSpace& addressSpace, UserMemoryRange& range,
			PagePermissions permissions);
		static VirtualMemoryStatus GetUserPagePermissions(const AddressSpace& addressSpace,
			UINT64 virtualAddress, PagePermissions* permissions);
		static VirtualMemoryStatus TranslateUserAddress(const AddressSpace& addressSpace,
			UINT64 virtualAddress, UINT64* physicalAddress);
		static VirtualMemoryStatus TranslateKernelAddress(UINT64 virtualAddress, UINT64* physicalAddress);
		static VirtualMemoryStatus GetKernelPagePermissions(UINT64 virtualAddress,
			PagePermissions* permissions);
		static VirtualMemoryStatus ReserveKernelVirtualRange(UINTN usablePageCount,
			KernelVirtualRange& range);
		static VirtualMemoryStatus MapKernelPage(KernelVirtualRange& range, UINTN pageIndex,
			UINT64 physicalAddress, PagePermissions permissions,
			KernelPageMemoryType memoryType = KernelPageMemoryType::Normal);
		static VirtualMemoryStatus UnmapKernelPage(KernelVirtualRange& range, UINTN pageIndex);
		static VirtualMemoryStatus ReleaseKernelVirtualRange(KernelVirtualRange& range);
		static VirtualMemoryStatus SwitchAddressSpace(const AddressSpace& addressSpace);
		static VirtualMemoryStatus SwitchToKernelAddressSpace();
		static UINT64 GetCurrentPageTableRoot();
		static UINT64 GetKernelPageTableRoot();

	private:
		static UINT64* GetUserPageTable(const AddressSpace& addressSpace, UINT64 virtualAddress,
			BOOLEAN create, VirtualMemoryStatus* status);
		static BOOLEAN IsValidUserAddressSpace(const AddressSpace& addressSpace);
		static VirtualMemoryStatus ProtectUserPageRange(AddressSpace& addressSpace, UINT64 baseAddress,
			UINTN pageCount, PagePermissions permissions);
		static BOOLEAN IsValidKernelVirtualRange(const KernelVirtualRange& range);
	};

	inline VirtualMemoryStatus VirtualMemoryManager::CommitUserRange(AddressSpace& addressSpace,
		UINT64 baseAddress, UINTN logicalSizeBytes, PagePermissions permissions, UserMemoryRange& range)
	{
		constexpr UINTN PageSize = VirtualMemoryPageSize;
		constexpr UINTN PageOffsetMask = PageSize - 1;
		constexpr UINT8 SupportedPermissionBits = static_cast<UINT8>(PagePermissions::Writable) |
			static_cast<UINT8>(PagePermissions::Executable);
		const UINT8 permissionBits = static_cast<UINT8>(permissions);
		if (!IsValidUserAddressSpace(addressSpace) || logicalSizeBytes == 0 ||
			(baseAddress & PageOffsetMask) != 0 || logicalSizeBytes > static_cast<UINTN>(-1) - PageOffsetMask ||
			(permissionBits & ~SupportedPermissionBits) != 0 ||
			(permissionBits & SupportedPermissionBits) == SupportedPermissionBits)
			return VirtualMemoryStatus::InvalidParameters;

		const UINTN roundedSizeBytes = (logicalSizeBytes + PageOffsetMask) & ~PageOffsetMask;
		if (roundedSizeBytes > static_cast<UINTN>(~static_cast<UINT64>(0) - baseAddress))
			return VirtualMemoryStatus::InvalidParameters;
		if (baseAddress < addressSpace.UserAddressBase ||
			baseAddress - addressSpace.UserAddressBase >= addressSpace.UserAddressSize ||
			roundedSizeBytes > addressSpace.UserAddressSize -
				(baseAddress - addressSpace.UserAddressBase))
			return VirtualMemoryStatus::AddressOutOfRange;

		const UINTN pageCount = roundedSizeBytes / PageSize;
		if (range.Valid)
		{
			if (range.AddressSpaceGeneration != addressSpace.Generation || range.BaseAddress != baseAddress ||
				range.LogicalSizeBytes != logicalSizeBytes || range.RoundedSizeBytes != roundedSizeBytes ||
				range.PageCount != pageCount || range.Permissions != permissions ||
				range.CommittedPageCount > pageCount)
				return VirtualMemoryStatus::InvalidParameters;
		}
		else
		{
			range.BaseAddress = baseAddress;
			range.LogicalSizeBytes = logicalSizeBytes;
			range.RoundedSizeBytes = roundedSizeBytes;
			range.PageCount = pageCount;
			range.CommittedPageCount = 0;
			range.AddressSpaceGeneration = addressSpace.Generation;
			range.Permissions = permissions;
			range.Valid = TRUE;
		}

		while (range.CommittedPageCount < range.PageCount)
		{
			UserPage page;
			const Status allocationStatus = PageAllocator::AllocateUserPage(page);
			if (allocationStatus != Status::Success)
				return allocationStatus == Status::NotInitialized
					? VirtualMemoryStatus::NotInitialized
					: allocationStatus == Status::OutOfMemory
						? VirtualMemoryStatus::OutOfMemory : VirtualMemoryStatus::AllocatorFailure;

			const UINT64 virtualAddress = baseAddress + range.CommittedPageCount * PageSize;
			const VirtualMemoryStatus mapStatus = MapUserPage(addressSpace, virtualAddress,
				static_cast<UserPage&&>(page), permissions);
			if (mapStatus != VirtualMemoryStatus::Success)
				return page.Release() == Status::Success ? mapStatus : VirtualMemoryStatus::AllocatorFailure;
			++range.CommittedPageCount;
		}
		return VirtualMemoryStatus::Success;
	}

	inline VirtualMemoryStatus VirtualMemoryManager::ValidateUserRange(const AddressSpace& addressSpace,
		const UserMemoryRange& range, PagePermissions permissions)
	{
		constexpr UINTN PageOffsetMask = VirtualMemoryPageSize - 1;
		constexpr UINT8 SupportedPermissionBits = static_cast<UINT8>(PagePermissions::Writable) |
			static_cast<UINT8>(PagePermissions::Executable);
		const UINT8 permissionBits = static_cast<UINT8>(permissions);
		if (!IsValidUserAddressSpace(addressSpace) || !range.Valid ||
			range.AddressSpaceGeneration != addressSpace.Generation || range.LogicalSizeBytes == 0 ||
			range.LogicalSizeBytes > static_cast<UINTN>(-1) - PageOffsetMask ||
			(permissionBits & ~SupportedPermissionBits) != 0 ||
			(permissionBits & SupportedPermissionBits) == SupportedPermissionBits)
			return VirtualMemoryStatus::InvalidParameters;

		const UINTN roundedSizeBytes = (range.LogicalSizeBytes + PageOffsetMask) & ~PageOffsetMask;
		if ((range.BaseAddress & PageOffsetMask) != 0 || range.BaseAddress == 0 ||
			range.BaseAddress > ~static_cast<UINT64>(0) - roundedSizeBytes ||
			range.RoundedSizeBytes != roundedSizeBytes ||
			range.PageCount != roundedSizeBytes / VirtualMemoryPageSize ||
			range.CommittedPageCount != range.PageCount || range.Permissions != permissions)
			return VirtualMemoryStatus::InvalidParameters;
		if (range.BaseAddress < addressSpace.UserAddressBase ||
			range.BaseAddress - addressSpace.UserAddressBase >= addressSpace.UserAddressSize ||
			roundedSizeBytes > addressSpace.UserAddressSize -
				(range.BaseAddress - addressSpace.UserAddressBase))
			return VirtualMemoryStatus::AddressOutOfRange;

		for (UINTN pageIndex = 0; pageIndex < range.PageCount; ++pageIndex)
		{
			PagePermissions mappedPermissions = PagePermissions::None;
			const VirtualMemoryStatus status = GetUserPagePermissions(addressSpace,
				range.BaseAddress + pageIndex * VirtualMemoryPageSize, &mappedPermissions);
			if (status != VirtualMemoryStatus::Success)
				return status;
			if (mappedPermissions != permissions)
				return VirtualMemoryStatus::InvalidParameters;
		}
		return VirtualMemoryStatus::Success;
	}

	inline VirtualMemoryStatus VirtualMemoryManager::DecommitUserRange(AddressSpace& addressSpace,
		UserMemoryRange& range)
	{
		if (!IsValidUserAddressSpace(addressSpace) || !range.Valid ||
			range.AddressSpaceGeneration != addressSpace.Generation || range.CommittedPageCount > range.PageCount)
			return VirtualMemoryStatus::InvalidParameters;

		while (range.CommittedPageCount != 0)
		{
			const UINTN pageIndex = range.CommittedPageCount - 1;
			const UINT64 virtualAddress = range.BaseAddress + pageIndex * VirtualMemoryPageSize;
			const VirtualMemoryStatus unmapStatus = UnmapUserPage(addressSpace, virtualAddress);
			if (unmapStatus == VirtualMemoryStatus::Success || unmapStatus == VirtualMemoryStatus::AddressNotMapped)
			{
				--range.CommittedPageCount;
				continue;
			}

			PagePermissions ignoredPermissions = PagePermissions::None;
			if (GetUserPagePermissions(addressSpace, virtualAddress, &ignoredPermissions) ==
				VirtualMemoryStatus::AddressNotMapped)
				--range.CommittedPageCount;
			return unmapStatus;
		}

		range.Reset();
		return VirtualMemoryStatus::Success;
	}

	inline VirtualMemoryStatus VirtualMemoryManager::ProtectUserRange(AddressSpace& addressSpace,
		UserMemoryRange& range, PagePermissions permissions)
	{
		if (!IsValidUserAddressSpace(addressSpace) || !range.Valid ||
			range.AddressSpaceGeneration != addressSpace.Generation || range.CommittedPageCount != range.PageCount)
			return VirtualMemoryStatus::InvalidParameters;

		const VirtualMemoryStatus protectStatus = ProtectUserPageRange(addressSpace, range.BaseAddress,
			range.PageCount, permissions);
		if (protectStatus == VirtualMemoryStatus::Success)
			range.Permissions = permissions;
		return protectStatus;
	}
}
