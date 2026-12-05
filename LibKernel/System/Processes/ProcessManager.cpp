#include <System\Processes\ProcessManager.h>
#include <System\Processes\SyscallDispatcher.h>
#include <System\Processes\SecurityManager.h>
#include <System\Processes\ThreadManager.h>
#include <System\Interrupts\InterruptDispatcher.h>
#include <System\Interrupts\TrapFrameX64.h>
#include <System\MemoryManagement\GDT\GDT.h>
#include <System\Synchronization\IrqSpinLock.h>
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

namespace
{
	using Kernel::System::Processes::SyscallAbiHandler;
	using Kernel::System::Processes::SyscallContext;
	using Kernel::System::Processes::SyscallStatus;

	struct ProcessSyscallAbiHandlerEntry
	{
		SyscallAbiHandler Handler = nullptr;
		VOID_PTR Context = nullptr;
	};

	ProcessSyscallAbiHandlerEntry ProcessSyscallAbiHandlers[3]{};
	Kernel::System::Synchronization::SpinLock ProcessSyscallDispatcherLock;
	BOOLEAN ProcessSyscallDispatcherInitialized = FALSE;
	constexpr UINT64 MaximumUserAddress = 0x00007FFFFFFFFFFFULL;

	void SetSyscallResult(Kernel::System::Interrupts::TrapFrameX64& frame, SyscallStatus status)
	{
		frame.Rax = static_cast<UINT64>(status);
	}

	void DispatchUserSyscall(UINTN, VOID_PTR rawFrame, VOID_PTR)
	{
#if defined(KERNEL_ARCH_X64)
		if (rawFrame == nullptr)
			return;
		auto& frame = *static_cast<Kernel::System::Interrupts::TrapFrameX64*>(rawFrame);
		if (frame.CodeSegment != Kernel::System::MemoryManagement::GDT::UserCodeSelector ||
			(frame.CodeSegment & 0x03) != 0x03)
		{
			SetSyscallResult(frame, SyscallStatus::InvalidCaller);
			return;
		}
		if (frame.UserStackSegment != Kernel::System::MemoryManagement::GDT::UserDataSelector ||
			frame.InstructionPointer == 0 || frame.InstructionPointer > MaximumUserAddress ||
			frame.UserStackPointer == 0 ||
			frame.UserStackPointer > MaximumUserAddress || (frame.Flags & (3ULL << 12)) != 0)
		{
			SetSyscallResult(frame, SyscallStatus::InvalidCaller);
			return;
		}

		ProcessId processId = 0;
		if (Kernel::System::Processes::ThreadManager::GetCurrentProcessId(&processId) !=
			Kernel::System::Processes::ThreadManagerStatus::Success || processId == 0)
		{
			SetSyscallResult(frame, SyscallStatus::ProcessContextUnavailable);
			return;
		}

		ProcessInformation processInformation{};
		if (Kernel::System::Processes::ProcessManager::GetInformation(processId, &processInformation) !=
			ProcessStatus::Success || !IsValidEnvironment(processInformation.Environment) ||
			!IsValidAbi(processInformation.Abi))
		{
			SetSyscallResult(frame, SyscallStatus::ProcessContextUnavailable);
			return;
		}

		ProcessSyscallAbiHandlerEntry entry{};
		{
			Kernel::System::Synchronization::ScopedIrqSpinLock lock(ProcessSyscallDispatcherLock);
			if (!lock.Acquired())
			{
				SetSyscallResult(frame, SyscallStatus::UnsupportedArchitecture);
				return;
			}
			if (!ProcessSyscallDispatcherInitialized)
			{
				SetSyscallResult(frame, SyscallStatus::NotInitialized);
				return;
			}
			entry = ProcessSyscallAbiHandlers[static_cast<UINTN>(processInformation.Abi)];
		}
		if (entry.Handler == nullptr)
		{
			SetSyscallResult(frame, SyscallStatus::HandlerNotRegistered);
			return;
		}

		SyscallContext context{};
		context.Process = processId;
		context.Environment = processInformation.Environment;
		context.Abi = processInformation.Abi;
		context.Number = frame.Rax;
		context.NativeArguments[0] = frame.Rdi;
		context.NativeArguments[1] = frame.Rsi;
		context.NativeArguments[2] = frame.Rdx;
		context.NativeArguments[3] = frame.R10;
		context.NativeArguments[4] = frame.R8;
		context.NativeArguments[5] = frame.R9;
		context.WindowsArguments[0] = frame.Rcx;
		context.WindowsArguments[1] = frame.Rdx;
		context.WindowsArguments[2] = frame.R8;
		context.WindowsArguments[3] = frame.R9;
		context.UserInstructionPointer = frame.InstructionPointer;
		context.UserStackPointer = frame.UserStackPointer;

		UINT64 result = 0;
		const SyscallStatus dispatchStatus = entry.Handler(context, &result, entry.Context);
		frame.Rax = dispatchStatus == SyscallStatus::Success
			? result : static_cast<UINT64>(dispatchStatus);
#else
		(void)rawFrame;
#endif
	}
}

namespace Kernel::System::Processes
{
	SyscallStatus SyscallDispatcher::Initialize()
	{
#if defined(KERNEL_ARCH_X64)
		{
			Kernel::System::Synchronization::ScopedIrqSpinLock lock(ProcessSyscallDispatcherLock);
			if (!lock.Acquired())
				return SyscallStatus::UnsupportedArchitecture;
			if (ProcessSyscallDispatcherInitialized)
				return SyscallStatus::AlreadyInitialized;
			ProcessSyscallDispatcherInitialized = TRUE;
		}

		if (Kernel::System::Interrupts::InterruptDispatcher::RegisterHandler(
			SyscallInterruptVector, &DispatchUserSyscall, nullptr) !=
			Kernel::System::Interrupts::InterruptStatus::Success)
		{
			Kernel::System::Synchronization::ScopedIrqSpinLock lock(ProcessSyscallDispatcherLock);
			if (lock.Acquired())
				ProcessSyscallDispatcherInitialized = FALSE;
			return SyscallStatus::HandlerRegistrationFailed;
		}
		return SyscallStatus::Success;
#else
		return SyscallStatus::UnsupportedArchitecture;
#endif
	}

	SyscallStatus SyscallDispatcher::InstallAbiHandler(SyscallAbi abi, SyscallAbiHandler handler,
		VOID_PTR handlerContext)
	{
		if (!IsValidAbi(abi) || handler == nullptr)
			return SyscallStatus::InvalidParameters;
		Kernel::System::Synchronization::ScopedIrqSpinLock lock(ProcessSyscallDispatcherLock);
		if (!lock.Acquired())
			return SyscallStatus::UnsupportedArchitecture;
		if (!ProcessSyscallDispatcherInitialized)
			return SyscallStatus::NotInitialized;
		ProcessSyscallAbiHandlerEntry& entry = ProcessSyscallAbiHandlers[static_cast<UINTN>(abi)];
		if (entry.Handler != nullptr)
			return SyscallStatus::HandlerAlreadyRegistered;
		entry = { handler, handlerContext };
		return SyscallStatus::Success;
	}
}
