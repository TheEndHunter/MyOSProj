#pragma once

#include <System/Boot/BootInformation.h>
#include <System/Memory/PageAllocator.h>
#include <TypeDefs.h>

namespace Kernel::Memory
{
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
		AllocatorFailure
	};

	enum class PagePermissions : UINT8
	{
		None = 0,
		Writable = 1u << 0,
		Executable = 1u << 1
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
		UINT8 UserPml4Index = 0;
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
		static VirtualMemoryStatus SwitchAddressSpace(const AddressSpace& addressSpace);
		static VirtualMemoryStatus SwitchToKernelAddressSpace();
		static UINT64 GetCurrentPageTableRoot();
		static UINT64 GetKernelPageTableRoot();

	private:
		static UINT64* GetUserPageTable(const AddressSpace& addressSpace, UINT64 virtualAddress,
			BOOLEAN create, VirtualMemoryStatus* status);
		static BOOLEAN IsValidUserAddressSpace(const AddressSpace& addressSpace);
	};
}
