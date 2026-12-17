#include <System\Processes\ProcessManager.h>
#include <System\Processes\SecurityManager.h>
#include <System\Synchronization\SpinLock.h>

namespace
{
	using Kernel::System::Processes::CapabilityRequest;
	using Kernel::System::Processes::ProcessEnvironment;
	using Kernel::System::Processes::ProcessId;
	using Kernel::System::Processes::ProcessInformation;
	using Kernel::System::Processes::ProcessStatus;
	using Kernel::System::Processes::SyscallAbi;

	constexpr UINTN MaximumProcesses = 64;
	constexpr UINTN MaximumCapabilityRequests = 16;

	struct ProcessEntry
	{
		BOOLEAN Active = FALSE;
		ProcessId Id = 0;
		ProcessId ParentProcessId = 0;
		ProcessEnvironment Environment = ProcessEnvironment::UserMode;
		SyscallAbi Abi = SyscallAbi::NativeMyOS;
		UINTN ThreadReferenceCount = 0;
		Kernel::Memory::AddressSpace AddressSpace;
	};

	ProcessEntry ProcessTable[MaximumProcesses]{};
	Kernel::System::Synchronization::SpinLock ProcessLock;
	ProcessId NextProcessId = 1;
	BOOLEAN IsInitialized = FALSE;
#if defined(_DEBUG)
	BOOLEAN FailNextThreadAddressSpaceSwitch = FALSE;
#endif

	ProcessEntry* FindProcess(ProcessId processId)
	{
		for (UINTN index = 0; index < MaximumProcesses; ++index)
		{
			if (ProcessTable[index].Active && ProcessTable[index].Id == processId)
				return &ProcessTable[index];
		}
		return nullptr;
	}

	BOOLEAN IsValidEnvironment(ProcessEnvironment environment)
	{
		return environment == ProcessEnvironment::RestrictedMode || environment == ProcessEnvironment::UserMode;
	}

	BOOLEAN IsValidAbi(SyscallAbi abi)
	{
		return abi == SyscallAbi::NativeMyOS || abi == SyscallAbi::Linux || abi == SyscallAbi::Windows;
	}

	ProcessStatus TranslateMemoryStatus(Kernel::Memory::VirtualMemoryStatus status)
	{
		return status == Kernel::Memory::VirtualMemoryStatus::Success
			? ProcessStatus::Success
			: status == Kernel::Memory::VirtualMemoryStatus::AddressSpaceActive
				? ProcessStatus::AddressSpaceInUse
				: ProcessStatus::AddressSpaceFailure;
	}
}

namespace Kernel::System::Processes
{
	ProcessStatus ProcessManager::Initialize()
	{
		Kernel::System::Synchronization::ScopedLock lock(ProcessLock);
		if (IsInitialized)
			return ProcessStatus::AlreadyInitialized;
		if (Kernel::Memory::VirtualMemoryManager::GetKernelPageTableRoot() == 0)
			return ProcessStatus::NotInitialized;
		if (SecurityManager::Initialize() != SecurityStatus::Success)
			return ProcessStatus::SecurityFailure;

		IsInitialized = TRUE;
		return ProcessStatus::Success;
	}

	ProcessStatus ProcessManager::Create(const ProcessCreateRequest& request, ProcessId* processId)
	{
		if (processId == nullptr || !IsValidEnvironment(request.Environment) || !IsValidAbi(request.Abi) ||
			request.ImageIdentity == 0 ||
			request.CapabilityCount > MaximumCapabilityRequests ||
			(request.CapabilityCount != 0 && request.Capabilities == nullptr))
			return ProcessStatus::InvalidParameters;

		Kernel::System::Synchronization::ScopedLock lock(ProcessLock);
		if (!IsInitialized)
			return ProcessStatus::NotInitialized;
		if (request.ParentProcessId != 0 && FindProcess(request.ParentProcessId) == nullptr)
			return ProcessStatus::InvalidProcess;

		ProcessEntry* freeEntry = nullptr;
		for (UINTN index = 0; index < MaximumProcesses; ++index)
		{
			if (!ProcessTable[index].Active)
			{
				freeEntry = &ProcessTable[index];
				break;
			}
		}
		if (freeEntry == nullptr || NextProcessId == 0)
			return ProcessStatus::CapacityExceeded;
		const ProcessId newProcessId = NextProcessId;
		const SecurityStatus securityStatus = SecurityManager::CreateProcess(newProcessId,
			request.ParentProcessId, request.ImageIdentity, request.Environment, request.Abi,
			request.Capabilities, request.CapabilityCount, freeEntry->AddressSpace);
		if (securityStatus == SecurityStatus::PolicyDenied)
			return ProcessStatus::CapabilityDenied;
		if (securityStatus == SecurityStatus::InvalidProcess)
			return ProcessStatus::InvalidProcess;
		if (securityStatus == SecurityStatus::CapacityExceeded)
			return ProcessStatus::CapacityExceeded;
		if (securityStatus == SecurityStatus::AddressSpaceFailure)
			return ProcessStatus::AddressSpaceFailure;
		if (securityStatus == SecurityStatus::InvalidParameters)
			return ProcessStatus::InvalidParameters;
		if (securityStatus == SecurityStatus::NotInitialized)
			return ProcessStatus::NotInitialized;
		if (securityStatus == SecurityStatus::ClockUnavailable)
			return ProcessStatus::TimeUnavailable;
		if (securityStatus != SecurityStatus::Success)
			return ProcessStatus::SecurityFailure;

		freeEntry->Id = newProcessId;
		freeEntry->ParentProcessId = request.ParentProcessId;
		freeEntry->Environment = request.Environment;
		freeEntry->Abi = request.Abi;
		freeEntry->Active = TRUE;
		++NextProcessId;
		*processId = newProcessId;
		return ProcessStatus::Success;
	}

	ProcessStatus ProcessManager::Destroy(ProcessId processId)
	{
		if (processId == 0)
			return ProcessStatus::InvalidParameters;

		Kernel::System::Synchronization::ScopedLock lock(ProcessLock);
		if (!IsInitialized)
			return ProcessStatus::NotInitialized;

		ProcessEntry* process = FindProcess(processId);
		if (process == nullptr)
			return ProcessStatus::InvalidProcess;
		for (UINTN index = 0; index < MaximumProcesses; ++index)
		{
			if (ProcessTable[index].Active && ProcessTable[index].ParentProcessId == processId)
				return ProcessStatus::ProcessHasChildren;
		}
		if (process->ThreadReferenceCount != 0)
			return ProcessStatus::ProcessHasThreads;

		const Kernel::Memory::VirtualMemoryStatus memoryStatus =
			Kernel::Memory::VirtualMemoryManager::DestroyAddressSpace(process->AddressSpace);
		if (memoryStatus != Kernel::Memory::VirtualMemoryStatus::Success)
			return TranslateMemoryStatus(memoryStatus);
		if (SecurityManager::UnregisterProcess(processId) != SecurityStatus::Success)
		{
			process->Id = 0;
			process->ParentProcessId = 0;
			process->ThreadReferenceCount = 0;
			process->Active = FALSE;
			return ProcessStatus::SecurityFailure;
		}

		process->Id = 0;
		process->ParentProcessId = 0;
		process->ThreadReferenceCount = 0;
		process->Active = FALSE;
		return ProcessStatus::Success;
	}

	ProcessStatus ProcessManager::AcquireThreadReference(ProcessId processId)
	{
		if (processId == 0)
			return ProcessStatus::InvalidParameters;

		Kernel::System::Synchronization::ScopedLock lock(ProcessLock);
		if (!IsInitialized)
			return ProcessStatus::NotInitialized;
		ProcessEntry* process = FindProcess(processId);
		if (process == nullptr)
			return ProcessStatus::InvalidProcess;
		if (process->ThreadReferenceCount == ~static_cast<UINTN>(0))
			return ProcessStatus::CapacityExceeded;
		++process->ThreadReferenceCount;
		return ProcessStatus::Success;
	}

	ProcessStatus ProcessManager::ReleaseThreadReference(ProcessId processId)
	{
		if (processId == 0)
			return ProcessStatus::InvalidParameters;

		Kernel::System::Synchronization::ScopedLock lock(ProcessLock);
		if (!IsInitialized)
			return ProcessStatus::NotInitialized;
		ProcessEntry* process = FindProcess(processId);
		if (process == nullptr)
			return ProcessStatus::InvalidProcess;
		if (process->ThreadReferenceCount == 0)
			return ProcessStatus::SecurityFailure;
		--process->ThreadReferenceCount;
		return ProcessStatus::Success;
	}

	ProcessStatus ProcessManager::ValidateUserThreadContext(ProcessId processId,
		UINT64 instructionAddress, const Kernel::Memory::UserMemoryRange& userStackRange)
	{
		if (processId == 0 || instructionAddress == 0)
			return ProcessStatus::InvalidParameters;

		Kernel::System::Synchronization::ScopedLock lock(ProcessLock);
		if (!IsInitialized)
			return ProcessStatus::NotInitialized;
		const ProcessEntry* process = FindProcess(processId);
		if (process == nullptr)
			return ProcessStatus::InvalidProcess;

		const Kernel::Memory::AddressSpace& addressSpace = process->AddressSpace;
		const UINT64 userAddressBase = addressSpace.GetUserAddressBase();
		const UINT64 userAddressSize = addressSpace.GetUserAddressSize();
		if (!addressSpace.IsInitialized() || instructionAddress < userAddressBase ||
			instructionAddress - userAddressBase >= userAddressSize)
			return ProcessStatus::InvalidParameters;

		const Kernel::Memory::VirtualMemoryStatus stackStatus =
			Kernel::Memory::VirtualMemoryManager::ValidateUserRange(
				addressSpace, userStackRange, Kernel::Memory::PagePermissions::Writable);
		if (stackStatus == Kernel::Memory::VirtualMemoryStatus::NotInitialized)
			return ProcessStatus::NotInitialized;
		if (stackStatus == Kernel::Memory::VirtualMemoryStatus::UnsupportedArchitecture)
			return ProcessStatus::AddressSpaceFailure;
		if (stackStatus != Kernel::Memory::VirtualMemoryStatus::Success)
			return ProcessStatus::InvalidParameters;

		Kernel::Memory::PagePermissions instructionPermissions = Kernel::Memory::PagePermissions::None;
		const UINT64 instructionPage = instructionAddress &
			~static_cast<UINT64>(Kernel::Memory::VirtualMemoryPageSize - 1);
		const Kernel::Memory::VirtualMemoryStatus instructionStatus =
			Kernel::Memory::VirtualMemoryManager::GetUserPagePermissions(
				addressSpace, instructionPage, &instructionPermissions);
		if (instructionStatus == Kernel::Memory::VirtualMemoryStatus::NotInitialized)
			return ProcessStatus::NotInitialized;
		if (instructionStatus != Kernel::Memory::VirtualMemoryStatus::Success ||
			instructionPermissions != Kernel::Memory::PagePermissions::Executable)
			return ProcessStatus::InvalidParameters;
		return ProcessStatus::Success;
	}

	ProcessStatus ProcessManager::SwitchThreadAddressSpace(ProcessId processId)
	{
		if (processId == 0)
			return TranslateMemoryStatus(
				Kernel::Memory::VirtualMemoryManager::SwitchToKernelAddressSpace());

		Kernel::System::Synchronization::ScopedLock lock(ProcessLock);
		if (!IsInitialized)
			return ProcessStatus::NotInitialized;
#if defined(_DEBUG)
		if (FailNextThreadAddressSpaceSwitch)
		{
			FailNextThreadAddressSpaceSwitch = FALSE;
			return ProcessStatus::AddressSpaceFailure;
		}
#endif
		const ProcessEntry* process = FindProcess(processId);
		if (process == nullptr)
			return ProcessStatus::InvalidProcess;
		return TranslateMemoryStatus(
			Kernel::Memory::VirtualMemoryManager::SwitchAddressSpace(process->AddressSpace));
	}

#if defined(_DEBUG)
	ProcessStatus ProcessManager::FailNextThreadAddressSpaceSwitchForTesting()
	{
		Kernel::System::Synchronization::ScopedLock lock(ProcessLock);
		if (!IsInitialized)
			return ProcessStatus::NotInitialized;
		if (FailNextThreadAddressSpaceSwitch)
			return ProcessStatus::InvalidParameters;
		FailNextThreadAddressSpaceSwitch = TRUE;
		return ProcessStatus::Success;
	}
#endif

	ProcessStatus ProcessManager::GetInformation(ProcessId processId, ProcessInformation* information)
	{
		if (information == nullptr || processId == 0)
			return ProcessStatus::InvalidParameters;

		Kernel::System::Synchronization::ScopedLock lock(ProcessLock);
		if (!IsInitialized)
			return ProcessStatus::NotInitialized;
		const ProcessEntry* process = FindProcess(processId);
		if (process == nullptr)
			return ProcessStatus::InvalidProcess;

		*information = { process->Id, process->ParentProcessId, process->Environment, process->Abi };
		return ProcessStatus::Success;
	}

	ProcessStatus ProcessManager::MapUserPage(ProcessId processId, UINT64 virtualAddress,
		Kernel::Memory::UserPage&& page, Kernel::Memory::PagePermissions permissions,
		Kernel::Memory::VirtualMemoryStatus* memoryStatus)
	{
		if (memoryStatus == nullptr || processId == 0)
			return ProcessStatus::InvalidParameters;
		*memoryStatus = Kernel::Memory::VirtualMemoryStatus::InvalidParameters;

		Kernel::System::Synchronization::ScopedLock lock(ProcessLock);
		if (!IsInitialized)
			return ProcessStatus::NotInitialized;
		ProcessEntry* process = FindProcess(processId);
		if (process == nullptr)
			return ProcessStatus::InvalidProcess;

		const SecurityStatus securityStatus = SecurityManager::MapUserPage(processId, process->AddressSpace,
			virtualAddress, static_cast<Kernel::Memory::UserPage&&>(page), permissions, memoryStatus);
		return securityStatus == SecurityStatus::PolicyDenied
			? ProcessStatus::CapabilityDenied
			: securityStatus == SecurityStatus::ClockUnavailable
				? ProcessStatus::TimeUnavailable
			: securityStatus == SecurityStatus::Success
				? TranslateMemoryStatus(*memoryStatus)
				: ProcessStatus::SecurityFailure;
	}

	ProcessStatus ProcessManager::CommitUserRange(ProcessId processId, UINT64 baseAddress,
		UINTN logicalSizeBytes, Kernel::Memory::PagePermissions permissions,
		Kernel::Memory::UserMemoryRange& range, Kernel::Memory::VirtualMemoryStatus* memoryStatus)
	{
		if (memoryStatus == nullptr || processId == 0)
			return ProcessStatus::InvalidParameters;
		*memoryStatus = Kernel::Memory::VirtualMemoryStatus::InvalidParameters;

		Kernel::System::Synchronization::ScopedLock lock(ProcessLock);
		if (!IsInitialized)
			return ProcessStatus::NotInitialized;
		ProcessEntry* process = FindProcess(processId);
		if (process == nullptr)
			return ProcessStatus::InvalidProcess;

		const SecurityStatus securityStatus = SecurityManager::CommitUserRange(processId,
			process->AddressSpace, baseAddress, logicalSizeBytes, permissions, range, memoryStatus);
		return securityStatus == SecurityStatus::PolicyDenied
			? ProcessStatus::CapabilityDenied
			: securityStatus == SecurityStatus::ClockUnavailable
				? ProcessStatus::TimeUnavailable
				: securityStatus == SecurityStatus::Success
					? TranslateMemoryStatus(*memoryStatus)
					: ProcessStatus::SecurityFailure;
	}

	ProcessStatus ProcessManager::DecommitUserRange(ProcessId processId,
		Kernel::Memory::UserMemoryRange& range, Kernel::Memory::VirtualMemoryStatus* memoryStatus)
	{
		if (memoryStatus == nullptr || processId == 0)
			return ProcessStatus::InvalidParameters;
		*memoryStatus = Kernel::Memory::VirtualMemoryStatus::InvalidParameters;

		Kernel::System::Synchronization::ScopedLock lock(ProcessLock);
		if (!IsInitialized)
			return ProcessStatus::NotInitialized;
		ProcessEntry* process = FindProcess(processId);
		if (process == nullptr)
			return ProcessStatus::InvalidProcess;

		*memoryStatus = Kernel::Memory::VirtualMemoryManager::DecommitUserRange(process->AddressSpace, range);
		return TranslateMemoryStatus(*memoryStatus);
	}

	ProcessStatus ProcessManager::UnmapUserPage(ProcessId processId, UINT64 virtualAddress,
		Kernel::Memory::VirtualMemoryStatus* memoryStatus)
	{
		if (memoryStatus == nullptr || processId == 0)
			return ProcessStatus::InvalidParameters;
		*memoryStatus = Kernel::Memory::VirtualMemoryStatus::InvalidParameters;

		Kernel::System::Synchronization::ScopedLock lock(ProcessLock);
		if (!IsInitialized)
			return ProcessStatus::NotInitialized;
		ProcessEntry* process = FindProcess(processId);
		if (process == nullptr)
			return ProcessStatus::InvalidProcess;

		*memoryStatus = Kernel::Memory::VirtualMemoryManager::UnmapUserPage(process->AddressSpace, virtualAddress);
		return TranslateMemoryStatus(*memoryStatus);
	}

	ProcessStatus ProcessManager::TranslateUserAddress(ProcessId processId, UINT64 virtualAddress,
		UINT64* physicalAddress, Kernel::Memory::VirtualMemoryStatus* memoryStatus)
	{
		if (memoryStatus == nullptr || processId == 0)
			return ProcessStatus::InvalidParameters;
		*memoryStatus = Kernel::Memory::VirtualMemoryStatus::InvalidParameters;

		Kernel::System::Synchronization::ScopedLock lock(ProcessLock);
		if (!IsInitialized)
			return ProcessStatus::NotInitialized;
		const ProcessEntry* process = FindProcess(processId);
		if (process == nullptr)
			return ProcessStatus::InvalidProcess;

		*memoryStatus = Kernel::Memory::VirtualMemoryManager::TranslateUserAddress(
			process->AddressSpace, virtualAddress, physicalAddress);
		return TranslateMemoryStatus(*memoryStatus);
	}
}
