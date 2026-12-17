#include <System\Processes\SecurityManager.h>
#include <System\Synchronization\SpinLock.h>
#include <System\Time\KernelClock.h>

namespace
{
	using Kernel::System::Processes::CapabilityGrantId;
	using Kernel::System::Processes::CapabilityPolicy;
	using Kernel::System::Processes::CapabilityRequest;
	using Kernel::System::Processes::CapabilityType;
	using Kernel::System::Processes::ProcessId;
	using Kernel::System::Processes::SecurityStatus;
	using Kernel::System::Time::KernelClock;
	using Kernel::System::Time::MonotonicClockStatus;

	constexpr UINTN MaximumProcesses = 64;
	constexpr UINTN MaximumCapabilityRequests = 16;
	constexpr UINTN MaximumCapabilityGrants = 32;

	struct GrantEntry
	{
		CapabilityGrantId Id = 0;
		CapabilityRequest Request{};
		UINT64 ExpiresAtTicks = 0;
		BOOLEAN Active = FALSE;
	};

	struct SecurityContext
	{
		BOOLEAN Active = FALSE;
		ProcessId Id = 0;
		UINTN RequestCount = 0;
		CapabilityRequest Requests[MaximumCapabilityRequests]{};
		GrantEntry Grants[MaximumCapabilityGrants]{};
	};

	SecurityContext Contexts[MaximumProcesses]{};
	Kernel::System::Synchronization::SpinLock SecurityLock;
	CapabilityGrantId NextGrantId = 1;
	CapabilityPolicy InstalledPolicy = nullptr;
	VOID_PTR InstalledPolicyContext = nullptr;
	BOOLEAN IsInitialized = FALSE;

	BOOLEAN IsValidCapabilityType(CapabilityType type)
	{
		return static_cast<UINT8>(type) < static_cast<UINT8>(CapabilityType::Count);
	}

	BOOLEAN ReadCurrentTicks(UINT64* currentTicks)
	{
		if (currentTicks == nullptr)
			return FALSE;

		if (KernelClock::ReadMonotonicTicks(currentTicks) != MonotonicClockStatus::Success)
			return FALSE;
		return TRUE;
	}

	SecurityContext* FindContext(ProcessId processId)
	{
		for (UINTN index = 0; index < MaximumProcesses; ++index)
		{
			if (Contexts[index].Active && Contexts[index].Id == processId)
				return &Contexts[index];
		}
		return nullptr;
	}

	BOOLEAN SameScope(const CapabilityRequest& left, const CapabilityRequest& right)
	{
		return left.Type == right.Type && left.ResourceId == right.ResourceId;
	}

	BOOLEAN WasRequested(const SecurityContext& context, const CapabilityRequest& request)
	{
		for (UINTN index = 0; index < context.RequestCount; ++index)
		{
			const CapabilityRequest& requested = context.Requests[index];
			if (SameScope(requested, request) && (request.AccessMask & ~requested.AccessMask) == 0)
				return TRUE;
		}
		return FALSE;
	}

	BOOLEAN HasLiveGrant(SecurityContext& context, CapabilityType type, UINT64 resourceId,
		UINT32 requiredAccess, UINT64 currentTicks)
	{
		for (UINTN index = 0; index < MaximumCapabilityGrants; ++index)
		{
			GrantEntry& grant = context.Grants[index];
			if (grant.Active && grant.ExpiresAtTicks <= currentTicks)
				grant = {};
			if (grant.Active && grant.Request.Type == type && grant.Request.ResourceId == resourceId &&
				(grant.Request.AccessMask & requiredAccess) == requiredAccess)
				return TRUE;
		}
		return FALSE;
	}
}

namespace Kernel::System::Processes
{
	SecurityStatus SecurityManager::Initialize()
	{
		Kernel::System::Synchronization::ScopedLock lock(SecurityLock);
		if (IsInitialized)
			return SecurityStatus::AlreadyInitialized;
		for (UINTN index = 0; index < MaximumProcesses; ++index)
			Contexts[index] = {};
		NextGrantId = 1;
		InstalledPolicy = nullptr;
		InstalledPolicyContext = nullptr;
		IsInitialized = TRUE;
		return SecurityStatus::Success;
	}

	SecurityStatus SecurityManager::InstallCapabilityPolicy(CapabilityPolicy policy, VOID_PTR context)
	{
		if (policy == nullptr)
			return SecurityStatus::InvalidParameters;
		Kernel::System::Synchronization::ScopedLock lock(SecurityLock);
		if (!IsInitialized)
			return SecurityStatus::NotInitialized;
		if (InstalledPolicy != nullptr)
			return SecurityStatus::AlreadyInitialized;
		InstalledPolicyContext = context;
		InstalledPolicy = policy;
		return SecurityStatus::Success;
	}

	SecurityStatus SecurityManager::CreateProcess(ProcessId processId, ProcessId parentProcessId,
		UINT64 imageIdentity, ProcessEnvironment environment, SyscallAbi abi,
		const CapabilityRequest* requests, UINTN requestCount,
		Kernel::Memory::AddressSpace& addressSpace)
	{
		if (processId == 0 || imageIdentity == 0 || requestCount > MaximumCapabilityRequests ||
			(requestCount != 0 && requests == nullptr))
			return SecurityStatus::InvalidParameters;

		for (UINTN index = 0; index < requestCount; ++index)
		{
			if (!IsValidCapabilityType(requests[index].Type) || requests[index].AccessMask == 0)
				return SecurityStatus::InvalidParameters;
			for (UINTN priorIndex = 0; priorIndex < index; ++priorIndex)
			{
				if (SameScope(requests[priorIndex], requests[index]))
					return SecurityStatus::InvalidParameters;
			}
		}

		Kernel::System::Synchronization::ScopedLock lock(SecurityLock);
		if (!IsInitialized)
			return SecurityStatus::NotInitialized;
		UINT64 currentTicks = 0;
		if (parentProcessId != 0 && !ReadCurrentTicks(&currentTicks))
			return SecurityStatus::ClockUnavailable;
		if (FindContext(processId) != nullptr)
			return SecurityStatus::InvalidParameters;
		if (parentProcessId != 0)
		{
			SecurityContext* parent = FindContext(parentProcessId);
			if (parent == nullptr)
				return SecurityStatus::InvalidProcess;

			UINT32 requiredAccess = static_cast<UINT32>(ProcessCreationAccess::Create);
			requiredAccess |= environment == ProcessEnvironment::RestrictedMode
				? static_cast<UINT32>(ProcessCreationAccess::RestrictedMode)
				: static_cast<UINT32>(ProcessCreationAccess::UserMode);
			switch (abi)
			{
			case SyscallAbi::NativeMyOS:
				requiredAccess |= static_cast<UINT32>(ProcessCreationAccess::NativeMyOSAbi);
				break;
			case SyscallAbi::Linux:
				requiredAccess |= static_cast<UINT32>(ProcessCreationAccess::LinuxAbi);
				break;
			case SyscallAbi::Windows:
				requiredAccess |= static_cast<UINT32>(ProcessCreationAccess::WindowsAbi);
				break;
			default:
				return SecurityStatus::InvalidParameters;
			}
			if (!HasLiveGrant(*parent, CapabilityType::ProcessCreate, imageIdentity, requiredAccess, currentTicks))
				return SecurityStatus::PolicyDenied;
		}

		SecurityContext* freeContext = nullptr;
		for (UINTN index = 0; index < MaximumProcesses; ++index)
		{
			if (!Contexts[index].Active)
			{
				freeContext = &Contexts[index];
				break;
			}
		}
		if (freeContext == nullptr)
			return SecurityStatus::CapacityExceeded;
		if (Kernel::Memory::VirtualMemoryManager::CreateAddressSpace(addressSpace) !=
			Kernel::Memory::VirtualMemoryStatus::Success)
			return SecurityStatus::AddressSpaceFailure;

		freeContext->Id = processId;
		freeContext->RequestCount = requestCount;
		for (UINTN index = 0; index < requestCount; ++index)
			freeContext->Requests[index] = requests[index];
		for (UINTN index = 0; index < MaximumCapabilityGrants; ++index)
			freeContext->Grants[index] = {};
		freeContext->Active = TRUE;
		return SecurityStatus::Success;
	}

	SecurityStatus SecurityManager::UnregisterProcess(ProcessId processId)
	{
		Kernel::System::Synchronization::ScopedLock lock(SecurityLock);
		if (!IsInitialized)
			return SecurityStatus::NotInitialized;
		SecurityContext* context = FindContext(processId);
		if (context == nullptr)
			return SecurityStatus::InvalidProcess;

		*context = {};
		return SecurityStatus::Success;
	}

	SecurityStatus SecurityManager::GrantCapability(ProcessId processId, const CapabilityRequest& request,
		UINT64 expiresAtTicks, CapabilityGrantId* grantId)
	{
		if (grantId == nullptr || processId == 0 || !IsValidCapabilityType(request.Type) ||
			request.AccessMask == 0)
			return SecurityStatus::InvalidParameters;
		*grantId = 0;

		CapabilityPolicy policy = nullptr;
		VOID_PTR policyContext = nullptr;
		{
			Kernel::System::Synchronization::ScopedLock lock(SecurityLock);
			if (!IsInitialized)
				return SecurityStatus::NotInitialized;
			SecurityContext* context = FindContext(processId);
			if (context == nullptr)
				return SecurityStatus::InvalidProcess;
			UINT64 currentTicks = 0;
			if (!ReadCurrentTicks(&currentTicks))
				return SecurityStatus::ClockUnavailable;
			if (expiresAtTicks <= currentTicks)
				return SecurityStatus::InvalidParameters;
			if (!WasRequested(*context, request))
				return SecurityStatus::CapabilityNotRequested;
			policy = InstalledPolicy;
			policyContext = InstalledPolicyContext;
		}
		if (policy == nullptr || !policy(processId, request, policyContext))
			return SecurityStatus::PolicyDenied;

		Kernel::System::Synchronization::ScopedLock lock(SecurityLock);
		if (!IsInitialized)
			return SecurityStatus::NotInitialized;
		SecurityContext* context = FindContext(processId);
		if (context == nullptr)
			return SecurityStatus::InvalidProcess;
		UINT64 currentTicks = 0;
		if (!ReadCurrentTicks(&currentTicks))
			return SecurityStatus::ClockUnavailable;
		if (!WasRequested(*context, request))
			return SecurityStatus::CapabilityNotRequested;
		if (expiresAtTicks <= currentTicks)
			return SecurityStatus::InvalidParameters;
		if (NextGrantId == 0)
			return SecurityStatus::IdentifierExhausted;

		GrantEntry* freeGrant = nullptr;
		for (UINTN index = 0; index < MaximumCapabilityGrants; ++index)
		{
			GrantEntry& candidate = context->Grants[index];
			if (!candidate.Active || candidate.ExpiresAtTicks <= currentTicks)
			{
				freeGrant = &candidate;
				break;
			}
		}
		if (freeGrant == nullptr)
			return SecurityStatus::CapacityExceeded;

		const CapabilityGrantId newGrantId = NextGrantId++;
		*freeGrant = { newGrantId, request, expiresAtTicks, TRUE };
		*grantId = newGrantId;
		return SecurityStatus::Success;
	}

	SecurityStatus SecurityManager::MapUserPage(ProcessId processId,
		Kernel::Memory::AddressSpace& addressSpace, UINT64 virtualAddress,
		Kernel::Memory::UserPage&& page, Kernel::Memory::PagePermissions permissions,
		Kernel::Memory::VirtualMemoryStatus* memoryStatus)
	{
		if (processId == 0 || memoryStatus == nullptr)
			return SecurityStatus::InvalidParameters;

		Kernel::System::Synchronization::ScopedLock lock(SecurityLock);
		if (!IsInitialized)
			return SecurityStatus::NotInitialized;
		SecurityContext* context = FindContext(processId);
		if (context == nullptr)
			return SecurityStatus::InvalidProcess;
		UINT64 currentTicks = 0;
		if (!ReadCurrentTicks(&currentTicks))
			return SecurityStatus::ClockUnavailable;

		UINT32 requiredAccess = static_cast<UINT32>(MemoryMapAccess::Read);
		const UINT8 permissionBits = static_cast<UINT8>(permissions);
		if ((permissionBits & static_cast<UINT8>(Kernel::Memory::PagePermissions::Writable)) != 0)
			requiredAccess |= static_cast<UINT32>(MemoryMapAccess::Write);
		if ((permissionBits & static_cast<UINT8>(Kernel::Memory::PagePermissions::Executable)) != 0)
			requiredAccess |= static_cast<UINT32>(MemoryMapAccess::Execute);

		for (UINTN index = 0; index < MaximumCapabilityGrants; ++index)
		{
			GrantEntry& grant = context->Grants[index];
			if (grant.Active && grant.ExpiresAtTicks <= currentTicks)
				grant = {};
			if (grant.Active && grant.Request.Type == CapabilityType::MemoryMap &&
				grant.Request.ResourceId == virtualAddress &&
				(grant.Request.AccessMask & requiredAccess) == requiredAccess)
			{
				*memoryStatus = Kernel::Memory::VirtualMemoryManager::MapUserPage(addressSpace,
					virtualAddress, static_cast<Kernel::Memory::UserPage&&>(page), permissions);
				return SecurityStatus::Success;
			}
		}
		return SecurityStatus::PolicyDenied;
	}

	SecurityStatus SecurityManager::CommitUserRange(ProcessId processId,
		Kernel::Memory::AddressSpace& addressSpace, UINT64 baseAddress, UINTN logicalSizeBytes,
		Kernel::Memory::PagePermissions permissions, Kernel::Memory::UserMemoryRange& range,
		Kernel::Memory::VirtualMemoryStatus* memoryStatus)
	{
		using Kernel::Memory::PagePermissions;
		using Kernel::Memory::VirtualMemoryPageSize;
		using Kernel::Memory::VirtualMemoryStatus;

		if (processId == 0 || memoryStatus == nullptr)
			return SecurityStatus::InvalidParameters;
		*memoryStatus = VirtualMemoryStatus::InvalidParameters;

		constexpr UINTN PageOffsetMask = VirtualMemoryPageSize - 1;
		constexpr UINT8 SupportedPermissionBits = static_cast<UINT8>(PagePermissions::Writable) |
			static_cast<UINT8>(PagePermissions::Executable);
		const UINT8 permissionBits = static_cast<UINT8>(permissions);
		if (!addressSpace.IsInitialized() || logicalSizeBytes == 0 ||
			(baseAddress & PageOffsetMask) != 0 ||
			logicalSizeBytes > static_cast<UINTN>(-1) - PageOffsetMask ||
			(permissionBits & ~SupportedPermissionBits) != 0 ||
			(permissionBits & SupportedPermissionBits) == SupportedPermissionBits)
			return SecurityStatus::Success;

		const UINTN roundedSizeBytes = (logicalSizeBytes + PageOffsetMask) & ~PageOffsetMask;
		if (static_cast<UINT64>(roundedSizeBytes) > ~static_cast<UINT64>(0) - baseAddress)
			return SecurityStatus::Success;
		const UINT64 userAddressBase = addressSpace.GetUserAddressBase();
		const UINT64 userAddressSize = addressSpace.GetUserAddressSize();
		if (baseAddress < userAddressBase || baseAddress - userAddressBase >= userAddressSize ||
			static_cast<UINT64>(roundedSizeBytes) > userAddressSize - (baseAddress - userAddressBase))
		{
			*memoryStatus = VirtualMemoryStatus::AddressOutOfRange;
			return SecurityStatus::Success;
		}

		UINT32 requiredAccess = static_cast<UINT32>(Kernel::System::Processes::MemoryMapAccess::Read);
		if ((permissionBits & static_cast<UINT8>(PagePermissions::Writable)) != 0)
			requiredAccess |= static_cast<UINT32>(Kernel::System::Processes::MemoryMapAccess::Write);
		if ((permissionBits & static_cast<UINT8>(PagePermissions::Executable)) != 0)
			requiredAccess |= static_cast<UINT32>(Kernel::System::Processes::MemoryMapAccess::Execute);

		Kernel::System::Synchronization::ScopedLock lock(SecurityLock);
		if (!IsInitialized)
			return SecurityStatus::NotInitialized;
		SecurityContext* context = FindContext(processId);
		if (context == nullptr)
			return SecurityStatus::InvalidProcess;
		UINT64 currentTicks = 0;
		if (!ReadCurrentTicks(&currentTicks))
			return SecurityStatus::ClockUnavailable;

		const UINTN pageCount = roundedSizeBytes / VirtualMemoryPageSize;
		for (UINTN pageIndex = 0; pageIndex < pageCount; ++pageIndex)
		{
			const UINT64 virtualAddress = baseAddress + pageIndex * VirtualMemoryPageSize;
			if (!HasLiveGrant(*context, CapabilityType::MemoryMap, virtualAddress, requiredAccess, currentTicks))
				return SecurityStatus::PolicyDenied;
		}

		*memoryStatus = Kernel::Memory::VirtualMemoryManager::CommitUserRange(addressSpace,
			baseAddress, logicalSizeBytes, permissions, range);
		return SecurityStatus::Success;
	}

	SecurityStatus SecurityManager::RevokeCapability(ProcessId processId, CapabilityGrantId grantId)
	{
		if (processId == 0 || grantId == 0)
			return SecurityStatus::InvalidParameters;

		Kernel::System::Synchronization::ScopedLock lock(SecurityLock);
		if (!IsInitialized)
			return SecurityStatus::NotInitialized;
		SecurityContext* context = FindContext(processId);
		if (context == nullptr)
			return SecurityStatus::InvalidProcess;

		for (UINTN index = 0; index < MaximumCapabilityGrants; ++index)
		{
			GrantEntry& grant = context->Grants[index];
			if (grant.Active && grant.Id == grantId)
			{
				grant = {};
				return SecurityStatus::Success;
			}
		}
		return SecurityStatus::GrantNotFound;
	}
}
