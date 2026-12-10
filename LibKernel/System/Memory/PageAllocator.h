#pragma once

#include <TypeDefs.h>
#include <System/Boot/BootInformation.h>

namespace Kernel::Memory
{
	enum class CacheMaintenanceStatus : UINT8
	{
		Success,
		InvalidParameters,
		UnsupportedArchitecture
	};

	class CacheMaintenance
	{
	public:
		static CacheMaintenanceStatus CleanInvalidateDataCache(VOID_PTR address, UINTN byteCount);
		static CacheMaintenanceStatus DataMemoryBarrier();
	};

	enum class Status : UINT8
	{
		Success,
		InvalidBootInformation,
		AlreadyInitialized,
		NotInitialized,
		InvalidParameters,
		OutOfMemory,
		CacheMaintenanceFailure
	};

	class PageAllocator;
	class VirtualMemoryManager;
	class DmaBuffer;

	class UserPage
	{
		friend class PageAllocator;
		friend class VirtualMemoryManager;

	public:
		UserPage() = default;
		UserPage(const UserPage&) = delete;
		UserPage& operator=(const UserPage&) = delete;
		UserPage(UserPage&& other) noexcept;
		UserPage& operator=(UserPage&&) = delete;

		BOOLEAN IsValid() const;
		VOID_PTR GetAddress() const;
		UINT64 GetPhysicalAddress() const;
		Status Release();

	private:
		VOID_PTR Address = nullptr;
	};

	enum class DmaDirection : UINT8
	{
		ToDevice,
		FromDevice,
		Bidirectional
	};

	class DmaBuffer
	{
	public:
		DmaBuffer() = default;
		DmaBuffer(const DmaBuffer&) = delete;
		DmaBuffer& operator=(const DmaBuffer&) = delete;

		static Status Allocate(DmaBuffer& buffer, UINTN pageCount, UINT64 addressLimitExclusive = 0);
		VOID_PTR GetVirtualAddress() const;
		UINT64 GetPhysicalAddress() const;
		UINTN GetSize() const;
		BOOLEAN IsValid() const;
		Status PrepareForDevice(DmaDirection direction);
		Status CompleteDeviceAccess();
		Status Release();

	private:
		VOID_PTR Address = nullptr;
		UINTN PageCount = 0;
		DmaDirection ActiveDirection = DmaDirection::Bidirectional;
		BOOLEAN IsPrepared = FALSE;
	};

	class PageAllocator
	{
	public:
		static Status Initialize(const Kernel::System::Boot::BootInformation* bootInformation);
		static Status AllocateUserPage(UserPage& page);
		static VOID_PTR AllocatePages(UINTN pageCount);
		static VOID_PTR AllocatePagesBelow(UINTN pageCount, UINT64 addressLimitExclusive);
		static VOID_PTR AllocatePagesZeroed(UINTN pageCount);
		static VOID_PTR AllocatePagesZeroedBelow(UINTN pageCount, UINT64 addressLimitExclusive);
		static Status FreePages(VOID_PTR address, UINTN pageCount);
		static Status GetLastStatus();
#if defined(_DEBUG)
		static Status FailUserPageAllocationAfterForTesting(UINTN successfulAllocationsBeforeFailure);
		static VOID ClearUserPageAllocationFailureForTesting();
		static Status FailPageAllocationAfterForTesting(UINTN successfulAllocationsBeforeFailure);
		static VOID ClearPageAllocationFailureForTesting();
#endif
	};
}
