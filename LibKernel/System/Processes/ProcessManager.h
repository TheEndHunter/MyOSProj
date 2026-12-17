#pragma once

#include <System\Memory\PageAllocator.h>
#include <System\Memory\VirtualMemoryManager.h>
#include <TypeDefs.h>

namespace Kernel::System::Processes
{
	using ProcessId = UINT64;

	enum class ProcessEnvironment : UINT8
	{
		RestrictedMode,
		UserMode
	};

	enum class ProcessCreationAccess : UINT32
	{
		Create = 1U << 0,
		RestrictedMode = 1U << 1,
		UserMode = 1U << 2,
		NativeMyOSAbi = 1U << 3,
		LinuxAbi = 1U << 4,
		WindowsAbi = 1U << 5
	};

	enum class SyscallAbi : UINT8
	{
		NativeMyOS,
		Linux,
		Windows
	};

	enum class CapabilityType : UINT8
	{
		FileRead,
		FileWrite,
		BlockDeviceAccess,
		DeviceControl,
		ProcessCreate,
		MemoryMap,
		NetworkAccess,
		Count
	};

	struct CapabilityRequest
	{
		CapabilityType Type;
		UINT64 ResourceId;
		UINT32 AccessMask;
	};

	enum class MemoryMapAccess : UINT32
	{
		Read = 1U << 0,
		Write = 1U << 1,
		Execute = 1U << 2
	};

	constexpr MemoryMapAccess operator|(MemoryMapAccess left, MemoryMapAccess right)
	{
		return static_cast<MemoryMapAccess>(static_cast<UINT32>(left) | static_cast<UINT32>(right));
	}

	struct ProcessCreateRequest
	{
		ProcessEnvironment Environment;
		SyscallAbi Abi;
		ProcessId ParentProcessId;
		UINT64 ImageIdentity;
		const CapabilityRequest* Capabilities;
		UINTN CapabilityCount;
	};

	struct ProcessInformation
	{
		ProcessId Id;
		ProcessId ParentProcessId;
		ProcessEnvironment Environment;
		SyscallAbi Abi;
	};

	enum class ProcessStatus : UINT8
	{
		Success,
		AlreadyInitialized,
		NotInitialized,
		InvalidParameters,
		CapacityExceeded,
		InvalidProcess,
		ProcessHasChildren,
		ProcessHasThreads,
		AddressSpaceInUse,
		AddressSpaceFailure,
		CapabilityDenied,
		TimeUnavailable,
		SecurityFailure
	};

	class ProcessManager
	{
		friend class ThreadManager;

	public:
		static ProcessStatus Initialize();
		static ProcessStatus Create(const ProcessCreateRequest& request, ProcessId* processId);
		static ProcessStatus Destroy(ProcessId processId);
		static ProcessStatus GetInformation(ProcessId processId, ProcessInformation* information);
		static ProcessStatus MapUserPage(ProcessId processId, UINT64 virtualAddress,
			Kernel::Memory::UserPage&& page, Kernel::Memory::PagePermissions permissions,
			Kernel::Memory::VirtualMemoryStatus* memoryStatus);
		static ProcessStatus CommitUserRange(ProcessId processId, UINT64 baseAddress,
			UINTN logicalSizeBytes, Kernel::Memory::PagePermissions permissions,
			Kernel::Memory::UserMemoryRange& range, Kernel::Memory::VirtualMemoryStatus* memoryStatus);
		static ProcessStatus DecommitUserRange(ProcessId processId, Kernel::Memory::UserMemoryRange& range,
			Kernel::Memory::VirtualMemoryStatus* memoryStatus);
		static ProcessStatus UnmapUserPage(ProcessId processId, UINT64 virtualAddress,
			Kernel::Memory::VirtualMemoryStatus* memoryStatus);
		static ProcessStatus TranslateUserAddress(ProcessId processId, UINT64 virtualAddress,
			UINT64* physicalAddress, Kernel::Memory::VirtualMemoryStatus* memoryStatus);
#if defined(_DEBUG)
		static ProcessStatus FailNextThreadAddressSpaceSwitchForTesting();
#endif

	private:
		static ProcessStatus AcquireThreadReference(ProcessId processId);
		static ProcessStatus ReleaseThreadReference(ProcessId processId);
		static ProcessStatus ValidateUserThreadContext(ProcessId processId,
			UINT64 instructionAddress, const Kernel::Memory::UserMemoryRange& userStackRange);
		static ProcessStatus SwitchThreadAddressSpace(ProcessId processId);
	};
}
