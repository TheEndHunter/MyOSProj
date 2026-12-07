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
		BOOLEAN IsValid = FALSE;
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
		static VirtualMemoryStatus TranslateUserAddress(const AddressSpace& addressSpace,
			UINT64 virtualAddress, UINT64* physicalAddress);
		static VirtualMemoryStatus TranslateKernelAddress(UINT64 virtualAddress, UINT64* physicalAddress);
		static VirtualMemoryStatus ReserveKernelVirtualRange(UINTN usablePageCount,
			KernelVirtualRange& range);
		static VirtualMemoryStatus MapKernelPage(KernelVirtualRange& range, UINTN pageIndex,
			UINT64 physicalAddress, PagePermissions permissions);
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
		static BOOLEAN IsValidKernelVirtualRange(const KernelVirtualRange& range);
	};
}
