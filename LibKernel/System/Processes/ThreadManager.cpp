#include <System/Processes/ThreadManager.h>
#include <System/Architecture/CpuArchitecture.h>
#include <System/Memory/PageAllocator.h>
#include <System/Synchronization/IrqSpinLock.h>
#include <System/Synchronization/Preemption.h>

namespace
{
	using Kernel::System::Architecture::CpuArchitecture;
	using Kernel::System::Architecture::CpuArchitectureStatus;
	using Kernel::Memory::PageAllocator;
	using Kernel::System::Processes::KernelEvent;
	using Kernel::System::Processes::ProcessId;
	using Kernel::System::Processes::ProcessManager;
	using Kernel::System::Processes::ProcessStatus;
	using Kernel::System::Processes::KernelThreadEntry;
	using Kernel::System::Processes::KernelThreadId;
	using Kernel::System::Processes::KernelThreadState;
	using Kernel::System::Processes::ThreadManagerStatus;
	namespace Preemption = Kernel::System::Synchronization::Preemption;

	constexpr UINTN MaximumKernelThreads = Kernel::System::Processes::ThreadManager::MaximumThreadCount;
	constexpr UINTN KernelThreadStackPages = 4;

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
		KernelThreadId Id = 0;
		ProcessId OwningProcessId = 0;
		KernelThreadId JoinerId = 0;
		KernelThreadId WaitingForId = 0;
		KernelEvent* WaitingForEvent = nullptr;
		KernelThreadState State = KernelThreadState::Unused;
		ThreadManagerStatus FaultStatus = ThreadManagerStatus::ContextFailure;
	};

	KernelThread Threads[MaximumKernelThreads]{};
	Kernel::System::Synchronization::SpinLock ThreadLock;
	KernelThreadId NextThreadId = 1;
	UINTN NextScheduleIndex = 0;
	BOOLEAN IsInitialized = FALSE;
	BOOLEAN IsSchedulerRunning = FALSE;
	KernelThread* CurrentThread = nullptr;
#if defined(_DEBUG)
	BOOLEAN FailNextStackAllocation = FALSE;
	BOOLEAN FailNextContextInitialization = FALSE;
#endif

#if defined(KERNEL_ARCH_X64)
	Kernel::System::Architecture::CpuContextX64 SchedulerContext{};
#elif defined(KERNEL_ARCH_ARM64)
	Kernel::System::Architecture::CpuContextARM64 SchedulerContext{};
#endif

	KernelThread* FindThread(KernelThreadId threadId)
	{
		for (UINTN index = 0; index < MaximumKernelThreads; ++index)
			if (Threads[index].State != KernelThreadState::Unused && Threads[index].Id == threadId)
				return &Threads[index];
		return nullptr;
	}

	void WakeJoiner(KernelThread& target)
	{
		if (target.JoinerId == 0)
			return;
		KernelThread* joiner = FindThread(target.JoinerId);
		if (joiner != nullptr && joiner->State == KernelThreadState::Blocked &&
			joiner->WaitingForId == target.Id)
		{
			joiner->State = KernelThreadState::Ready;
			Kernel::System::Synchronization::Preemption::RequestReschedule();
		}
	}

	ThreadManagerStatus GetSchedulingStatus()
	{
		const auto state = Kernel::System::Synchronization::Preemption::GetState();
		if (!state.AccountingValid)
			return ThreadManagerStatus::InvalidState;
		if (state.InterruptNesting != 0)
			return ThreadManagerStatus::InterruptContext;
		return state.DisableDepth == 0
			? ThreadManagerStatus::Success : ThreadManagerStatus::PreemptionDisabled;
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

	ThreadManagerStatus GetThreadFaultStatus(const KernelThread& thread)
	{
		return thread.FaultStatus;
	}

#if defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
	void KernelThreadEntryTrampoline(VOID_PTR argument);

	CpuArchitectureStatus InitializeThreadContext(KernelThread& thread)
	{
		constexpr UINTN stackSize = KernelThreadStackPages * 4096;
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

		thread->Stack = injectStackAllocationFailure
			? nullptr : PageAllocator::AllocatePagesZeroed(KernelThreadStackPages);
		if (thread->Stack == nullptr)
		{
			const Kernel::Memory::Status allocatorStatus = PageAllocator::GetLastStatus();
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
			return injectStackAllocationFailure
				? ThreadManagerStatus::OutOfMemory
				: allocatorStatus == Kernel::Memory::Status::NotInitialized
				? ThreadManagerStatus::NotInitialized : ThreadManagerStatus::OutOfMemory;
		}

		const CpuArchitectureStatus contextStatus = injectContextInitializationFailure
			? CpuArchitectureStatus::InvalidParameters : InitializeThreadContext(*thread);
		if (contextStatus != CpuArchitectureStatus::Success)
		{
			if (PageAllocator::FreePages(thread->Stack, KernelThreadStackPages) != Kernel::Memory::Status::Success)
			{
				Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
				if (lock.Acquired())
				{
					thread->FaultStatus = ThreadManagerStatus::AllocatorFailure;
					thread->State = KernelThreadState::Faulted;
				}
				*threadId = thread->Id;
				return ThreadManagerStatus::AllocatorFailure;
			}
			thread->Stack = nullptr;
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

	ThreadManagerStatus ThreadManager::Run()
	{
#if !defined(KERNEL_ARCH_X64) && !defined(KERNEL_ARCH_ARM64)
		return ThreadManagerStatus::UnsupportedArchitecture;
#else
		const ThreadManagerStatus schedulingStatus = GetSchedulingStatus();
		if (schedulingStatus != ThreadManagerStatus::Success)
			return schedulingStatus;
		{
			Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
			if (!lock.Acquired())
				return ThreadManagerStatus::UnsupportedArchitecture;
			if (!IsInitialized)
				return ThreadManagerStatus::NotInitialized;
			if (IsSchedulerRunning || CurrentThread != nullptr)
				return ThreadManagerStatus::InvalidState;
			IsSchedulerRunning = TRUE;
		}
		if (ProcessManager::SwitchThreadAddressSpace(0) != ProcessStatus::Success)
		{
			Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
			if (lock.Acquired())
				IsSchedulerRunning = FALSE;
			return ThreadManagerStatus::KernelAddressSpaceFailure;
		}
		SchedulerContext = {};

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
				const CpuArchitectureStatus waitStatus = CpuArchitecture::EnableInterruptsAndWait();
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

			if (CpuArchitecture::RestoreInterrupts(schedulerInterruptState) !=
				CpuArchitectureStatus::Success)
				return ThreadManagerStatus::UnsupportedArchitecture;
			Preemption::ClearRescheduleRequest();

			if (ProcessManager::SwitchThreadAddressSpace(nextThread->OwningProcessId) !=
				ProcessStatus::Success)
			{
				const ProcessStatus restoreStatus = ProcessManager::SwitchThreadAddressSpace(0);
				Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
				if (!lock.Acquired())
					return ThreadManagerStatus::UnsupportedArchitecture;
				CurrentThread = nullptr;
				nextThread->FaultStatus = restoreStatus == ProcessStatus::Success
					? ThreadManagerStatus::AddressSpaceFailure
					: ThreadManagerStatus::KernelAddressSpaceFailure;
				nextThread->State = KernelThreadState::Faulted;
				WakeJoiner(*nextThread);
				IsSchedulerRunning = FALSE;
				return restoreStatus == ProcessStatus::Success
					? ThreadManagerStatus::AddressSpaceFailure
					: ThreadManagerStatus::KernelAddressSpaceFailure;
			}

			const CpuArchitectureStatus contextStatus =
				CpuArchitecture::SwitchContext(&SchedulerContext, &nextThread->Context);
			const ProcessStatus kernelAddressSpaceStatus = ProcessManager::SwitchThreadAddressSpace(0);
			if (kernelAddressSpaceStatus != ProcessStatus::Success)
			{
				Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
				if (!lock.Acquired())
					return ThreadManagerStatus::UnsupportedArchitecture;
				CurrentThread = nullptr;
				nextThread->FaultStatus = ThreadManagerStatus::KernelAddressSpaceFailure;
				nextThread->State = KernelThreadState::Faulted;
				WakeJoiner(*nextThread);
				IsSchedulerRunning = FALSE;
				return ThreadManagerStatus::KernelAddressSpaceFailure;
			}
			if (contextStatus != CpuArchitectureStatus::Success)
			{
				Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
				if (!lock.Acquired())
					return ThreadManagerStatus::UnsupportedArchitecture;
				if (CurrentThread == nextThread)
					CurrentThread = nullptr;
				if (nextThread->State == KernelThreadState::Running)
					nextThread->State = KernelThreadState::Ready;
				IsSchedulerRunning = FALSE;
				return ThreadManagerStatus::ContextFailure;
			}

			VOID_PTR stackToFree = nullptr;
			ProcessId processReferenceToRelease = 0;
			{
				Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
				if (!lock.Acquired())
					return ThreadManagerStatus::UnsupportedArchitecture;
				if (CurrentThread != nextThread ||
					(nextThread->State != KernelThreadState::Ready &&
						nextThread->State != KernelThreadState::Blocked &&
						nextThread->State != KernelThreadState::ExitRequested))
				{
					CurrentThread = nullptr;
					nextThread->FaultStatus = ThreadManagerStatus::ContextFailure;
					nextThread->State = KernelThreadState::Faulted;
					WakeJoiner(*nextThread);
					IsSchedulerRunning = FALSE;
					return ThreadManagerStatus::ContextFailure;
				}
				CurrentThread = nullptr;
				if (nextThread->State == KernelThreadState::ExitRequested)
				{
					if (nextThread->WaitingForId != 0)
					{
						KernelThread* target = FindThread(nextThread->WaitingForId);
						if (target != nullptr && target->JoinerId == nextThread->Id)
							target->JoinerId = 0;
						nextThread->WaitingForId = 0;
					}
					stackToFree = nextThread->Stack;
					processReferenceToRelease = nextThread->OwningProcessId;
					if (stackToFree == nullptr)
					{
						nextThread->FaultStatus = ThreadManagerStatus::ContextFailure;
						nextThread->State = KernelThreadState::Faulted;
						WakeJoiner(*nextThread);
						IsSchedulerRunning = FALSE;
						return ThreadManagerStatus::ContextFailure;
					}
					nextThread->State = KernelThreadState::Reaping;
				}
			}

			if (stackToFree != nullptr)
			{
				const Kernel::Memory::Status freeStatus =
					PageAllocator::FreePages(stackToFree, KernelThreadStackPages);
				if (freeStatus != Kernel::Memory::Status::Success)
				{
					Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
					if (!lock.Acquired())
						return ThreadManagerStatus::UnsupportedArchitecture;
					nextThread->FaultStatus = ThreadManagerStatus::AllocatorFailure;
					nextThread->State = KernelThreadState::Faulted;
					WakeJoiner(*nextThread);
					IsSchedulerRunning = FALSE;
					return ThreadManagerStatus::AllocatorFailure;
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
					WakeJoiner(*nextThread);
					IsSchedulerRunning = FALSE;
					return ThreadManagerStatus::ProcessFailure;
				}
				nextThread->Stack = nullptr;
				nextThread->OwningProcessId = 0;
				nextThread->State = KernelThreadState::Terminated;
				WakeJoiner(*nextThread);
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
		const ThreadManagerStatus schedulingStatus = GetSchedulingStatus();
		if (schedulingStatus != ThreadManagerStatus::Success)
			return schedulingStatus;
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
		const ThreadManagerStatus schedulingStatus = GetSchedulingStatus();
		if (schedulingStatus != ThreadManagerStatus::Success)
			return schedulingStatus;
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
		const ThreadManagerStatus schedulingStatus = GetSchedulingStatus();
		if (schedulingStatus != ThreadManagerStatus::Success)
			return schedulingStatus;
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
			if (targetThread->JoinerId != 0)
				return ThreadManagerStatus::InvalidState;
			if (targetThread->State == KernelThreadState::Terminated)
				return ThreadManagerStatus::Success;
			if (targetThread->State == KernelThreadState::Faulted)
				return GetThreadFaultStatus(*targetThread);
			if (!IsSchedulerRunning || CurrentThread == nullptr ||
				CurrentThread->State != KernelThreadState::Running ||
				CurrentThread->WaitingForId != 0 || CurrentThread->WaitingForEvent != nullptr ||
				targetThread->JoinerId != 0)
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
			targetThread->JoinerId = joiningThread->Id;
			joiningThread->WaitingForId = targetThread->Id;
			joiningThread->State = KernelThreadState::Blocked;
		}

		const CpuArchitectureStatus contextStatus =
			CpuArchitecture::SwitchContext(&joiningThread->Context, &SchedulerContext);
		if (contextStatus != CpuArchitectureStatus::Success)
		{
			Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
			if (!lock.Acquired())
				return ThreadManagerStatus::UnsupportedArchitecture;
			if (targetThread->JoinerId == joiningThread->Id)
				targetThread->JoinerId = 0;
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
		if (targetThread->JoinerId != joiningThread->Id || joiningThread->WaitingForId != threadId)
			return ThreadManagerStatus::InvalidState;
		targetThread->JoinerId = 0;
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
		return ThreadManagerStatus::Success;
#endif
	}

	ThreadManagerStatus ThreadManager::Release(KernelThreadId threadId)
	{
		if (threadId == 0)
			return ThreadManagerStatus::InvalidParameters;
#if !defined(KERNEL_ARCH_X64) && !defined(KERNEL_ARCH_ARM64)
		return ThreadManagerStatus::UnsupportedArchitecture;
#else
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
			if (thread->JoinerId != 0 ||
				(thread->State != KernelThreadState::Terminated && thread->State != KernelThreadState::Faulted) ||
				(thread->State == KernelThreadState::Terminated && thread->Stack != nullptr))
				return ThreadManagerStatus::InvalidState;
			if (thread->WaitingForId != 0)
			{
				KernelThread* target = FindThread(thread->WaitingForId);
				if (target != nullptr && target->JoinerId == thread->Id)
					target->JoinerId = 0;
				thread->WaitingForId = 0;
			}
			thread->WaitingForEvent = nullptr;
			stack = thread->Stack;
			processId = thread->OwningProcessId;
			thread->State = KernelThreadState::Reaping;
		}

		if (stack != nullptr)
		{
			const Kernel::Memory::Status freeStatus =
				PageAllocator::FreePages(stack, KernelThreadStackPages);
			if (freeStatus != Kernel::Memory::Status::Success)
			{
				Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
				if (!lock.Acquired())
					return ThreadManagerStatus::UnsupportedArchitecture;
				thread->FaultStatus = ThreadManagerStatus::AllocatorFailure;
				thread->State = KernelThreadState::Faulted;
				return ThreadManagerStatus::AllocatorFailure;
			}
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
#endif
}
