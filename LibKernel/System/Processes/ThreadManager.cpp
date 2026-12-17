#include <System/Processes/ThreadManager.h>
#include <System/Architecture/CpuArchitecture.h>
#include <System/Memory/PageAllocator.h>
#include <System/Memory/VirtualMemoryManager.h>
#include <System/Synchronization/IrqSpinLock.h>
#include <System/Synchronization/Preemption.h>
#include <System/Time/KernelClock.h>
#include <System/Interrupts/InterruptArchitecture.h>
#include <System/Interrupts/InterruptDispatcher.h>
#if defined(KERNEL_ARCH_X64)
#include <System/Interrupts/TrapFrameX64.h>
#elif defined(KERNEL_ARCH_ARM64)
#include <System/Interrupts/TrapFrameARM64.h>
#endif

namespace
{
	using Kernel::System::Architecture::CpuArchitecture;
	using Kernel::System::Architecture::CpuArchitectureStatus;
	using Kernel::System::Architecture::CpuInterruptState;
	using Kernel::Memory::PageAllocator;
	using Kernel::System::Processes::KernelEvent;
	using Kernel::System::Processes::KernelThreadInformation;
	using Kernel::System::Processes::ProcessId;
	using Kernel::System::Processes::ProcessManager;
	using Kernel::System::Processes::ProcessStatus;
	using Kernel::System::Processes::KernelThreadEntry;
	using Kernel::System::Processes::KernelThreadId;
	using Kernel::System::Processes::KernelThreadState;
	using Kernel::System::Processes::ThreadManagerStatus;
	namespace Preemption = Kernel::System::Synchronization::Preemption;

	class InterruptStateRestore
	{
		CpuInterruptState SavedState{};

	public:
		explicit InterruptStateRestore(CpuInterruptState state) : SavedState(state) {}
		~InterruptStateRestore() { CpuArchitecture::RestoreInterrupts(SavedState); }
		InterruptStateRestore(const InterruptStateRestore&) = delete;
		InterruptStateRestore& operator=(const InterruptStateRestore&) = delete;
	};

	constexpr UINTN MaximumKernelThreads = Kernel::System::Processes::ThreadManager::MaximumThreadCount;
	constexpr UINTN KernelThreadStackPages = 4;
#if defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
	using Kernel::Memory::KernelStack;
	KernelStack KernelThreadStacks[MaximumKernelThreads];
#endif
#if defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
	constexpr UINTN SchedulerStackPages = 4;
	KernelStack SchedulerStack;
#endif

	struct KernelThread
	{
#if defined(KERNEL_ARCH_X64)
		Kernel::System::Architecture::CpuContextX64 Context{};
#elif defined(KERNEL_ARCH_ARM64)
		Kernel::System::Architecture::CpuContextARM64 Context{};
#endif
		KernelThreadEntry Entry = nullptr;
		VOID_PTR Argument = nullptr;
		VOID_PTR Stack = nullptr;
	#if defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
		BOOLEAN StackContextRetained = FALSE;
#endif
#if defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
		BOOLEAN InterruptPreempted = FALSE;
#endif
		KernelThreadId Id = 0;
		ProcessId OwningProcessId = 0;
		Kernel::System::Processes::ThreadExecutionClass ExecutionClass =
			Kernel::System::Processes::ThreadExecutionClass::Unclassified;
		KernelThreadId WaitingForId = 0;
		KernelEvent* WaitingForEvent = nullptr;
		UINT64 WakeDeadlineTicks = 0;
		ThreadManagerStatus WakeStatus = ThreadManagerStatus::Success;
		BOOLEAN HasWakeDeadline = FALSE;
		KernelThreadState State = KernelThreadState::Unused;
		ThreadManagerStatus FaultStatus = ThreadManagerStatus::ContextFailure;
#if defined(_DEBUG)
		KernelThreadInformation::FaultPointForTesting FaultPoint =
			KernelThreadInformation::FaultPointForTesting::None;
		KernelThreadState StateBeforeFault = KernelThreadState::Unused;
		BOOLEAN CurrentThreadMatched = FALSE;
		BOOLEAN WasInterruptPreempted = FALSE;
#endif
	};

	KernelThread Threads[MaximumKernelThreads]{};
	Kernel::System::Synchronization::SpinLock ThreadLock;
	KernelThreadId NextThreadId = 1;
	UINTN NextScheduleIndex = 0;
	BOOLEAN IsInitialized = FALSE;
	BOOLEAN IsSchedulerRunning = FALSE;
	KernelThread* CurrentThread = nullptr;
	BOOLEAN SchedulerStackEntryActive = FALSE;
	ThreadManagerStatus SchedulerRunResult = ThreadManagerStatus::ContextFailure;
#if defined(_DEBUG)
	Kernel::System::Processes::KernelSchedulerStackBoundsForTesting LastSchedulerStackBounds{};
	volatile BOOLEAN FailNextWakeDeadlineClockRead = FALSE;
	volatile BOOLEAN FailNextWakeDeadlineTimerRead = FALSE;
	volatile BOOLEAN FailNextTimedWakeClockRead = FALSE;
	KernelThreadEntry TimedWaitContextSwitchHook = nullptr;
	VOID_PTR TimedWaitContextSwitchHookArgument = nullptr;
	struct ExecutionContextDiagnosticProbe
	{
		BOOLEAN CanBlock = TRUE;
		BOOLEAN CanAllocate = TRUE;
		BOOLEAN CanSchedule = TRUE;
		ThreadManagerStatus BlockStatus = ThreadManagerStatus::Success;
		Kernel::System::Interrupts::InterruptStatus RegisterStatus =
			Kernel::System::Interrupts::InterruptStatus::Success;
	};
	struct PassiveContextDiagnosticProbe
	{
		BOOLEAN CanBlock = FALSE;
		BOOLEAN CanAllocate = FALSE;
		BOOLEAN CanSchedule = FALSE;
	};

	void ExecutionContextDiagnosticThread(VOID_PTR argument)
	{
		auto* probe = static_cast<PassiveContextDiagnosticProbe*>(argument);
		if (probe == nullptr)
			return;
		probe->CanBlock = Preemption::CanBlock();
		probe->CanAllocate = Preemption::CanAllocate();
		probe->CanSchedule = Preemption::CanSchedule();
	}

	void ExecutionContextDiagnosticInterruptHandler(UINTN vector, VOID_PTR, VOID_PTR context)
	{
		auto* probe = static_cast<ExecutionContextDiagnosticProbe*>(context);
		if (probe == nullptr)
			return;
		probe->CanBlock = Preemption::CanBlock();
		probe->CanAllocate = Preemption::CanAllocate();
		probe->CanSchedule = Preemption::CanSchedule();
		probe->BlockStatus = Kernel::System::Processes::ThreadManager::BlockCurrent();
		probe->RegisterStatus = Kernel::System::Interrupts::InterruptDispatcher::RegisterHandler(
			vector + 1, &ExecutionContextDiagnosticInterruptHandler, context);
	}
#endif
#if defined(_DEBUG)
	BOOLEAN FailNextStackAllocation = FALSE;
	BOOLEAN FailNextSchedulerStackAllocation = FALSE;
	BOOLEAN FailNextContextInitialization = FALSE;
#endif

#if defined(KERNEL_ARCH_X64)
	Kernel::System::Architecture::CpuContextX64 SchedulerContext{};
	Kernel::System::Architecture::CpuContextX64 SchedulerCallerContext{};
#elif defined(KERNEL_ARCH_ARM64)
	Kernel::System::Architecture::CpuContextARM64 SchedulerContext{};
	Kernel::System::Architecture::CpuContextARM64 SchedulerCallerContext{};
#endif

	KernelThread* FindThread(KernelThreadId threadId)
	{
		for (UINTN index = 0; index < MaximumKernelThreads; ++index)
			if (Threads[index].State != KernelThreadState::Unused && Threads[index].Id == threadId)
				return &Threads[index];
		return nullptr;
	}

	void GuardedSchedulerEntry(VOID_PTR)
	{
		SchedulerRunResult = Kernel::System::Processes::ThreadManager::Run();
	}

	void WakeJoiners(KernelThread& target)
	{
		BOOLEAN wokeJoiner = FALSE;
		for (KernelThread& joiner : Threads)
		{
			if (joiner.State == KernelThreadState::Blocked && joiner.WaitingForId == target.Id)
			{
				joiner.State = KernelThreadState::Ready;
				wokeJoiner = TRUE;
			}
		}
		if (wokeJoiner)
			Kernel::System::Synchronization::Preemption::RequestReschedule();
	}

	ThreadManagerStatus GetSchedulingStatus()
	{
		const auto state = Kernel::System::Synchronization::Preemption::GetState();
		if (!state.AccountingValid)
			return ThreadManagerStatus::InvalidState;
		if (state.InterruptNesting != 0)
			return ThreadManagerStatus::InterruptContext;
		if (state.DisableDepth != 0)
			return ThreadManagerStatus::PreemptionDisabled;
		return Preemption::CanSchedule(state)
			? ThreadManagerStatus::Success : ThreadManagerStatus::InvalidExecutionContext;
	}

	ThreadManagerStatus GetBlockingStatus()
	{
		const ThreadManagerStatus schedulingStatus = GetSchedulingStatus();
		if (schedulingStatus != ThreadManagerStatus::Success)
			return schedulingStatus;
		return Preemption::CanBlock()
			? ThreadManagerStatus::Success : ThreadManagerStatus::InvalidExecutionContext;
	}

	ThreadManagerStatus GetAllocationStatus()
	{
		const auto state = Preemption::GetState();
		if (!state.AccountingValid)
			return ThreadManagerStatus::InvalidState;
		if (state.InterruptNesting != 0)
			return ThreadManagerStatus::InterruptContext;
		if (state.DisableDepth != 0)
			return ThreadManagerStatus::PreemptionDisabled;
		return Preemption::CanAllocate(state)
			? ThreadManagerStatus::Success : ThreadManagerStatus::InvalidExecutionContext;
	}

	KernelThread* FindUnusedThread()
	{
		for (UINTN index = 0; index < MaximumKernelThreads; ++index)
			if (Threads[index].State == KernelThreadState::Unused)
				return &Threads[index];
		return nullptr;
	}

	void ResetThread(KernelThread& thread)
	{
		thread = KernelThread{};
	}

	ThreadManagerStatus TranslateProcessStatus(ProcessStatus status)
	{
		if (status == ProcessStatus::NotInitialized)
			return ThreadManagerStatus::NotInitialized;
		if (status == ProcessStatus::InvalidProcess)
			return ThreadManagerStatus::InvalidProcess;
		if (status == ProcessStatus::CapacityExceeded)
			return ThreadManagerStatus::CapacityExceeded;
		return status == ProcessStatus::Success
			? ThreadManagerStatus::Success : ThreadManagerStatus::ProcessFailure;
	}

#if defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
	KernelStack& GetThreadStackOwner(KernelThread& thread)
	{
		const UINTN threadIndex = static_cast<UINTN>(&thread - Threads);
		return KernelThreadStacks[threadIndex];
	}

	ThreadManagerStatus TranslateKernelStackStatus(Kernel::Memory::KernelStackStatus status)
	{
		switch (status)
		{
		case Kernel::Memory::KernelStackStatus::Success:
			return ThreadManagerStatus::Success;
		case Kernel::Memory::KernelStackStatus::NotInitialized:
			return ThreadManagerStatus::NotInitialized;
		case Kernel::Memory::KernelStackStatus::UnsupportedArchitecture:
			return ThreadManagerStatus::UnsupportedArchitecture;
		case Kernel::Memory::KernelStackStatus::OutOfMemory:
			return ThreadManagerStatus::OutOfMemory;
		case Kernel::Memory::KernelStackStatus::AllocatorFailure:
			return ThreadManagerStatus::AllocatorFailure;
		case Kernel::Memory::KernelStackStatus::MappingFailure:
			return ThreadManagerStatus::KernelAddressSpaceFailure;
		default:
			return ThreadManagerStatus::InvalidState;
		}
	}

	BOOLEAN ThreadHasStackResources(KernelThread& thread)
	{
		return GetThreadStackOwner(thread).HasResources();
	}

	ThreadManagerStatus ReleaseThreadStackResources(KernelThread& thread)
	{
		KernelStack& stack = GetThreadStackOwner(thread);
		if (!ThreadHasStackResources(thread) && !thread.StackContextRetained)
		{
			thread.Stack = nullptr;
			return ThreadManagerStatus::Success;
		}
		if (thread.StackContextRetained)
		{
			const auto status = stack.ReleaseExecutionContextReference();
			if (status != Kernel::Memory::KernelStackStatus::Success)
				return TranslateKernelStackStatus(status);
			thread.StackContextRetained = FALSE;
		}
		const auto stackStatus = stack.Release();
		if (stackStatus != Kernel::Memory::KernelStackStatus::Success)
			return TranslateKernelStackStatus(stackStatus);
		thread.Stack = nullptr;
		return ThreadManagerStatus::Success;
	}

	ThreadManagerStatus AllocateThreadStackResources(KernelThread& thread)
	{
		KernelStack& stack = GetThreadStackOwner(thread);
		auto status = stack.Allocate(KernelThreadStackPages * Kernel::Memory::VirtualMemoryPageSize, 16);
		if (status != Kernel::Memory::KernelStackStatus::Success)
		{
			const ThreadManagerStatus allocationStatus = TranslateKernelStackStatus(status);
			const ThreadManagerStatus releaseStatus = ReleaseThreadStackResources(thread);
			return releaseStatus == ThreadManagerStatus::Success ? allocationStatus : releaseStatus;
		}
		thread.Stack = reinterpret_cast<VOID_PTR>(static_cast<UINTN>(stack.GetUsableBaseAddress()));

		status = stack.RetainForExecutionContext();
		if (status != Kernel::Memory::KernelStackStatus::Success)
		{
			const ThreadManagerStatus releaseStatus = ReleaseThreadStackResources(thread);
			return releaseStatus == ThreadManagerStatus::Success
				? TranslateKernelStackStatus(status) : releaseStatus;
		}
		thread.StackContextRetained = TRUE;
		return ThreadManagerStatus::Success;
	}
#endif

	ThreadManagerStatus GetThreadFaultStatus(const KernelThread& thread)
	{
		return thread.FaultStatus;
	}

	ThreadManagerStatus ComputeWakeDeadline(UINT64 durationMilliseconds, UINT64* deadlineTicks)
	{
		if (deadlineTicks == nullptr)
			return ThreadManagerStatus::InvalidParameters;
		*deadlineTicks = 0;
		if (durationMilliseconds == 0)
			return ThreadManagerStatus::Success;

		Kernel::System::Time::MonotonicClockReading reading{};
#if defined(_DEBUG)
		if (FailNextWakeDeadlineClockRead)
		{
			FailNextWakeDeadlineClockRead = FALSE;
			return ThreadManagerStatus::ClockUnavailable;
		}
#endif
		if (Kernel::System::Time::KernelClock::ReadMonotonicClock(&reading) !=
			Kernel::System::Time::MonotonicClockStatus::Success || reading.FrequencyHz == 0)
			return ThreadManagerStatus::ClockUnavailable;
		UINT64 timerTicks = 0;
#if defined(_DEBUG)
		if (FailNextWakeDeadlineTimerRead)
		{
			FailNextWakeDeadlineTimerRead = FALSE;
			return ThreadManagerStatus::TimerUnavailable;
		}
#endif
		if (Kernel::System::Interrupts::InterruptArchitecture::ReadLocalTimerTicks(&timerTicks) !=
			Kernel::System::Interrupts::InterruptArchitectureStatus::Success)
			return ThreadManagerStatus::TimerUnavailable;
		(void)timerTicks;
		return Kernel::System::Time::KernelClock::ComputeDeadlineTicks(reading,
			durationMilliseconds, deadlineTicks) == Kernel::System::Time::MonotonicClockStatus::Success
			? ThreadManagerStatus::Success : ThreadManagerStatus::InvalidParameters;
	}

#if defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
	void KernelThreadEntryTrampoline(VOID_PTR argument);

	CpuArchitectureStatus InitializeThreadContext(KernelThread& thread)
	{
		constexpr UINTN stackSize = KernelThreadStackPages * Kernel::Memory::VirtualMemoryPageSize;
		return CpuArchitecture::InitializeContext(&thread.Context, thread.Stack, stackSize,
			&KernelThreadEntryTrampoline, &thread, &SchedulerContext);
	}

	void KernelThreadEntryTrampoline(VOID_PTR argument)
	{
		auto* thread = static_cast<KernelThread*>(argument);
		if (thread == nullptr || thread->Entry == nullptr)
			return;
		thread->Entry(thread->Argument);
		thread->State = KernelThreadState::ExitRequested;
	}
#endif

}

namespace Kernel::System::Processes
{
	ThreadManagerStatus ThreadManager::Initialize()
	{
#if !defined(KERNEL_ARCH_X64) && !defined(KERNEL_ARCH_ARM64)
		return ThreadManagerStatus::UnsupportedArchitecture;
#else
		if (PageAllocator::GetLastStatus() == Kernel::Memory::Status::NotInitialized ||
			Kernel::Memory::VirtualMemoryManager::GetKernelPageTableRoot() == 0)
			return ThreadManagerStatus::NotInitialized;
		Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
		if (!lock.Acquired())
			return ThreadManagerStatus::UnsupportedArchitecture;
		if (IsInitialized)
			return ThreadManagerStatus::AlreadyInitialized;
		IsInitialized = TRUE;
		return ThreadManagerStatus::Success;
#endif
	}

	ThreadManagerStatus ThreadManager::CreateKernelThread(KernelThreadEntry entry, VOID_PTR argument,
		KernelThreadId* threadId)
	{
		return CreateKernelThreadInternal(0, entry, argument, threadId);
	}

	ThreadManagerStatus ThreadManager::CreateKernelThreadForProcess(ProcessId processId,
		KernelThreadEntry entry, VOID_PTR argument, KernelThreadId* threadId)
	{
		if (threadId != nullptr)
			*threadId = 0;
		if (processId == 0)
			return ThreadManagerStatus::InvalidProcess;
		return CreateKernelThreadInternal(processId, entry, argument, threadId);
	}

	ThreadManagerStatus ThreadManager::CreateKernelThreadInternal(ProcessId processId,
		KernelThreadEntry entry, VOID_PTR argument, KernelThreadId* threadId)
	{
#if !defined(KERNEL_ARCH_X64) && !defined(KERNEL_ARCH_ARM64)
		(void)processId;
		(void)entry;
		(void)argument;
		(void)threadId;
		return ThreadManagerStatus::UnsupportedArchitecture;
#else
		BOOLEAN injectStackAllocationFailure = FALSE;
		BOOLEAN injectContextInitializationFailure = FALSE;
		if (threadId == nullptr)
			return ThreadManagerStatus::InvalidParameters;
		*threadId = 0;
		if (entry == nullptr)
			return ThreadManagerStatus::InvalidParameters;
		const ThreadManagerStatus allocationStatus = GetAllocationStatus();
		if (allocationStatus != ThreadManagerStatus::Success)
			return allocationStatus;

		KernelThread* thread = nullptr;
		{
			Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
			if (!lock.Acquired())
				return ThreadManagerStatus::UnsupportedArchitecture;
			if (!IsInitialized)
				return ThreadManagerStatus::NotInitialized;
			if (NextThreadId == 0)
				return ThreadManagerStatus::CapacityExceeded;
			thread = FindUnusedThread();
			if (thread == nullptr)
				return ThreadManagerStatus::CapacityExceeded;
			thread->Id = NextThreadId++;
			thread->Entry = entry;
			thread->Argument = argument;
			thread->OwningProcessId = processId;
			thread->ExecutionClass = Kernel::System::Processes::ThreadExecutionClass::KernelCallback;
			thread->State = KernelThreadState::Creating;
#if defined(_DEBUG)
			injectStackAllocationFailure = FailNextStackAllocation;
			FailNextStackAllocation = FALSE;
			injectContextInitializationFailure = FailNextContextInitialization;
			FailNextContextInitialization = FALSE;
#endif
		}

		if (processId != 0)
		{
			const ProcessStatus processStatus = ProcessManager::AcquireThreadReference(processId);
			if (processStatus != ProcessStatus::Success)
			{
				Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
				if (!lock.Acquired())
					return ThreadManagerStatus::UnsupportedArchitecture;
				ResetThread(*thread);
				return TranslateProcessStatus(processStatus);
			}
		}

		ThreadManagerStatus stackAllocationStatus = ThreadManagerStatus::Success;
		stackAllocationStatus = injectStackAllocationFailure
			? ThreadManagerStatus::OutOfMemory : AllocateThreadStackResources(*thread);
		if (stackAllocationStatus != ThreadManagerStatus::Success)
		{
			const ThreadManagerStatus cleanupStatus = ReleaseThreadStackResources(*thread);
			if (cleanupStatus != ThreadManagerStatus::Success)
			{
				Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
				if (!lock.Acquired())
					return ThreadManagerStatus::UnsupportedArchitecture;
				thread->FaultStatus = cleanupStatus;
				thread->State = KernelThreadState::Faulted;
				*threadId = thread->Id;
				return cleanupStatus;
			}
			const ProcessStatus referenceStatus = processId == 0
				? ProcessStatus::Success : ProcessManager::ReleaseThreadReference(processId);
			Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
			if (!lock.Acquired())
				return ThreadManagerStatus::UnsupportedArchitecture;
			if (referenceStatus != ProcessStatus::Success)
			{
				thread->FaultStatus = ThreadManagerStatus::ProcessFailure;
				thread->State = KernelThreadState::Faulted;
				*threadId = thread->Id;
				return ThreadManagerStatus::ProcessFailure;
			}
			ResetThread(*thread);
			return stackAllocationStatus;
		}
		const CpuArchitectureStatus contextStatus = injectContextInitializationFailure
			? CpuArchitectureStatus::InvalidParameters : InitializeThreadContext(*thread);
		if (contextStatus != CpuArchitectureStatus::Success)
		{
			const ThreadManagerStatus releaseStatus = ReleaseThreadStackResources(*thread);
			if (releaseStatus != ThreadManagerStatus::Success)
			{
				Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
				if (lock.Acquired())
				{
					thread->FaultStatus = releaseStatus;
					thread->State = KernelThreadState::Faulted;
				}
				*threadId = thread->Id;
				return releaseStatus;
			}
			const ProcessStatus referenceStatus = processId == 0
				? ProcessStatus::Success : ProcessManager::ReleaseThreadReference(processId);
			Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
			if (!lock.Acquired())
				return ThreadManagerStatus::UnsupportedArchitecture;
			if (referenceStatus != ProcessStatus::Success)
			{
				thread->FaultStatus = ThreadManagerStatus::ProcessFailure;
				thread->State = KernelThreadState::Faulted;
				*threadId = thread->Id;
				return ThreadManagerStatus::ProcessFailure;
			}
			ResetThread(*thread);
			return contextStatus == CpuArchitectureStatus::UnsupportedArchitecture
				? ThreadManagerStatus::UnsupportedArchitecture : ThreadManagerStatus::ContextFailure;
		}

		Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
		if (!lock.Acquired())
			return ThreadManagerStatus::UnsupportedArchitecture;
		thread->State = KernelThreadState::Ready;
		*threadId = thread->Id;
		return ThreadManagerStatus::Success;
#endif
	}

	ThreadManagerStatus ThreadManager::PrepareUserThreadContext(ProcessId processId,
		UINT64 userInstructionAddress, const Kernel::Memory::UserMemoryRange& userStackRange,
		UINT64 initialUserStackPointer, PreparedUserThreadContext* context)
	{
		if (context == nullptr)
			return ThreadManagerStatus::InvalidParameters;
		if (processId == 0)
			return ThreadManagerStatus::InvalidProcess;
		if (context->Prepared || context->ProcessReferenceRetained ||
			context->KernelExecutionStack.HasResources() || context->StackExecutionContextRetained)
			return ThreadManagerStatus::InvalidState;
#if !defined(KERNEL_ARCH_X64) && !defined(KERNEL_ARCH_ARM64)
		(void)userInstructionAddress;
		(void)userStackRange;
		(void)initialUserStackPointer;
		return ThreadManagerStatus::UnsupportedArchitecture;
#else
		const UINT64 stackBaseAddress = userStackRange.GetBaseAddress();
		const UINTN stackSizeBytes = userStackRange.GetLogicalSizeBytes();
		if (userInstructionAddress == 0 || !userStackRange.IsValid() || stackSizeBytes == 0 ||
			stackSizeBytes > ~static_cast<UINT64>(0) - stackBaseAddress ||
			initialUserStackPointer <= stackBaseAddress ||
			initialUserStackPointer > stackBaseAddress + stackSizeBytes ||
			(initialUserStackPointer & 0xF) != 0)
			return ThreadManagerStatus::InvalidExecutionContext;
#if defined(KERNEL_ARCH_ARM64)
		if ((userInstructionAddress & 0x3) != 0)
			return ThreadManagerStatus::InvalidExecutionContext;
#endif

		const ThreadManagerStatus allocationStatus = GetAllocationStatus();
		if (allocationStatus != ThreadManagerStatus::Success)
			return allocationStatus;
		BOOLEAN injectStackAllocationFailure = FALSE;
		BOOLEAN injectContextInitializationFailure = FALSE;
		{
			Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
			if (!lock.Acquired())
				return ThreadManagerStatus::UnsupportedArchitecture;
			if (!IsInitialized)
				return ThreadManagerStatus::NotInitialized;
#if defined(_DEBUG)
			injectStackAllocationFailure = FailNextStackAllocation;
			FailNextStackAllocation = FALSE;
			injectContextInitializationFailure = FailNextContextInitialization;
			FailNextContextInitialization = FALSE;
#endif
		}

		const ProcessStatus referenceStatus = ProcessManager::AcquireThreadReference(processId);
		if (referenceStatus != ProcessStatus::Success)
			return TranslateProcessStatus(referenceStatus);
		context->OwningProcessId = processId;
		context->ProcessReferenceRetained = TRUE;

		const ProcessStatus validationStatus = ProcessManager::ValidateUserThreadContext(
			processId, userInstructionAddress, userStackRange);
		if (validationStatus != ProcessStatus::Success)
		{
			const ThreadManagerStatus result = validationStatus == ProcessStatus::InvalidProcess
				? ThreadManagerStatus::InvalidProcess
				: validationStatus == ProcessStatus::NotInitialized
					? ThreadManagerStatus::NotInitialized
					: validationStatus == ProcessStatus::InvalidParameters
						? ThreadManagerStatus::InvalidExecutionContext
						: validationStatus == ProcessStatus::AddressSpaceFailure
							? ThreadManagerStatus::AddressSpaceFailure : ThreadManagerStatus::ProcessFailure;
			const ThreadManagerStatus cleanupStatus = ReleasePreparedUserThreadContext(*context);
			return cleanupStatus == ThreadManagerStatus::Success ? result : cleanupStatus;
		}

		const Kernel::Memory::KernelStackStatus stackStatus = injectStackAllocationFailure
			? Kernel::Memory::KernelStackStatus::OutOfMemory
			: context->KernelExecutionStack.Allocate(
				KernelThreadStackPages * Kernel::Memory::VirtualMemoryPageSize, 16);
		if (stackStatus != Kernel::Memory::KernelStackStatus::Success)
		{
			const ThreadManagerStatus result = TranslateKernelStackStatus(stackStatus);
			const ThreadManagerStatus cleanupStatus = ReleasePreparedUserThreadContext(*context);
			return cleanupStatus == ThreadManagerStatus::Success ? result : cleanupStatus;
		}

		const Kernel::Memory::KernelStackStatus retainStatus =
			context->KernelExecutionStack.RetainForExecutionContext();
		if (retainStatus != Kernel::Memory::KernelStackStatus::Success)
		{
			const ThreadManagerStatus result = TranslateKernelStackStatus(retainStatus);
			const ThreadManagerStatus cleanupStatus = ReleasePreparedUserThreadContext(*context);
			return cleanupStatus == ThreadManagerStatus::Success ? result : cleanupStatus;
		}
		context->StackExecutionContextRetained = TRUE;

		Kernel::System::Architecture::CpuArchitectureStatus nativeContextStatus =
			Kernel::System::Architecture::CpuArchitectureStatus::InvalidParameters;
#if defined(KERNEL_ARCH_X64)
		nativeContextStatus = injectContextInitializationFailure
			? Kernel::System::Architecture::CpuArchitectureStatus::InvalidParameters
			: CpuArchitecture::InitializeUserReturnContext(&context->NativeReturnContext,
				userInstructionAddress, initialUserStackPointer);
#elif defined(KERNEL_ARCH_ARM64)
		nativeContextStatus = injectContextInitializationFailure
			? Kernel::System::Architecture::CpuArchitectureStatus::InvalidParameters
			: CpuArchitecture::InitializeUserReturnContext(&context->NativeReturnContext,
				userInstructionAddress, initialUserStackPointer);
#endif
		if (nativeContextStatus != Kernel::System::Architecture::CpuArchitectureStatus::Success)
		{
			const ThreadManagerStatus result = nativeContextStatus ==
				Kernel::System::Architecture::CpuArchitectureStatus::UnsupportedArchitecture
					? ThreadManagerStatus::UnsupportedArchitecture : ThreadManagerStatus::ContextFailure;
			const ThreadManagerStatus cleanupStatus = ReleasePreparedUserThreadContext(*context);
			return cleanupStatus == ThreadManagerStatus::Success ? result : cleanupStatus;
		}

		context->UserInstructionAddress = userInstructionAddress;
		context->UserStackBaseAddress = stackBaseAddress;
		context->UserStackSizeBytes = stackSizeBytes;
		context->InitialUserStackPointer = initialUserStackPointer;
		context->Prepared = TRUE;
		return ThreadManagerStatus::Success;
#endif
	}

	ThreadManagerStatus ThreadManager::StartUserThreadContext(PreparedUserThreadContext& context)
	{
		(void)context;
		return ThreadManagerStatus::InvalidExecutionContext;
	}

	ThreadManagerStatus ThreadManager::ReleasePreparedUserThreadContext(PreparedUserThreadContext& context)
	{
		const ThreadManagerStatus allocationStatus = GetAllocationStatus();
		if (allocationStatus != ThreadManagerStatus::Success)
			return allocationStatus;
#if !defined(KERNEL_ARCH_X64) && !defined(KERNEL_ARCH_ARM64)
		(void)context;
		return ThreadManagerStatus::UnsupportedArchitecture;
#else
		if (!context.Prepared && !context.ProcessReferenceRetained &&
			!context.KernelExecutionStack.HasResources() && !context.StackExecutionContextRetained)
			return ThreadManagerStatus::InvalidState;
		context.Prepared = FALSE;
		if (context.StackExecutionContextRetained)
		{
			const Kernel::Memory::KernelStackStatus status =
				context.KernelExecutionStack.ReleaseExecutionContextReference();
			if (status != Kernel::Memory::KernelStackStatus::Success)
				return TranslateKernelStackStatus(status);
			context.StackExecutionContextRetained = FALSE;
		}
		if (context.KernelExecutionStack.HasResources())
		{
			const Kernel::Memory::KernelStackStatus status = context.KernelExecutionStack.Release();
			if (status != Kernel::Memory::KernelStackStatus::Success)
				return TranslateKernelStackStatus(status);
		}
		if (context.ProcessReferenceRetained)
		{
			const ProcessStatus status = ProcessManager::ReleaseThreadReference(context.OwningProcessId);
			if (status != ProcessStatus::Success)
				return TranslateProcessStatus(status);
			context.ProcessReferenceRetained = FALSE;
		}
		context.OwningProcessId = 0;
		context.UserInstructionAddress = 0;
		context.UserStackBaseAddress = 0;
		context.UserStackSizeBytes = 0;
		context.InitialUserStackPointer = 0;
#if defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
		context.NativeReturnContext = {};
#endif
		return ThreadManagerStatus::Success;
#endif
	}

	ThreadManagerStatus ThreadManager::Run()
	{
#if !defined(KERNEL_ARCH_X64) && !defined(KERNEL_ARCH_ARM64)
		return ThreadManagerStatus::UnsupportedArchitecture;
#else
	#if defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
		if (!SchedulerStackEntryActive)
		{
			const ThreadManagerStatus schedulingStatus = GetSchedulingStatus();
			if (schedulingStatus != ThreadManagerStatus::Success)
				return schedulingStatus;
			CpuInterruptState callerInterruptState{};
			if (CpuArchitecture::SaveAndDisableInterrupts(&callerInterruptState) != CpuArchitectureStatus::Success)
				return ThreadManagerStatus::UnsupportedArchitecture;
			InterruptStateRestore restoreCallerInterrupts(callerInterruptState);
			if (CpuArchitecture::RestoreInterrupts(callerInterruptState) != CpuArchitectureStatus::Success)
				return ThreadManagerStatus::UnsupportedArchitecture;
			BOOLEAN injectSchedulerStackAllocationFailure = FALSE;
			{
				Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
				if (!lock.Acquired())
					return ThreadManagerStatus::UnsupportedArchitecture;
				if (!IsInitialized)
					return ThreadManagerStatus::NotInitialized;
				if (IsSchedulerRunning || CurrentThread != nullptr)
					return ThreadManagerStatus::InvalidState;
				IsSchedulerRunning = TRUE;
#if defined(_DEBUG)
				injectSchedulerStackAllocationFailure = FailNextSchedulerStackAllocation;
				FailNextSchedulerStackAllocation = FALSE;
#endif
			}
			if (ProcessManager::SwitchThreadAddressSpace(0) != ProcessStatus::Success)
			{
				Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
				if (!lock.Acquired())
					return ThreadManagerStatus::UnsupportedArchitecture;
				IsSchedulerRunning = FALSE;
				return ThreadManagerStatus::KernelAddressSpaceFailure;
			}

			const auto stackStatus = injectSchedulerStackAllocationFailure
				? Kernel::Memory::KernelStackStatus::OutOfMemory
				: SchedulerStack.Allocate(
					SchedulerStackPages * Kernel::Memory::VirtualMemoryPageSize, 16);
			if (stackStatus != Kernel::Memory::KernelStackStatus::Success)
			{
				Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
				if (!lock.Acquired())
					return ThreadManagerStatus::UnsupportedArchitecture;
				IsSchedulerRunning = FALSE;
				return TranslateKernelStackStatus(stackStatus);
			}
			const auto retainStatus = SchedulerStack.RetainForExecutionContext();
			if (retainStatus != Kernel::Memory::KernelStackStatus::Success)
			{
				const auto releaseStatus = SchedulerStack.Release();
				Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
				if (!lock.Acquired())
					return ThreadManagerStatus::UnsupportedArchitecture;
				IsSchedulerRunning = FALSE;
				return releaseStatus == Kernel::Memory::KernelStackStatus::Success
					? TranslateKernelStackStatus(retainStatus) : TranslateKernelStackStatus(releaseStatus);
			}

			SchedulerContext = {};
			SchedulerCallerContext = {};
#if defined(_DEBUG)
			LastSchedulerStackBounds.StackLowerGuardAddress = SchedulerStack.GetLowerGuardAddress();
			LastSchedulerStackBounds.StackUsableBaseAddress = SchedulerStack.GetUsableBaseAddress();
			LastSchedulerStackBounds.StackTopAddress = SchedulerStack.GetTopAddress();
			LastSchedulerStackBounds.StackUpperGuardAddress = SchedulerStack.GetUpperGuardAddress();
			LastSchedulerStackBounds.ObservedStackAddress = 0;
			LastSchedulerStackBounds.StackExecutionContextReferences = 0;
			LastSchedulerStackBounds.LowerGuardUnmapped = FALSE;
			LastSchedulerStackBounds.UpperGuardUnmapped = FALSE;
			LastSchedulerStackBounds.SupervisorWritableNx = FALSE;
			LastSchedulerStackBounds.ReleasedAfterReturn = FALSE;
#endif
			const auto contextStatus = CpuArchitecture::InitializeContext(&SchedulerContext,
				reinterpret_cast<VOID_PTR>(static_cast<UINTN>(SchedulerStack.GetUsableBaseAddress())),
				SchedulerStack.GetMappedSize(), &GuardedSchedulerEntry, nullptr, &SchedulerCallerContext);
			if (contextStatus != CpuArchitectureStatus::Success)
			{
				const auto referenceStatus = SchedulerStack.ReleaseExecutionContextReference();
				const auto releaseStatus = referenceStatus == Kernel::Memory::KernelStackStatus::Success
					? SchedulerStack.Release() : referenceStatus;
				Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
				if (!lock.Acquired())
					return ThreadManagerStatus::UnsupportedArchitecture;
				IsSchedulerRunning = FALSE;
				return releaseStatus == Kernel::Memory::KernelStackStatus::Success
					? ThreadManagerStatus::ContextFailure : TranslateKernelStackStatus(releaseStatus);
			}

			SchedulerRunResult = ThreadManagerStatus::ContextFailure;
			SchedulerStackEntryActive = TRUE;
			const auto switchStatus = CpuArchitecture::SwitchContext(&SchedulerCallerContext, &SchedulerContext);
			SchedulerStackEntryActive = FALSE;
			SchedulerContext = {};
			SchedulerCallerContext = {};
			const auto referenceStatus = SchedulerStack.ReleaseExecutionContextReference();
			const auto releaseStatus = referenceStatus == Kernel::Memory::KernelStackStatus::Success
				? SchedulerStack.Release() : referenceStatus;
#if defined(_DEBUG)
			LastSchedulerStackBounds.ReleasedAfterReturn =
				releaseStatus == Kernel::Memory::KernelStackStatus::Success && !SchedulerStack.HasResources();
#endif
			{
				Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
				if (!lock.Acquired())
					return ThreadManagerStatus::UnsupportedArchitecture;
				IsSchedulerRunning = FALSE;
			}
			if (releaseStatus != Kernel::Memory::KernelStackStatus::Success)
				return TranslateKernelStackStatus(releaseStatus);
			return switchStatus == CpuArchitectureStatus::Success
				? SchedulerRunResult : ThreadManagerStatus::ContextFailure;
		}
	#endif

	#if defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
		SchedulerStackEntryActive = FALSE;
#endif
#if (defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)) && defined(_DEBUG)
		volatile UINT8 schedulerStackMarker = 0;
		LastSchedulerStackBounds.ObservedStackAddress = reinterpret_cast<UINTN>(&schedulerStackMarker);
		LastSchedulerStackBounds.StackExecutionContextReferences =
			SchedulerStack.GetExecutionContextReferenceCount();
		UINT64 translatedGuardAddress = 0;
		LastSchedulerStackBounds.LowerGuardUnmapped =
			Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(
				SchedulerStack.GetLowerGuardAddress(), &translatedGuardAddress) ==
			Kernel::Memory::VirtualMemoryStatus::AddressNotMapped;
		LastSchedulerStackBounds.UpperGuardUnmapped =
			Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(
				SchedulerStack.GetUpperGuardAddress(), &translatedGuardAddress) ==
			Kernel::Memory::VirtualMemoryStatus::AddressNotMapped;
		LastSchedulerStackBounds.SupervisorWritableNx = TRUE;
		for (UINTN pageOffset = 0; pageOffset < SchedulerStack.GetMappedSize();
			pageOffset += Kernel::Memory::VirtualMemoryPageSize)
		{
			Kernel::Memory::PagePermissions permissions = Kernel::Memory::PagePermissions::None;
			if (Kernel::Memory::VirtualMemoryManager::GetKernelPagePermissions(
				SchedulerStack.GetUsableBaseAddress() + pageOffset, &permissions) !=
				Kernel::Memory::VirtualMemoryStatus::Success ||
				permissions != Kernel::Memory::PagePermissions::Writable)
			{
				LastSchedulerStackBounds.SupervisorWritableNx = FALSE;
				break;
			}
		}
#endif
		for (;;)
		{
			Kernel::System::Architecture::CpuInterruptState schedulerInterruptState{};
			if (CpuArchitecture::SaveAndDisableInterrupts(&schedulerInterruptState) !=
				CpuArchitectureStatus::Success)
			{
				Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
				if (lock.Acquired())
					IsSchedulerRunning = FALSE;
				return ThreadManagerStatus::UnsupportedArchitecture;
			}

			KernelThread* nextThread = nullptr;
			BOOLEAN hasBlockedThreads = FALSE;
			BOOLEAN hasFaultedThreads = FALSE;
			BOOLEAN waitForInterrupt = FALSE;
			ThreadManagerStatus noRunnableStatus = ThreadManagerStatus::Success;
			ThreadManagerStatus faultStatus = ThreadManagerStatus::ContextFailure;
			{
				Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
				if (!lock.Acquired())
				{
					CpuArchitecture::RestoreInterrupts(schedulerInterruptState);
					return ThreadManagerStatus::UnsupportedArchitecture;
				}
				for (UINTN offset = 0; offset < MaximumKernelThreads; ++offset)
				{
					const UINTN index = (NextScheduleIndex + offset) % MaximumKernelThreads;
					if (Threads[index].State == KernelThreadState::Blocked)
						hasBlockedThreads = TRUE;
					else if (Threads[index].State == KernelThreadState::Faulted)
					{
						hasFaultedThreads = TRUE;
						faultStatus = Threads[index].FaultStatus;
					}
					if (Threads[index].State == KernelThreadState::Ready)
					{
						nextThread = &Threads[index];
						NextScheduleIndex = (index + 1) % MaximumKernelThreads;
						break;
					}
				}
				if (nextThread == nullptr)
				{
					if (hasFaultedThreads)
					{
						IsSchedulerRunning = FALSE;
						noRunnableStatus = faultStatus;
					}
					else if (hasBlockedThreads)
						waitForInterrupt = TRUE;
					else
						IsSchedulerRunning = FALSE;
				}
				else
				{
					nextThread->State = KernelThreadState::Running;
					CurrentThread = nextThread;
				}
			}
			if (nextThread == nullptr)
			{
				if (!waitForInterrupt)
				{
					CpuArchitecture::RestoreInterrupts(schedulerInterruptState);
					return noRunnableStatus;
				}

				Preemption::ClearRescheduleRequest();
				// ARM64 keeps IRQs masked through WFI so a pending timer cannot be lost before the wait.
				const CpuArchitectureStatus waitStatus =
#if defined(KERNEL_ARCH_X64)
					CpuArchitecture::EnableInterruptsAndWait();
#else
					CpuArchitecture::WaitForInterrupt();
#endif
				const CpuArchitectureStatus restoreStatus =
					CpuArchitecture::RestoreInterrupts(schedulerInterruptState);
				if (waitStatus != CpuArchitectureStatus::Success ||
					restoreStatus != CpuArchitectureStatus::Success)
				{
					Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
					if (lock.Acquired())
						IsSchedulerRunning = FALSE;
					return ThreadManagerStatus::UnsupportedArchitecture;
				}
				continue;
			}

			Preemption::ClearRescheduleRequest();

			if (ProcessManager::SwitchThreadAddressSpace(nextThread->OwningProcessId) !=
				ProcessStatus::Success)
			{
				const ProcessStatus restoreStatus = ProcessManager::SwitchThreadAddressSpace(0);
				{
					Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
					if (!lock.Acquired())
						return ThreadManagerStatus::UnsupportedArchitecture;
					CurrentThread = nullptr;
#if defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
					nextThread->InterruptPreempted = FALSE;
#endif
					nextThread->FaultStatus = restoreStatus == ProcessStatus::Success
						? ThreadManagerStatus::AddressSpaceFailure
						: ThreadManagerStatus::KernelAddressSpaceFailure;
					nextThread->State = KernelThreadState::Faulted;
					WakeJoiners(*nextThread);
					IsSchedulerRunning = FALSE;
				}
				CpuArchitecture::RestoreInterrupts(schedulerInterruptState);
				return restoreStatus == ProcessStatus::Success
					? ThreadManagerStatus::AddressSpaceFailure
					: ThreadManagerStatus::KernelAddressSpaceFailure;
			}

			const CpuArchitectureStatus contextStatus =
				CpuArchitecture::SwitchContext(&SchedulerContext, &nextThread->Context);
			const ProcessStatus kernelAddressSpaceStatus = ProcessManager::SwitchThreadAddressSpace(0);
			if (kernelAddressSpaceStatus != ProcessStatus::Success)
			{
				{
					Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
					if (!lock.Acquired())
						return ThreadManagerStatus::UnsupportedArchitecture;
					CurrentThread = nullptr;
#if defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
					nextThread->InterruptPreempted = FALSE;
#endif
					nextThread->FaultStatus = ThreadManagerStatus::KernelAddressSpaceFailure;
					nextThread->State = KernelThreadState::Faulted;
					WakeJoiners(*nextThread);
					IsSchedulerRunning = FALSE;
				}
				CpuArchitecture::RestoreInterrupts(schedulerInterruptState);
				return ThreadManagerStatus::KernelAddressSpaceFailure;
			}
			if (contextStatus != CpuArchitectureStatus::Success)
			{
				{
					Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
					if (!lock.Acquired())
						return ThreadManagerStatus::UnsupportedArchitecture;
					if (CurrentThread == nextThread)
						CurrentThread = nullptr;
					if (nextThread->State == KernelThreadState::Running)
						nextThread->State = KernelThreadState::Ready;
					IsSchedulerRunning = FALSE;
				}
				CpuArchitecture::RestoreInterrupts(schedulerInterruptState);
				return ThreadManagerStatus::ContextFailure;
			}

			VOID_PTR stackToFree = nullptr;
			ProcessId processReferenceToRelease = 0;
			ThreadManagerStatus returnedThreadStatus = ThreadManagerStatus::Success;
			{
				Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
				if (!lock.Acquired())
				{
					returnedThreadStatus = ThreadManagerStatus::UnsupportedArchitecture;
				}
				else
				{
#if defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
					const BOOLEAN interruptPreempted = CurrentThread == nullptr &&
						nextThread->State == KernelThreadState::Ready && nextThread->InterruptPreempted;
#else
					const BOOLEAN interruptPreempted = FALSE;
#endif
					if ((!interruptPreempted && CurrentThread != nextThread) ||
						(nextThread->State != KernelThreadState::Ready &&
							nextThread->State != KernelThreadState::Blocked &&
							nextThread->State != KernelThreadState::ExitRequested))
					{
#if defined(_DEBUG)
						nextThread->FaultPoint = KernelThreadInformation::FaultPointForTesting::InvalidReturnedState;
						nextThread->StateBeforeFault = nextThread->State;
						nextThread->CurrentThreadMatched = CurrentThread == nextThread;
						nextThread->WasInterruptPreempted = interruptPreempted;
#endif
						CurrentThread = nullptr;
#if defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
						nextThread->InterruptPreempted = FALSE;
#endif
						nextThread->FaultStatus = ThreadManagerStatus::ContextFailure;
						nextThread->State = KernelThreadState::Faulted;
							WakeJoiners(*nextThread);
						IsSchedulerRunning = FALSE;
						returnedThreadStatus = ThreadManagerStatus::ContextFailure;
					}
					CurrentThread = nullptr;
					if (nextThread->State == KernelThreadState::ExitRequested)
					{
#if defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
						if (nextThread->InterruptPreempted)
						{
#if defined(_DEBUG)
							nextThread->FaultPoint = KernelThreadInformation::FaultPointForTesting::PreemptedThreadExit;
							nextThread->StateBeforeFault = nextThread->State;
							nextThread->CurrentThreadMatched = CurrentThread == nextThread;
							nextThread->WasInterruptPreempted = TRUE;
#endif
							nextThread->InterruptPreempted = FALSE;
							nextThread->FaultStatus = ThreadManagerStatus::ContextFailure;
							nextThread->State = KernelThreadState::Faulted;
						WakeJoiners(*nextThread);
							IsSchedulerRunning = FALSE;
							returnedThreadStatus = ThreadManagerStatus::ContextFailure;
						}
#endif
						else
						{
							if (nextThread->WaitingForId != 0)
								nextThread->WaitingForId = 0;
							stackToFree = nextThread->Stack;
							processReferenceToRelease = nextThread->OwningProcessId;
							if (stackToFree == nullptr)
							{
								nextThread->FaultStatus = ThreadManagerStatus::ContextFailure;
								nextThread->State = KernelThreadState::Faulted;
								WakeJoiners(*nextThread);
								IsSchedulerRunning = FALSE;
								returnedThreadStatus = ThreadManagerStatus::ContextFailure;
							}
							else
								nextThread->State = KernelThreadState::Reaping;
						}
					}
				}
			}
#if defined(KERNEL_ARCH_ARM64)
			if (CpuArchitecture::RestoreInterrupts(schedulerInterruptState) !=
				CpuArchitectureStatus::Success)
				return ThreadManagerStatus::UnsupportedArchitecture;
#endif
			if (returnedThreadStatus != ThreadManagerStatus::Success)
				return returnedThreadStatus;

			if (stackToFree != nullptr)
			{
				const ThreadManagerStatus freeStatus = ReleaseThreadStackResources(*nextThread);
				if (freeStatus != ThreadManagerStatus::Success)
				{
					Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
					if (!lock.Acquired())
						return ThreadManagerStatus::UnsupportedArchitecture;
					nextThread->FaultStatus = freeStatus;
					nextThread->State = KernelThreadState::Faulted;
					WakeJoiners(*nextThread);
					IsSchedulerRunning = FALSE;
					return freeStatus;
				}
				const ProcessStatus processStatus = processReferenceToRelease == 0
					? ProcessStatus::Success
					: ProcessManager::ReleaseThreadReference(processReferenceToRelease);
				Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
				if (!lock.Acquired())
					return ThreadManagerStatus::UnsupportedArchitecture;
				if (processStatus != ProcessStatus::Success)
				{
					nextThread->Stack = nullptr;
					nextThread->FaultStatus = ThreadManagerStatus::ProcessFailure;
					nextThread->State = KernelThreadState::Faulted;
					WakeJoiners(*nextThread);
					IsSchedulerRunning = FALSE;
					return ThreadManagerStatus::ProcessFailure;
				}
				nextThread->Stack = nullptr;
				nextThread->OwningProcessId = 0;
				nextThread->State = KernelThreadState::Terminated;
				WakeJoiners(*nextThread);
			}
		}
#endif
	}

	ThreadManagerStatus ThreadManager::Yield()
	{
#if !defined(KERNEL_ARCH_X64) && !defined(KERNEL_ARCH_ARM64)
		return ThreadManagerStatus::UnsupportedArchitecture;
#else
		const ThreadManagerStatus schedulingStatus = GetSchedulingStatus();
		if (schedulingStatus != ThreadManagerStatus::Success)
			return schedulingStatus;
		KernelThread* yieldingThread = nullptr;
		{
			Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
			if (!lock.Acquired())
				return ThreadManagerStatus::UnsupportedArchitecture;
			if (!IsInitialized)
				return ThreadManagerStatus::NotInitialized;
			if (!IsSchedulerRunning || CurrentThread == nullptr ||
				CurrentThread->State != KernelThreadState::Running)
				return ThreadManagerStatus::InvalidState;
			yieldingThread = CurrentThread;
			yieldingThread->State = KernelThreadState::Ready;
		}

		const CpuArchitectureStatus contextStatus =
			CpuArchitecture::SwitchContext(&yieldingThread->Context, &SchedulerContext);
		if (contextStatus != CpuArchitectureStatus::Success)
		{
			Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
			if (!lock.Acquired())
				return ThreadManagerStatus::UnsupportedArchitecture;
			if (yieldingThread->State == KernelThreadState::Ready)
				yieldingThread->State = KernelThreadState::Running;
			return ThreadManagerStatus::ContextFailure;
		}

		Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
		if (!lock.Acquired())
			return ThreadManagerStatus::UnsupportedArchitecture;
		return CurrentThread == yieldingThread &&
			yieldingThread->State == KernelThreadState::Running
			? ThreadManagerStatus::Success : ThreadManagerStatus::InvalidState;
#endif
	}

	ThreadManagerStatus ThreadManager::BlockCurrent()
	{
#if !defined(KERNEL_ARCH_X64) && !defined(KERNEL_ARCH_ARM64)
		return ThreadManagerStatus::UnsupportedArchitecture;
#else
		const ThreadManagerStatus blockingStatus = GetBlockingStatus();
		if (blockingStatus != ThreadManagerStatus::Success)
			return blockingStatus;
		KernelThread* blockedThread = nullptr;
		{
			Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
			if (!lock.Acquired())
				return ThreadManagerStatus::UnsupportedArchitecture;
			if (!IsInitialized)
				return ThreadManagerStatus::NotInitialized;
			if (!IsSchedulerRunning || CurrentThread == nullptr ||
				CurrentThread->State != KernelThreadState::Running)
				return ThreadManagerStatus::InvalidState;
			blockedThread = CurrentThread;
			blockedThread->WakeDeadlineTicks = 0;
			blockedThread->WakeStatus = ThreadManagerStatus::Success;
			blockedThread->HasWakeDeadline = FALSE;
			blockedThread->State = KernelThreadState::Blocked;
		}

		const CpuArchitectureStatus contextStatus =
			CpuArchitecture::SwitchContext(&blockedThread->Context, &SchedulerContext);
		if (contextStatus != CpuArchitectureStatus::Success)
		{
			Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
			if (!lock.Acquired())
				return ThreadManagerStatus::UnsupportedArchitecture;
			if (blockedThread->State == KernelThreadState::Blocked)
				blockedThread->State = KernelThreadState::Running;
			return ThreadManagerStatus::ContextFailure;
		}

		Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
		if (!lock.Acquired())
			return ThreadManagerStatus::UnsupportedArchitecture;
		return CurrentThread == blockedThread &&
			blockedThread->State == KernelThreadState::Running
			? ThreadManagerStatus::Success : ThreadManagerStatus::InvalidState;
#endif
	}

	ThreadManagerStatus ThreadManager::Wake(KernelThreadId threadId)
	{
		if (threadId == 0)
			return ThreadManagerStatus::InvalidParameters;
#if !defined(KERNEL_ARCH_X64) && !defined(KERNEL_ARCH_ARM64)
		return ThreadManagerStatus::UnsupportedArchitecture;
#else
		Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
		if (!lock.Acquired())
			return ThreadManagerStatus::UnsupportedArchitecture;
		if (!IsInitialized)
			return ThreadManagerStatus::NotInitialized;
		KernelThread* thread = FindThread(threadId);
		if (thread == nullptr)
			return ThreadManagerStatus::InvalidThread;
		if (thread->State != KernelThreadState::Blocked || thread->WaitingForId != 0 ||
			thread->WaitingForEvent != nullptr)
			return ThreadManagerStatus::InvalidState;
		thread->WakeDeadlineTicks = 0;
		thread->WakeStatus = ThreadManagerStatus::Success;
		thread->HasWakeDeadline = FALSE;
		thread->State = KernelThreadState::Ready;
		return ThreadManagerStatus::Success;
#endif
	}

	ThreadManagerStatus ThreadManager::WaitForEvent(KernelEvent& event)
	{
#if !defined(KERNEL_ARCH_X64) && !defined(KERNEL_ARCH_ARM64)
		(void)event;
		return ThreadManagerStatus::UnsupportedArchitecture;
#else
		const ThreadManagerStatus blockingStatus = GetBlockingStatus();
		if (blockingStatus != ThreadManagerStatus::Success)
			return blockingStatus;
		KernelThread* waitingThread = nullptr;
		{
			Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
			if (!lock.Acquired())
				return ThreadManagerStatus::UnsupportedArchitecture;
			if (!IsInitialized)
				return ThreadManagerStatus::NotInitialized;
			if (!IsSchedulerRunning || CurrentThread == nullptr ||
				CurrentThread->State != KernelThreadState::Running ||
				CurrentThread->WaitingForId != 0 || CurrentThread->WaitingForEvent != nullptr)
				return ThreadManagerStatus::InvalidState;
			if (event.Signaled)
				return ThreadManagerStatus::Success;
			waitingThread = CurrentThread;
			waitingThread->WaitingForEvent = &event;
			waitingThread->State = KernelThreadState::Blocked;
		}

		const CpuArchitectureStatus contextStatus =
			CpuArchitecture::SwitchContext(&waitingThread->Context, &SchedulerContext);
		if (contextStatus != CpuArchitectureStatus::Success)
		{
			Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
			if (!lock.Acquired())
				return ThreadManagerStatus::UnsupportedArchitecture;
			if (waitingThread->WaitingForEvent == &event)
				waitingThread->WaitingForEvent = nullptr;
			if (waitingThread->State == KernelThreadState::Blocked ||
				waitingThread->State == KernelThreadState::Ready)
				waitingThread->State = KernelThreadState::Running;
			return ThreadManagerStatus::ContextFailure;
		}

		Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
		if (!lock.Acquired())
			return ThreadManagerStatus::UnsupportedArchitecture;
		return CurrentThread == waitingThread && waitingThread->State == KernelThreadState::Running &&
			waitingThread->WaitingForEvent == nullptr
			? ThreadManagerStatus::Success : ThreadManagerStatus::InvalidState;
#endif
	}

	ThreadManagerStatus ThreadManager::WaitForEventUntil(KernelEvent& event, UINT64 deadlineTicks)
	{
#if !defined(KERNEL_ARCH_X64) && !defined(KERNEL_ARCH_ARM64)
		(void)event;
		(void)deadlineTicks;
		return ThreadManagerStatus::UnsupportedArchitecture;
#else
		{
			Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
			if (!lock.Acquired())
				return ThreadManagerStatus::UnsupportedArchitecture;
			if (!IsInitialized)
				return ThreadManagerStatus::NotInitialized;
			if (event.Signaled)
				return ThreadManagerStatus::Success;
		}

		const ThreadManagerStatus blockingStatus = GetBlockingStatus();
		if (blockingStatus != ThreadManagerStatus::Success)
			return blockingStatus;
		{
			Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
			if (!lock.Acquired())
				return ThreadManagerStatus::UnsupportedArchitecture;
			if (!IsInitialized)
				return ThreadManagerStatus::NotInitialized;
			if (event.Signaled)
				return ThreadManagerStatus::Success;
			if (!IsSchedulerRunning || CurrentThread == nullptr ||
				CurrentThread->State != KernelThreadState::Running)
				return ThreadManagerStatus::InvalidExecutionContext;
		}

		Kernel::System::Time::MonotonicClockReading reading{};
#if defined(_DEBUG)
		if (FailNextWakeDeadlineClockRead)
		{
			FailNextWakeDeadlineClockRead = FALSE;
			Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
			if (!lock.Acquired())
				return ThreadManagerStatus::UnsupportedArchitecture;
			if (!IsInitialized)
				return ThreadManagerStatus::NotInitialized;
			return event.Signaled ? ThreadManagerStatus::Success : ThreadManagerStatus::ClockUnavailable;
		}
#endif
		if (Kernel::System::Time::KernelClock::ReadMonotonicClock(&reading) !=
			Kernel::System::Time::MonotonicClockStatus::Success || reading.FrequencyHz == 0)
		{
			Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
			if (!lock.Acquired())
				return ThreadManagerStatus::UnsupportedArchitecture;
			if (!IsInitialized)
				return ThreadManagerStatus::NotInitialized;
			return event.Signaled ? ThreadManagerStatus::Success : ThreadManagerStatus::ClockUnavailable;
		}
		if (reading.Ticks >= deadlineTicks)
		{
			Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
			if (!lock.Acquired())
				return ThreadManagerStatus::UnsupportedArchitecture;
			if (!IsInitialized)
				return ThreadManagerStatus::NotInitialized;
			return event.Signaled ? ThreadManagerStatus::Success : ThreadManagerStatus::TimedOut;
		}

		UINT64 timerTicks = 0;
#if defined(_DEBUG)
		if (FailNextWakeDeadlineTimerRead)
		{
			FailNextWakeDeadlineTimerRead = FALSE;
			Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
			if (!lock.Acquired())
				return ThreadManagerStatus::UnsupportedArchitecture;
			if (!IsInitialized)
				return ThreadManagerStatus::NotInitialized;
			return event.Signaled ? ThreadManagerStatus::Success : ThreadManagerStatus::TimerUnavailable;
		}
#endif
		if (Kernel::System::Interrupts::InterruptArchitecture::ReadLocalTimerTicks(&timerTicks) !=
			Kernel::System::Interrupts::InterruptArchitectureStatus::Success)
		{
			Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
			if (!lock.Acquired())
				return ThreadManagerStatus::UnsupportedArchitecture;
			if (!IsInitialized)
				return ThreadManagerStatus::NotInitialized;
			return event.Signaled ? ThreadManagerStatus::Success : ThreadManagerStatus::TimerUnavailable;
		}
		(void)timerTicks;
		return BlockCurrentUntil(&event, deadlineTicks, TRUE);
#endif
	}

	ThreadManagerStatus ThreadManager::BlockCurrentUntil(KernelEvent* event,
		UINT64 deadlineTicks, BOOLEAN hasDeadline)
	{
#if !defined(KERNEL_ARCH_X64) && !defined(KERNEL_ARCH_ARM64)
		(void)event;
		(void)deadlineTicks;
		(void)hasDeadline;
		return ThreadManagerStatus::UnsupportedArchitecture;
#else
		const ThreadManagerStatus blockingStatus = GetBlockingStatus();
		if (blockingStatus != ThreadManagerStatus::Success)
			return blockingStatus;
		KernelThread* waitingThread = nullptr;
		{
			Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
			if (!lock.Acquired())
				return ThreadManagerStatus::UnsupportedArchitecture;
			if (!IsInitialized)
				return ThreadManagerStatus::NotInitialized;
			if (!IsSchedulerRunning || CurrentThread == nullptr ||
				CurrentThread->State != KernelThreadState::Running ||
				CurrentThread->WaitingForId != 0 || CurrentThread->WaitingForEvent != nullptr ||
				CurrentThread->HasWakeDeadline)
				return ThreadManagerStatus::InvalidState;
			if (event != nullptr && event->Signaled)
				return ThreadManagerStatus::Success;
			waitingThread = CurrentThread;
			waitingThread->WaitingForEvent = event;
			waitingThread->WakeDeadlineTicks = deadlineTicks;
			waitingThread->WakeStatus = ThreadManagerStatus::Success;
			waitingThread->HasWakeDeadline = hasDeadline;
			waitingThread->State = KernelThreadState::Blocked;
		}
	#if defined(_DEBUG)
		if (TimedWaitContextSwitchHook != nullptr)
		{
			const KernelThreadEntry callback = TimedWaitContextSwitchHook;
			VOID_PTR callbackArgument = TimedWaitContextSwitchHookArgument;
			TimedWaitContextSwitchHook = nullptr;
			TimedWaitContextSwitchHookArgument = nullptr;
			callback(callbackArgument);
		}
	#endif

		const CpuArchitectureStatus contextStatus =
			CpuArchitecture::SwitchContext(&waitingThread->Context, &SchedulerContext);
		if (contextStatus != CpuArchitectureStatus::Success)
		{
			Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
			if (!lock.Acquired())
				return ThreadManagerStatus::UnsupportedArchitecture;
			if (waitingThread->WaitingForEvent == event)
				waitingThread->WaitingForEvent = nullptr;
			waitingThread->HasWakeDeadline = FALSE;
			waitingThread->WakeDeadlineTicks = 0;
			if (waitingThread->State == KernelThreadState::Blocked ||
				waitingThread->State == KernelThreadState::Ready)
				waitingThread->State = KernelThreadState::Running;
			return ThreadManagerStatus::ContextFailure;
		}

		Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
		if (!lock.Acquired())
			return ThreadManagerStatus::UnsupportedArchitecture;
		if (CurrentThread != waitingThread || waitingThread->State != KernelThreadState::Running)
			return ThreadManagerStatus::InvalidState;
		const ThreadManagerStatus wakeStatus = waitingThread->WakeStatus;
		waitingThread->WaitingForEvent = nullptr;
		waitingThread->HasWakeDeadline = FALSE;
		waitingThread->WakeDeadlineTicks = 0;
		waitingThread->WakeStatus = ThreadManagerStatus::Success;
		return wakeStatus;
#endif
	}

	ThreadManagerStatus ThreadManager::WaitForEventFor(KernelEvent& event,
		UINT64 durationMilliseconds)
	{
	#if !defined(KERNEL_ARCH_X64) && !defined(KERNEL_ARCH_ARM64)
		(void)event;
		(void)durationMilliseconds;
		return ThreadManagerStatus::UnsupportedArchitecture;
	#else
		{
			Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
			if (!lock.Acquired())
				return ThreadManagerStatus::UnsupportedArchitecture;
			if (!IsInitialized)
				return ThreadManagerStatus::NotInitialized;
			if (event.Signaled)
				return ThreadManagerStatus::Success;
			if (durationMilliseconds == 0)
				return ThreadManagerStatus::TimedOut;
		}
		UINT64 deadlineTicks = 0;
		const ThreadManagerStatus deadlineStatus = ComputeWakeDeadline(durationMilliseconds,
			&deadlineTicks);
		if (deadlineStatus != ThreadManagerStatus::Success)
		{
			Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
			if (!lock.Acquired())
				return ThreadManagerStatus::UnsupportedArchitecture;
			if (!IsInitialized)
				return ThreadManagerStatus::NotInitialized;
			return event.Signaled ? ThreadManagerStatus::Success : deadlineStatus;
		}
		return BlockCurrentUntil(&event, deadlineTicks, TRUE);
	#endif
	}

	ThreadManagerStatus ThreadManager::SleepForMilliseconds(UINT64 durationMilliseconds)
	{
	#if !defined(KERNEL_ARCH_X64) && !defined(KERNEL_ARCH_ARM64)
		(void)durationMilliseconds;
		return ThreadManagerStatus::UnsupportedArchitecture;
	#else
		if (durationMilliseconds == 0)
			return ThreadManagerStatus::Success;
		UINT64 deadlineTicks = 0;
		const ThreadManagerStatus deadlineStatus = ComputeWakeDeadline(durationMilliseconds,
			&deadlineTicks);
		return deadlineStatus == ThreadManagerStatus::Success
			? BlockCurrentUntil(nullptr, deadlineTicks, TRUE) : deadlineStatus;
	#endif
	}

	void ThreadManager::NotifyTimerInterrupt()
	{
#if defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
		if (!IsInitialized)
			return;
		UINT64 currentTicks = 0;
		BOOLEAN clockAvailable = TRUE;
#if defined(_DEBUG)
		if (FailNextTimedWakeClockRead)
		{
			FailNextTimedWakeClockRead = FALSE;
			clockAvailable = FALSE;
		}
#endif
		clockAvailable = clockAvailable &&
			Kernel::System::Time::KernelClock::ReadMonotonicTicks(&currentTicks) ==
			Kernel::System::Time::MonotonicClockStatus::Success;
		Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
		if (!lock.Acquired())
			return;
		for (UINTN index = 0; index < MaximumKernelThreads; ++index)
		{
			KernelThread& thread = Threads[index];
			if (thread.State != KernelThreadState::Blocked || !thread.HasWakeDeadline ||
				(clockAvailable && currentTicks < thread.WakeDeadlineTicks))
				continue;
			const BOOLEAN eventWait = thread.WaitingForEvent != nullptr;
			thread.WaitingForEvent = nullptr;
			thread.WakeDeadlineTicks = 0;
			thread.HasWakeDeadline = FALSE;
			thread.WakeStatus = clockAvailable
				? (eventWait ? ThreadManagerStatus::TimedOut : ThreadManagerStatus::Success)
				: ThreadManagerStatus::ClockUnavailable;
			thread.State = KernelThreadState::Ready;
			Preemption::RequestReschedule();
		}
#endif
	}

#if defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
	void ThreadManager::ScheduleFromInterrupt(VOID_PTR interruptFrame)
	{
		const Preemption::State preemptionState = Preemption::GetState();
		if (interruptFrame == nullptr ||
			!preemptionState.AccountingValid || preemptionState.DisableDepth != 0 ||
			preemptionState.InterruptNesting != 0 || !Preemption::CanSchedule(preemptionState) ||
			!preemptionState.ReschedulePending)
			return;

#if defined(KERNEL_ARCH_X64)
		auto* frame = static_cast<Kernel::System::Interrupts::TrapFrameX64*>(interruptFrame);
		if (frame->Vector != Kernel::System::Interrupts::LocalTimerInterruptVector ||
			(frame->CodeSegment & 3) != 0)
			return;
#elif defined(KERNEL_ARCH_ARM64)
		auto* frame = static_cast<Kernel::System::Interrupts::TrapFrameARM64*>(interruptFrame);
		if (frame->ExceptionVector != 5 || (frame->SavedProgramStatus & 0xF) != 0x5)
			return;
#endif

		KernelThread* preemptedThread = nullptr;
		{
			Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
			if (!lock.Acquired() || !IsInitialized || !IsSchedulerRunning ||
				CurrentThread == nullptr || CurrentThread->State != KernelThreadState::Running ||
				CurrentThread->Stack == nullptr || CurrentThread->InterruptPreempted)
				return;

			preemptedThread = CurrentThread;
			preemptedThread->InterruptPreempted = TRUE;
			preemptedThread->State = KernelThreadState::Ready;
			CurrentThread = nullptr;
			Preemption::ClearRescheduleRequest();
		}

		// Save the dispatch continuation on the interrupted thread's stack; the architecture
		// exception stub restores its captured frame after the continuation resumes.
		const CpuArchitectureStatus switchStatus =
			CpuArchitecture::SwitchContext(&preemptedThread->Context, &SchedulerContext);
		if (switchStatus == CpuArchitectureStatus::Success)
		{
			Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
			if (lock.Acquired())
				preemptedThread->InterruptPreempted = FALSE;
			return;
		}

		{
			Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
			if (!lock.Acquired())
				return;
			preemptedThread->InterruptPreempted = FALSE;
			preemptedThread->State = KernelThreadState::Running;
			CurrentThread = preemptedThread;
			Preemption::RequestReschedule();
		}
	}
#endif

	ThreadManagerStatus ThreadManager::SignalEvent(KernelEvent& event)
	{
#if !defined(KERNEL_ARCH_X64) && !defined(KERNEL_ARCH_ARM64)
		(void)event;
		return ThreadManagerStatus::UnsupportedArchitecture;
#else
		Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
		if (!lock.Acquired())
			return ThreadManagerStatus::UnsupportedArchitecture;
		if (!IsInitialized)
			return ThreadManagerStatus::NotInitialized;
		event.Signaled = TRUE;
		for (UINTN index = 0; index < MaximumKernelThreads; ++index)
		{
			KernelThread& thread = Threads[index];
			if (thread.State == KernelThreadState::Blocked && thread.WaitingForEvent == &event)
			{
				thread.WaitingForEvent = nullptr;
				thread.WakeDeadlineTicks = 0;
				thread.HasWakeDeadline = FALSE;
				thread.WakeStatus = ThreadManagerStatus::Success;
				thread.State = KernelThreadState::Ready;
				Preemption::RequestReschedule();
			}
		}
		return ThreadManagerStatus::Success;
#endif
	}

	ThreadManagerStatus ThreadManager::ResetEvent(KernelEvent& event)
	{
#if !defined(KERNEL_ARCH_X64) && !defined(KERNEL_ARCH_ARM64)
		(void)event;
		return ThreadManagerStatus::UnsupportedArchitecture;
#else
		Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
		if (!lock.Acquired())
			return ThreadManagerStatus::UnsupportedArchitecture;
		if (!IsInitialized)
			return ThreadManagerStatus::NotInitialized;
		event.Signaled = FALSE;
		return ThreadManagerStatus::Success;
#endif
	}

	ThreadManagerStatus ThreadManager::Join(KernelThreadId threadId)
	{
		if (threadId == 0)
			return ThreadManagerStatus::InvalidParameters;
#if !defined(KERNEL_ARCH_X64) && !defined(KERNEL_ARCH_ARM64)
		return ThreadManagerStatus::UnsupportedArchitecture;
#else
		const ThreadManagerStatus blockingStatus = GetBlockingStatus();
		if (blockingStatus != ThreadManagerStatus::Success)
			return blockingStatus;
		KernelThread* joiningThread = nullptr;
		KernelThread* targetThread = nullptr;
		{
			Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
			if (!lock.Acquired())
				return ThreadManagerStatus::UnsupportedArchitecture;
			if (!IsInitialized)
				return ThreadManagerStatus::NotInitialized;
			targetThread = FindThread(threadId);
			if (targetThread == nullptr)
				return ThreadManagerStatus::InvalidThread;
			if (targetThread == CurrentThread)
				return ThreadManagerStatus::InvalidState;
			if (targetThread->State == KernelThreadState::Terminated)
				return ThreadManagerStatus::Success;
			if (targetThread->State == KernelThreadState::Faulted)
				return GetThreadFaultStatus(*targetThread);
			if (!IsSchedulerRunning || CurrentThread == nullptr ||
				CurrentThread->State != KernelThreadState::Running ||
				CurrentThread->WaitingForId != 0 || CurrentThread->WaitingForEvent != nullptr ||
				targetThread->State == KernelThreadState::Reaping)
				return ThreadManagerStatus::InvalidState;
			joiningThread = CurrentThread;
			KernelThread* dependency = targetThread;
			for (UINTN depth = 0; depth < MaximumKernelThreads; ++depth)
			{
				if (dependency == joiningThread)
					return ThreadManagerStatus::Deadlock;
				if (dependency->WaitingForId == 0)
					break;
				dependency = FindThread(dependency->WaitingForId);
				if (dependency == nullptr)
					return ThreadManagerStatus::InvalidState;
			}
			joiningThread->WaitingForId = targetThread->Id;
			joiningThread->WakeDeadlineTicks = 0;
			joiningThread->WakeStatus = ThreadManagerStatus::Success;
			joiningThread->HasWakeDeadline = FALSE;
			joiningThread->State = KernelThreadState::Blocked;
		}

		const CpuArchitectureStatus contextStatus =
			CpuArchitecture::SwitchContext(&joiningThread->Context, &SchedulerContext);
		if (contextStatus != CpuArchitectureStatus::Success)
		{
			Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
			if (!lock.Acquired())
				return ThreadManagerStatus::UnsupportedArchitecture;
			joiningThread->WaitingForId = 0;
			if (joiningThread->State == KernelThreadState::Blocked)
				joiningThread->State = KernelThreadState::Running;
			return ThreadManagerStatus::ContextFailure;
		}

		Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
		if (!lock.Acquired())
			return ThreadManagerStatus::UnsupportedArchitecture;
		if (CurrentThread != joiningThread || joiningThread->State != KernelThreadState::Running)
			return ThreadManagerStatus::InvalidState;
		targetThread = FindThread(threadId);
		if (targetThread == nullptr)
			return ThreadManagerStatus::InvalidThread;
		if (joiningThread->WaitingForId != threadId)
			return ThreadManagerStatus::InvalidState;
		joiningThread->WaitingForId = 0;
		if (targetThread->State == KernelThreadState::Terminated)
			return ThreadManagerStatus::Success;
		return targetThread->State == KernelThreadState::Faulted
			? GetThreadFaultStatus(*targetThread) : ThreadManagerStatus::InvalidState;
#endif
	}

	ThreadManagerStatus ThreadManager::GetCurrentProcessId(ProcessId* processId)
	{
		if (processId == nullptr)
			return ThreadManagerStatus::InvalidParameters;
		*processId = 0;
#if !defined(KERNEL_ARCH_X64) && !defined(KERNEL_ARCH_ARM64)
		return ThreadManagerStatus::UnsupportedArchitecture;
#else
		Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
		if (!lock.Acquired())
			return ThreadManagerStatus::UnsupportedArchitecture;
		if (!IsInitialized)
			return ThreadManagerStatus::NotInitialized;
		if (!IsSchedulerRunning || CurrentThread == nullptr ||
			CurrentThread->State != KernelThreadState::Running)
			return ThreadManagerStatus::InvalidState;
		*processId = CurrentThread->OwningProcessId;
		return ThreadManagerStatus::Success;
#endif
	}

	ThreadManagerStatus ThreadManager::GetInformation(KernelThreadId threadId,
		KernelThreadInformation* information)
	{
		if (threadId == 0 || information == nullptr)
			return ThreadManagerStatus::InvalidParameters;
#if !defined(KERNEL_ARCH_X64) && !defined(KERNEL_ARCH_ARM64)
		return ThreadManagerStatus::UnsupportedArchitecture;
#else
		Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
		if (!lock.Acquired())
			return ThreadManagerStatus::UnsupportedArchitecture;
		if (!IsInitialized)
			return ThreadManagerStatus::NotInitialized;
		const KernelThread* thread = FindThread(threadId);
		if (thread == nullptr)
			return ThreadManagerStatus::InvalidThread;
		information->Id = thread->Id;
		information->State = thread->State;
		information->ExecutionClass = thread->ExecutionClass;
		information->FaultStatus = thread->FaultStatus;
#if defined(_DEBUG)
		information->FaultPoint = thread->FaultPoint;
		information->StateBeforeFault = thread->StateBeforeFault;
		information->CurrentThreadMatched = thread->CurrentThreadMatched;
		information->WasInterruptPreempted = thread->WasInterruptPreempted;
#endif
		return ThreadManagerStatus::Success;
#endif
	}

#if defined(_DEBUG)
	ThreadManagerStatus ThreadManager::GetFaultedThreadForTesting(KernelThreadInformation* information)
	{
		if (information == nullptr)
			return ThreadManagerStatus::InvalidParameters;
#if !defined(KERNEL_ARCH_X64) && !defined(KERNEL_ARCH_ARM64)
		return ThreadManagerStatus::UnsupportedArchitecture;
#else
		Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
		if (!lock.Acquired())
			return ThreadManagerStatus::UnsupportedArchitecture;
		if (!IsInitialized)
			return ThreadManagerStatus::NotInitialized;
		for (const KernelThread& thread : Threads)
		{
			if (thread.State == KernelThreadState::Faulted)
			{
				information->Id = thread.Id;
				information->State = thread.State;
				information->FaultStatus = thread.FaultStatus;
				information->FaultPoint = thread.FaultPoint;
				information->StateBeforeFault = thread.StateBeforeFault;
				information->CurrentThreadMatched = thread.CurrentThreadMatched;
				information->WasInterruptPreempted = thread.WasInterruptPreempted;
				return ThreadManagerStatus::Success;
			}
		}
		return ThreadManagerStatus::InvalidThread;
#endif
	}
#endif

	ThreadManagerStatus ThreadManager::Release(KernelThreadId threadId)
	{
		if (threadId == 0)
			return ThreadManagerStatus::InvalidParameters;
#if !defined(KERNEL_ARCH_X64) && !defined(KERNEL_ARCH_ARM64)
		return ThreadManagerStatus::UnsupportedArchitecture;
#else
		const ThreadManagerStatus blockingStatus = GetBlockingStatus();
		if (blockingStatus != ThreadManagerStatus::Success)
			return blockingStatus;
		KernelThread* thread = nullptr;
		VOID_PTR stack = nullptr;
		ProcessId processId = 0;
		{
			Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
			if (!lock.Acquired())
				return ThreadManagerStatus::UnsupportedArchitecture;
			if (!IsInitialized)
				return ThreadManagerStatus::NotInitialized;
			thread = FindThread(threadId);
			if (thread == nullptr)
				return ThreadManagerStatus::InvalidThread;
			BOOLEAN hasJoinWaiters = FALSE;
			for (const KernelThread& candidate : Threads)
			{
				if (candidate.WaitingForId == threadId)
				{
					hasJoinWaiters = TRUE;
					break;
				}
			}
			if (hasJoinWaiters ||
				(thread->State != KernelThreadState::Terminated && thread->State != KernelThreadState::Faulted) ||
				(thread->State == KernelThreadState::Terminated && thread->Stack != nullptr))
				return ThreadManagerStatus::InvalidState;
#if defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
			if (CurrentThread == thread || thread->InterruptPreempted)
				return ThreadManagerStatus::InvalidState;
#endif
			if (thread->WaitingForId != 0)
				thread->WaitingForId = 0;
			thread->WaitingForEvent = nullptr;
			stack = thread->Stack;
			processId = thread->OwningProcessId;
			thread->State = KernelThreadState::Reaping;
		}

		const ThreadManagerStatus stackCleanupStatus = ReleaseThreadStackResources(*thread);
		if (stackCleanupStatus != ThreadManagerStatus::Success)
		{
			Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
			if (!lock.Acquired())
				return ThreadManagerStatus::UnsupportedArchitecture;
			thread->FaultStatus = stackCleanupStatus;
			thread->State = KernelThreadState::Faulted;
			return stackCleanupStatus;
		}
		const ProcessStatus processStatus = processId == 0
			? ProcessStatus::Success : ProcessManager::ReleaseThreadReference(processId);
		Kernel::System::Synchronization::ScopedIrqSpinLock finalizeLock(ThreadLock);
		if (!finalizeLock.Acquired())
			return ThreadManagerStatus::UnsupportedArchitecture;
		if (stack != nullptr)
			thread->Stack = nullptr;
		if (processStatus != ProcessStatus::Success)
		{
			thread->FaultStatus = ThreadManagerStatus::ProcessFailure;
			thread->State = KernelThreadState::Faulted;
			return ThreadManagerStatus::ProcessFailure;
		}
		thread->OwningProcessId = 0;
		ResetThread(*thread);
		return ThreadManagerStatus::Success;
#endif
	}

#if defined(_DEBUG)
	ThreadManagerStatus ThreadManager::FailNextStackAllocationForTesting()
	{
		Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
		if (!lock.Acquired())
			return ThreadManagerStatus::UnsupportedArchitecture;
		if (!IsInitialized)
			return ThreadManagerStatus::NotInitialized;
		if (FailNextStackAllocation)
			return ThreadManagerStatus::InvalidState;
		FailNextStackAllocation = TRUE;
		return ThreadManagerStatus::Success;
	}

	ThreadManagerStatus ThreadManager::FailNextSchedulerStackAllocationForTesting()
	{
		Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
		if (!lock.Acquired())
			return ThreadManagerStatus::UnsupportedArchitecture;
		if (!IsInitialized)
			return ThreadManagerStatus::NotInitialized;
		if (FailNextSchedulerStackAllocation || IsSchedulerRunning)
			return ThreadManagerStatus::InvalidState;
		FailNextSchedulerStackAllocation = TRUE;
		return ThreadManagerStatus::Success;
	}

	ThreadManagerStatus ThreadManager::FailNextContextInitializationForTesting()
	{
		Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
		if (!lock.Acquired())
			return ThreadManagerStatus::UnsupportedArchitecture;
		if (!IsInitialized)
			return ThreadManagerStatus::NotInitialized;
		if (FailNextContextInitialization)
			return ThreadManagerStatus::InvalidState;
		FailNextContextInitialization = TRUE;
		return ThreadManagerStatus::Success;
	}

	ThreadManagerStatus ThreadManager::FailNextWakeDeadlineClockReadForTesting()
	{
		if (FailNextWakeDeadlineClockRead)
			return ThreadManagerStatus::InvalidState;
		FailNextWakeDeadlineClockRead = TRUE;
		return ThreadManagerStatus::Success;
	}

	ThreadManagerStatus ThreadManager::FailNextWakeDeadlineTimerReadForTesting()
	{
		if (FailNextWakeDeadlineTimerRead)
			return ThreadManagerStatus::InvalidState;
		FailNextWakeDeadlineTimerRead = TRUE;
		return ThreadManagerStatus::Success;
	}

	ThreadManagerStatus ThreadManager::FailNextTimedWakeClockReadForTesting()
	{
		CpuInterruptState savedState{};
		if (CpuArchitecture::SaveAndDisableInterrupts(&savedState) != CpuArchitectureStatus::Success)
			return ThreadManagerStatus::UnsupportedArchitecture;
		InterruptStateRestore restore(savedState);
		if (FailNextTimedWakeClockRead)
			return ThreadManagerStatus::InvalidState;
		FailNextTimedWakeClockRead = TRUE;
		return ThreadManagerStatus::Success;
	}

	ThreadManagerStatus ThreadManager::SetTimedWaitContextSwitchHookForTesting(
		KernelThreadEntry callback, VOID_PTR argument)
	{
		if (callback == nullptr)
			return ThreadManagerStatus::InvalidParameters;
		if (TimedWaitContextSwitchHook != nullptr)
			return ThreadManagerStatus::InvalidState;
		TimedWaitContextSwitchHookArgument = argument;
		TimedWaitContextSwitchHook = callback;
		return ThreadManagerStatus::Success;
	}

	ThreadManagerStatus ThreadManager::RunWithSpinLockForTesting(KernelThreadEntry callback, VOID_PTR argument)
	{
		if (callback == nullptr)
			return ThreadManagerStatus::InvalidParameters;
		if (!IsInitialized)
			return ThreadManagerStatus::NotInitialized;

		static Kernel::System::Synchronization::SpinLock diagnosticLock;
		diagnosticLock.Acquire();
		callback(argument);
		diagnosticLock.Release();
		return ThreadManagerStatus::Success;
	}

	BOOLEAN ThreadManager::VerifyPreemptionAccountingForTesting()
	{
		const Preemption::State before = Preemption::GetState();
		if (!before.AccountingValid)
			return FALSE;

		Preemption::Disable();
		Preemption::Disable();
		const Preemption::State nestedDisabled = Preemption::GetState();
		Preemption::Enable();
		const Preemption::State partiallyEnabled = Preemption::GetState();
		Preemption::Enable();
		const Preemption::State fullyEnabled = Preemption::GetState();
		Preemption::EnterInterrupt();
		Preemption::EnterInterrupt();
		const Preemption::State nestedInterrupt = Preemption::GetState();
		Preemption::ExitInterrupt();
		Preemption::ExitInterrupt();
		const Preemption::State interruptsExited = Preemption::GetState();

		return nestedDisabled.AccountingValid && nestedDisabled.DisableDepth == before.DisableDepth + 2 &&
			partiallyEnabled.DisableDepth == before.DisableDepth + 1 &&
			fullyEnabled.DisableDepth == before.DisableDepth &&
			nestedInterrupt.InterruptNesting == before.InterruptNesting + 2 &&
			interruptsExited.InterruptNesting == before.InterruptNesting;
	}

	BOOLEAN ThreadManager::VerifyExecutionContextForTesting()
	{
		using Kernel::System::Architecture::CpuArchitecture;
		using Kernel::System::Architecture::CpuArchitectureStatus;
		using Kernel::System::Interrupts::InterruptDispatcher;
		using Kernel::System::Interrupts::InterruptStatus;
		using Preemption::ExecutionContext;
		using Preemption::ExecutionContextScope;
		constexpr UINTN diagnosticVector = 0xF4;

		const Preemption::State before = Preemption::GetState();
		if (!Preemption::CanBlock(before) || !Preemption::CanAllocate(before) ||
			!Preemption::CanSchedule(before) || before.Context != ExecutionContext::PassiveThread ||
			before.ContextNesting != 0)
			return FALSE;
		Preemption::Disable();
		const Preemption::State preemptionDisabledState = Preemption::GetState();
		const ThreadManagerStatus preemptionDisabledYieldStatus = Yield();
		const BOOLEAN preemptionDisabledScheduleRejected =
			preemptionDisabledState.AccountingValid &&
			preemptionDisabledState.DisableDepth == before.DisableDepth + 1 &&
			!Preemption::CanSchedule(preemptionDisabledState) &&
			preemptionDisabledYieldStatus == ThreadManagerStatus::PreemptionDisabled;
		Preemption::Enable();
		const Preemption::State preemptionRestoredState = Preemption::GetState();
		if (!preemptionDisabledScheduleRejected || !Preemption::CanSchedule(preemptionRestoredState))
			return FALSE;

		PassiveContextDiagnosticProbe passiveProbe{};
		KernelThreadId passiveThreadId = 0;
		const ThreadManagerStatus passiveCreateStatus = CreateKernelThread(
			&ExecutionContextDiagnosticThread, &passiveProbe, &passiveThreadId);
		const ThreadManagerStatus passiveRunStatus = passiveCreateStatus == ThreadManagerStatus::Success
			? Run() : passiveCreateStatus;
		KernelThreadInformation passiveThreadInformation{};
		const ThreadManagerStatus passiveInformationStatus = passiveThreadId != 0
			? GetInformation(passiveThreadId, &passiveThreadInformation) : ThreadManagerStatus::InvalidThread;
		const ThreadManagerStatus passiveReleaseStatus = passiveInformationStatus == ThreadManagerStatus::Success &&
			(passiveThreadInformation.State == KernelThreadState::Terminated ||
				passiveThreadInformation.State == KernelThreadState::Faulted)
			? Release(passiveThreadId) : ThreadManagerStatus::InvalidState;
		const BOOLEAN passiveWorkerPassed = passiveCreateStatus == ThreadManagerStatus::Success &&
			passiveRunStatus == ThreadManagerStatus::Success &&
			passiveInformationStatus == ThreadManagerStatus::Success &&
			passiveThreadInformation.State == KernelThreadState::Terminated &&
			passiveReleaseStatus == ThreadManagerStatus::Success && passiveProbe.CanBlock &&
			passiveProbe.CanAllocate && passiveProbe.CanSchedule;
		if (!passiveWorkerPassed)
			return FALSE;

		ExecutionContextDiagnosticProbe probe{};
		const InterruptStatus registrationStatus = InterruptDispatcher::RegisterHandler(
			diagnosticVector, &ExecutionContextDiagnosticInterruptHandler, &probe);
		if (registrationStatus != InterruptStatus::Success)
			return FALSE;

		CpuInterruptState originalInterruptState{};
		const BOOLEAN interruptsSaved = CpuArchitecture::SaveAndDisableInterrupts(&originalInterruptState) ==
			CpuArchitectureStatus::Success;
		BOOLEAN nestedContextsPassed = FALSE;
		BOOLEAN interruptsRestored = FALSE;
		if (interruptsSaved)
		{
			{
				ExecutionContextScope syscallScope(ExecutionContext::Syscall,
					originalInterruptState.Value);
				const Preemption::State syscallState = Preemption::GetState();
				const InterruptStatus syscallDispatchStatus = InterruptDispatcher::Dispatch(
					diagnosticVector, nullptr);
				BOOLEAN syscallPassed = syscallScope.Active() && syscallState.Context == ExecutionContext::Syscall &&
					syscallState.ContextNesting == 1 &&
					syscallState.OriginalInterruptState == originalInterruptState.Value &&
					!Preemption::CanBlock(syscallState) && Preemption::CanAllocate(syscallState) &&
					!Preemption::CanSchedule(syscallState) &&
					syscallDispatchStatus == InterruptStatus::InvalidExecutionContext;
				{
					ExecutionContextScope interruptScope(ExecutionContext::MaskableInterrupt, 0x123456789ABCDEF0ULL);
					const Preemption::State interruptState = Preemption::GetState();
					const InterruptStatus nestedDispatchStatus = InterruptDispatcher::Dispatch(
						diagnosticVector, nullptr);
					const ThreadManagerStatus blockStatus = BlockCurrent();
					const InterruptStatus unregisterStatus = InterruptDispatcher::UnregisterHandler(diagnosticVector);
					const InterruptStatus registerStatus = InterruptDispatcher::RegisterHandler(
						diagnosticVector + 2, &ExecutionContextDiagnosticInterruptHandler, &probe);
					syscallPassed = syscallPassed && interruptScope.Active() &&
						interruptState.Context == ExecutionContext::MaskableInterrupt &&
						interruptState.ContextNesting == 2 &&
						interruptState.OriginalInterruptState == 0x123456789ABCDEF0ULL &&
						!Preemption::CanBlock(interruptState) && !Preemption::CanAllocate(interruptState) &&
						!Preemption::CanSchedule(interruptState) &&
						nestedDispatchStatus == InterruptStatus::Success &&
						blockStatus == ThreadManagerStatus::InvalidExecutionContext &&
						unregisterStatus == InterruptStatus::InvalidExecutionContext &&
						registerStatus == InterruptStatus::InvalidExecutionContext;
				}
				const Preemption::State restoredSyscallState = Preemption::GetState();
				syscallPassed = syscallPassed && restoredSyscallState.Context == ExecutionContext::Syscall &&
					restoredSyscallState.ContextNesting == 1 &&
					restoredSyscallState.OriginalInterruptState == originalInterruptState.Value;
				{
					ExecutionContextScope faultScope(ExecutionContext::SynchronousFault,
						originalInterruptState.Value);
					const Preemption::State faultState = Preemption::GetState();
					const InterruptStatus faultDispatchStatus = InterruptDispatcher::Dispatch(
						diagnosticVector, nullptr);
					syscallPassed = syscallPassed && faultScope.Active() &&
						faultState.Context == ExecutionContext::SynchronousFault &&
						!Preemption::CanBlock(faultState) && !Preemption::CanAllocate(faultState) &&
						!Preemption::CanSchedule(faultState) &&
						faultDispatchStatus == InterruptStatus::InvalidExecutionContext;
				}
				{
					ExecutionContextScope emergencyScope(ExecutionContext::Emergency,
						originalInterruptState.Value);
					const Preemption::State emergencyState = Preemption::GetState();
					const InterruptStatus emergencyDispatchStatus = InterruptDispatcher::Dispatch(
						diagnosticVector, nullptr);
					syscallPassed = syscallPassed && emergencyScope.Active() &&
						emergencyState.Context == ExecutionContext::Emergency &&
						!Preemption::CanBlock(emergencyState) && !Preemption::CanAllocate(emergencyState) &&
						!Preemption::CanSchedule(emergencyState) &&
						emergencyDispatchStatus == InterruptStatus::InvalidExecutionContext;
				}
				nestedContextsPassed = syscallPassed;
			}
			interruptsRestored = CpuArchitecture::RestoreInterrupts(originalInterruptState) ==
				CpuArchitectureStatus::Success;
		}

		const InterruptStatus dispatchStatus = interruptsSaved &&
			InterruptDispatcher::Dispatch(diagnosticVector, nullptr) == InterruptStatus::Success
			? InterruptStatus::Success : InterruptStatus::NoHandler;
		const InterruptStatus manualUnexpectedRegistrationRemoval =
			InterruptDispatcher::UnregisterHandler(diagnosticVector + 2);
		const InterruptStatus unexpectedRegistrationRemoval = InterruptDispatcher::UnregisterHandler(
			diagnosticVector + 1);
		const InterruptStatus removalStatus = InterruptDispatcher::UnregisterHandler(diagnosticVector);
		const Preemption::State after = Preemption::GetState();
		const BOOLEAN invalidTransitionsRejected = Preemption::Detail::VerifyInvalidTransitionsForTesting();
		return interruptsSaved && interruptsRestored && nestedContextsPassed &&
			dispatchStatus == InterruptStatus::Success &&
			manualUnexpectedRegistrationRemoval == InterruptStatus::HandlerNotRegistered &&
			unexpectedRegistrationRemoval == InterruptStatus::HandlerNotRegistered &&
			removalStatus == InterruptStatus::Success && !probe.CanBlock && !probe.CanAllocate &&
			!probe.CanSchedule && probe.BlockStatus == ThreadManagerStatus::InterruptContext &&
			probe.RegisterStatus == InterruptStatus::InvalidExecutionContext &&
			after.AccountingValid && after.Context == before.Context &&
			after.ContextNesting == before.ContextNesting &&
			after.OriginalInterruptState == before.OriginalInterruptState && invalidTransitionsRejected;
	}
#endif

#if defined(_DEBUG) && (defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64))
	ThreadManagerStatus ThreadManager::GetStackBoundsForTesting(KernelThreadId threadId,
		KernelThreadStackBoundsForTesting* bounds)
	{
		if (threadId == 0 || bounds == nullptr)
			return ThreadManagerStatus::InvalidParameters;
		Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
		if (!lock.Acquired())
			return ThreadManagerStatus::UnsupportedArchitecture;
		if (!IsInitialized)
			return ThreadManagerStatus::NotInitialized;
		KernelThread* thread = FindThread(threadId);
		if (thread == nullptr)
			return ThreadManagerStatus::InvalidThread;
		KernelStack& stack = GetThreadStackOwner(*thread);
		if (!stack.IsAllocated())
			return ThreadManagerStatus::InvalidState;
		bounds->StackLowerGuardAddress = stack.GetLowerGuardAddress();
		bounds->StackUsableBaseAddress = stack.GetUsableBaseAddress();
		bounds->StackTopAddress = stack.GetTopAddress();
		bounds->StackUpperGuardAddress = stack.GetUpperGuardAddress();
		bounds->StackExecutionContextReferences = stack.GetExecutionContextReferenceCount();
		return ThreadManagerStatus::Success;
	}

#if defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
	ThreadManagerStatus ThreadManager::GetSchedulerStackBoundsForTesting(
		KernelSchedulerStackBoundsForTesting* bounds)
	{
		if (bounds == nullptr)
			return ThreadManagerStatus::InvalidParameters;
		Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
		if (!lock.Acquired())
			return ThreadManagerStatus::UnsupportedArchitecture;
		if (!IsInitialized)
			return ThreadManagerStatus::NotInitialized;
		if (LastSchedulerStackBounds.ObservedStackAddress == 0)
			return ThreadManagerStatus::InvalidState;
		*bounds = LastSchedulerStackBounds;
		return ThreadManagerStatus::Success;
	}
#endif
#endif
}
