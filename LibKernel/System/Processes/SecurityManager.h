#pragma once

#include <System\Processes\ProcessManager.h>

namespace Kernel::System::Processes
{
	using CapabilityGrantId = UINT64;
	using CapabilityPolicy = BOOLEAN (*)(ProcessId processId, const CapabilityRequest& request, VOID_PTR context);

	enum class SecurityStatus : UINT8
	{
		Success,
		AlreadyInitialized,
		NotInitialized,
		InvalidParameters,
		InvalidProcess,
		CapabilityNotRequested,
		PolicyDenied,
		CapacityExceeded,
		AddressSpaceFailure,
		ClockUnavailable,
		GrantNotFound,
		IdentifierExhausted
	};

	class SecurityManager
	{
		friend class ProcessManager;

	public:
		static SecurityStatus InstallCapabilityPolicy(CapabilityPolicy policy, VOID_PTR context);
		static SecurityStatus GrantCapability(ProcessId processId, const CapabilityRequest& request,
			UINT64 expiresAtTicks, CapabilityGrantId* grantId);
		static SecurityStatus RevokeCapability(ProcessId processId, CapabilityGrantId grantId);

	private:
		static SecurityStatus Initialize();
		static SecurityStatus CreateProcess(ProcessId processId, ProcessId parentProcessId,
			UINT64 imageIdentity, ProcessEnvironment environment, SyscallAbi abi,
			const CapabilityRequest* requests, UINTN requestCount,
			Kernel::Memory::AddressSpace& addressSpace);
		static SecurityStatus UnregisterProcess(ProcessId processId);
		static SecurityStatus MapUserPage(ProcessId processId, Kernel::Memory::AddressSpace& addressSpace,
			UINT64 virtualAddress, Kernel::Memory::UserPage&& page,
			Kernel::Memory::PagePermissions permissions,
			Kernel::Memory::VirtualMemoryStatus* memoryStatus);
		static SecurityStatus CommitUserRange(ProcessId processId, Kernel::Memory::AddressSpace& addressSpace,
			UINT64 baseAddress, UINTN logicalSizeBytes, Kernel::Memory::PagePermissions permissions,
			Kernel::Memory::UserMemoryRange& range, Kernel::Memory::VirtualMemoryStatus* memoryStatus);
	};
}
