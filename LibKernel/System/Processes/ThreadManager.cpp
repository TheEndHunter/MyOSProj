#include <System/Processes/ThreadManager.h>
#include <System/Architecture/CpuArchitecture.h>
#include <System/Memory/PageAllocator.h>
#include <System/Memory/VirtualMemoryManager.h>
#include <System/Synchronization/IrqSpinLock.h>
#include <System/Synchronization/Preemption.h>
#include <System/Time/KernelClock.h>
#include <System/Interrupts/InterruptArchitecture.h>
#if defined(KERNEL_ARCH_X64)
#include <System/Interrupts/TrapFrameX64.h>
extern "C" void CDECL ResumeInterruptedContextX64(
	Kernel::System::Interrupts::TrapFrameX64* frame, VOID_PTR extendedState);
#endif

namespace
{
	using Kernel::System::Architecture::CpuArchitecture;
	using Kernel::System::Architecture::CpuArchitectureStatus;
	using Kernel::System::Architecture::CpuInterruptState;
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
#if defined(KERNEL_ARCH_X64)
	constexpr UINTN KernelThreadResumeStackPages = 1;
	constexpr UINTN SchedulerStackPages = 4;
	using Kernel::Memory::KernelStack;
	KernelStack KernelThreadStacks[MaximumKernelThreads];
	KernelStack KernelThreadResumeStacks[MaximumKernelThreads];
	KernelStack SchedulerStack;
#else
	constexpr UINTN KernelThreadAllocationPages = KernelThreadStackPages;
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
#if defined(KERNEL_ARCH_X64)
		VOID_PTR ResumeStack = nullptr;
		Kernel::System::Interrupts::TrapFrameX64* AsyncFrame = nullptr;
		VOID_PTR AsyncExtendedState = nullptr;
		BOOLEAN StackContextRetained = FALSE;
		BOOLEAN ResumeStackContextRetained = FALSE;
#endif
		KernelThreadId Id = 0;
		ProcessId OwningProcessId = 0;
		KernelThreadId JoinerId = 0;
		KernelThreadId WaitingForId = 0;
		KernelEvent* WaitingForEvent = nullptr;
		UINT64 WakeDeadlineTicks = 0;
		ThreadManagerStatus WakeStatus = ThreadManagerStatus::Success;
		BOOLEAN HasWakeDeadline = FALSE;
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
#if defined(KERNEL_ARCH_X64)
	BOOLEAN SchedulerStackEntryActive = FALSE;
	ThreadManagerStatus SchedulerRunResult = ThreadManagerStatus::ContextFailure;
#if defined(_DEBUG)
	Kernel::System::Processes::KernelSchedulerStackBoundsForTesting LastSchedulerStackBounds{};
#endif
#endif
#if defined(_DEBUG)
	BOOLEAN FailNextStackAllocation = FALSE;
	BOOLEAN FailNextContextInitialization = FALSE;
#endif

#if defined(KERNEL_ARCH_X64)
	Kernel::System::Architecture::CpuContextX64 SchedulerContext{};
	Kernel::System::Architecture::CpuContextX64 SchedulerCallerContext{};
	alignas(64) Kernel::System::Architecture::CpuContextX64 AsyncInterruptContext{};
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

#if defined(KERNEL_ARCH_X64)
namespace
{
	void ResumeAsyncThreadEntry(VOID_PTR argument)
	{
		auto* thread = static_cast<KernelThread*>(argument);
		if (thread == nullptr || thread->AsyncFrame == nullptr || thread->AsyncExtendedState == nullptr)
		{
			for (;;)
				CpuArchitecture::Halt();
		}
		Kernel::System::Interrupts::TrapFrameX64* frame = thread->AsyncFrame;
		VOID_PTR extendedState = thread->AsyncExtendedState;
		thread->AsyncFrame = nullptr;
		thread->AsyncExtendedState = nullptr;
		ResumeInterruptedContextX64(frame, extendedState);
		for (;;)
			CpuArchitecture::Halt();
	}

	CpuArchitectureStatus InitializeAsyncResumeContext(KernelThread& thread)
	{
		if (thread.ResumeStack == nullptr || thread.AsyncFrame == nullptr ||
			thread.AsyncExtendedState == nullptr)
			return CpuArchitectureStatus::InvalidParameters;
		return CpuArchitecture::InitializeContext(&thread.Context, thread.ResumeStack, 4096,
			&ResumeAsyncThreadEntry, &thread, &SchedulerContext);
	}

	void GuardedSchedulerEntry(VOID_PTR)
	{
		SchedulerRunResult = Kernel::System::Processes::ThreadManager::Run();
	}
}
#endif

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

#if defined(KERNEL_ARCH_X64)
	KernelStack& GetThreadStackOwner(KernelThread& thread)
	{
		const UINTN threadIndex = static_cast<UINTN>(&thread - Threads);
		return KernelThreadStacks[threadIndex];
	}

	KernelStack& GetThreadResumeStackOwner(KernelThread& thread)
	{
		const UINTN threadIndex = static_cast<UINTN>(&thread - Threads);
		return KernelThreadResumeStacks[threadIndex];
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
		return GetThreadStackOwner(thread).HasResources() || GetThreadResumeStackOwner(thread).HasResources();
	}

	ThreadManagerStatus ReleaseThreadStackResources(KernelThread& thread)
	{
		KernelStack& stack = GetThreadStackOwner(thread);
		KernelStack& resumeStack = GetThreadResumeStackOwner(thread);
		if (!ThreadHasStackResources(thread) && !thread.StackContextRetained &&
			!thread.ResumeStackContextRetained)
		{
			thread.Stack = nullptr;
			thread.ResumeStack = nullptr;
			return ThreadManagerStatus::Success;
		}
		if (thread.StackContextRetained)
		{
			const auto status = stack.ReleaseExecutionContextReference();
			if (status != Kernel::Memory::KernelStackStatus::Success)
				return TranslateKernelStackStatus(status);
			thread.StackContextRetained = FALSE;
		}
		if (thread.ResumeStackContextRetained)
		{
			const auto status = resumeStack.ReleaseExecutionContextReference();
			if (status != Kernel::Memory::KernelStackStatus::Success)
				return TranslateKernelStackStatus(status);
			thread.ResumeStackContextRetained = FALSE;
		}

		const auto resumeStatus = resumeStack.Release();
		if (resumeStatus != Kernel::Memory::KernelStackStatus::Success)
			return TranslateKernelStackStatus(resumeStatus);
		thread.ResumeStack = nullptr;
		const auto stackStatus = stack.Release();
		if (stackStatus != Kernel::Memory::KernelStackStatus::Success)
			return TranslateKernelStackStatus(stackStatus);
		thread.Stack = nullptr;
		return ThreadManagerStatus::Success;
	}

	ThreadManagerStatus AllocateThreadStackResources(KernelThread& thread)
	{
		KernelStack& stack = GetThreadStackOwner(thread);
		KernelStack& resumeStack = GetThreadResumeStackOwner(thread);
		auto status = stack.Allocate(KernelThreadStackPages * Kernel::Memory::VirtualMemoryPageSize, 16);
		if (status != Kernel::Memory::KernelStackStatus::Success)
		{
			const ThreadManagerStatus allocationStatus = TranslateKernelStackStatus(status);
			const ThreadManagerStatus releaseStatus = ReleaseThreadStackResources(thread);
			return releaseStatus == ThreadManagerStatus::Success ? allocationStatus : releaseStatus;
		}
		thread.Stack = reinterpret_cast<VOID_PTR>(static_cast<UINTN>(stack.GetUsableBaseAddress()));

		status = resumeStack.Allocate(KernelThreadResumeStackPages * Kernel::Memory::VirtualMemoryPageSize, 16);
		if (status != Kernel::Memory::KernelStackStatus::Success)
		{
			const ThreadManagerStatus allocationStatus = TranslateKernelStackStatus(status);
			const ThreadManagerStatus releaseStatus = ReleaseThreadStackResources(thread);
			return releaseStatus == ThreadManagerStatus::Success ? allocationStatus : releaseStatus;
		}
		thread.ResumeStack = reinterpret_cast<VOID_PTR>(static_cast<UINTN>(resumeStack.GetUsableBaseAddress()));

		status = stack.RetainForExecutionContext();
		if (status != Kernel::Memory::KernelStackStatus::Success)
		{
			const ThreadManagerStatus releaseStatus = ReleaseThreadStackResources(thread);
			return releaseStatus == ThreadManagerStatus::Success
				? TranslateKernelStackStatus(status) : releaseStatus;
		}
		thread.StackContextRetained = TRUE;
		status = resumeStack.RetainForExecutionContext();
		if (status != Kernel::Memory::KernelStackStatus::Success)
		{
			const ThreadManagerStatus releaseStatus = ReleaseThreadStackResources(thread);
			return releaseStatus == ThreadManagerStatus::Success
				? TranslateKernelStackStatus(status) : releaseStatus;
		}
		thread.ResumeStackContextRetained = TRUE;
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
		if (Kernel::System::Time::KernelClock::ReadMonotonicClock(&reading) !=
			Kernel::System::Time::MonotonicClockStatus::Success || reading.FrequencyHz == 0)
			return ThreadManagerStatus::ClockUnavailable;
		UINT64 timerTicks = 0;
		if (Kernel::System::Interrupts::InterruptArchitecture::ReadLocalTimerTicks(&timerTicks) !=
			Kernel::System::Interrupts::InterruptArchitectureStatus::Success)
			return ThreadManagerStatus::TimerUnavailable;

		constexpr UINT64 maximum = ~static_cast<UINT64>(0);
		const UINT64 wholeSeconds = durationMilliseconds / 1000;
		const UINT64 remainingMilliseconds = durationMilliseconds % 1000;
		if (wholeSeconds != 0 && reading.FrequencyHz > maximum / wholeSeconds)
			return ThreadManagerStatus::InvalidParameters;
		UINT64 durationTicks = wholeSeconds * reading.FrequencyHz;
		if (remainingMilliseconds != 0)
		{
			if (reading.FrequencyHz > maximum / remainingMilliseconds)
				return ThreadManagerStatus::InvalidParameters;
			const UINT64 fractionalProduct = remainingMilliseconds * reading.FrequencyHz;
			const UINT64 fractionalTicks = fractionalProduct / 1000 +
				(fractionalProduct % 1000 != 0 ? 1 : 0);
			if (durationTicks > maximum - fractionalTicks)
				return ThreadManagerStatus::InvalidParameters;
			durationTicks += fractionalTicks;
		}
		if (durationTicks == 0)
			durationTicks = 1;
		if (reading.Ticks > maximum - durationTicks)
			return ThreadManagerStatus::InvalidParameters;
		*deadlineTicks = reading.Ticks + durationTicks;
		return ThreadManagerStatus::Success;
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

		ThreadManagerStatus stackAllocationStatus = ThreadManagerStatus::Success;
#if defined(KERNEL_ARCH_X64)
		stackAllocationStatus = injectStackAllocationFailure
			? ThreadManagerStatus::OutOfMemory : AllocateThreadStackResources(*thread);
#else
		thread->Stack = injectStackAllocationFailure
			? nullptr : PageAllocator::AllocatePagesZeroed(KernelThreadAllocationPages);
		if (thread->Stack == nullptr)
		{
			const Kernel::Memory::Status allocatorStatus = PageAllocator::GetLastStatus();
			stackAllocationStatus = allocatorStatus == Kernel::Memory::Status::NotInitialized
				? ThreadManagerStatus::NotInitialized : ThreadManagerStatus::OutOfMemory;
			if (injectStackAllocationFailure)
				stackAllocationStatus = ThreadManagerStatus::OutOfMemory;
		}
#endif
		if (stackAllocationStatus != ThreadManagerStatus::Success)
		{
#if defined(KERNEL_ARCH_X64)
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
#endif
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
#if defined(KERNEL_ARCH_X64)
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
#else
			if (PageAllocator::FreePages(thread->Stack, KernelThreadAllocationPages) != Kernel::Memory::Status::Success)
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
#endif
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
	#if defined(KERNEL_ARCH_X64)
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
				if (!lock.Acquired())
					return ThreadManagerStatus::UnsupportedArchitecture;
				IsSchedulerRunning = FALSE;
				return ThreadManagerStatus::KernelAddressSpaceFailure;
			}

			const auto stackStatus = SchedulerStack.Allocate(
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

			SchedulerCallerContext = {};
#if defined(_DEBUG)
			LastSchedulerStackBounds.StackLowerGuardAddress = SchedulerStack.GetLowerGuardAddress();
			LastSchedulerStackBounds.StackUsableBaseAddress = SchedulerStack.GetUsableBaseAddress();
			LastSchedulerStackBounds.StackTopAddress = SchedulerStack.GetTopAddress();
			LastSchedulerStackBounds.StackUpperGuardAddress = SchedulerStack.GetUpperGuardAddress();
			LastSchedulerStackBounds.ObservedStackAddress = 0;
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
	#else
		const ThreadManagerStatus schedulingStatus = GetSchedulingStatus();
		if (schedulingStatus != ThreadManagerStatus::Success)
			return schedulingStatus;
		CpuInterruptState callerInterruptState{};
		if (CpuArchitecture::SaveAndDisableInterrupts(&callerInterruptState) != CpuArchitectureStatus::Success)
			return ThreadManagerStatus::UnsupportedArchitecture;
		InterruptStateRestore restoreCallerInterrupts(callerInterruptState);
		if (CpuArchitecture::RestoreInterrupts(callerInterruptState) != CpuArchitectureStatus::Success)
			return ThreadManagerStatus::UnsupportedArchitecture;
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
	#endif

#if defined(KERNEL_ARCH_X64)
		SchedulerStackEntryActive = FALSE;
#endif
#if defined(KERNEL_ARCH_X64) && defined(_DEBUG)
		volatile UINT8 schedulerStackMarker = 0;
		LastSchedulerStackBounds.ObservedStackAddress = reinterpret_cast<UINTN>(&schedulerStackMarker);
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

#if defined(KERNEL_ARCH_X64)
			if (nextThread->AsyncFrame != nullptr &&
				InitializeAsyncResumeContext(*nextThread) != CpuArchitectureStatus::Success)
			{
				{
					Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
					if (!lock.Acquired())
					{
						CpuArchitecture::RestoreInterrupts(schedulerInterruptState);
						return ThreadManagerStatus::UnsupportedArchitecture;
					}
					CurrentThread = nullptr;
					nextThread->FaultStatus = ThreadManagerStatus::ContextFailure;
					nextThread->State = KernelThreadState::Faulted;
					WakeJoiner(*nextThread);
					IsSchedulerRunning = FALSE;
				}
				CpuArchitecture::RestoreInterrupts(schedulerInterruptState);
				return ThreadManagerStatus::ContextFailure;
			}
#else
			if (CpuArchitecture::RestoreInterrupts(schedulerInterruptState) !=
				CpuArchitectureStatus::Success)
				return ThreadManagerStatus::UnsupportedArchitecture;
#endif
			Preemption::ClearRescheduleRequest();

			if (ProcessManager::SwitchThreadAddressSpace(nextThread->OwningProcessId) !=
				ProcessStatus::Success)
			{
				const ProcessStatus restoreStatus = ProcessManager::SwitchThreadAddressSpace(0);
				{
					Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
					if (!lock.Acquired())
					{
						CpuArchitecture::RestoreInterrupts(schedulerInterruptState);
						return ThreadManagerStatus::UnsupportedArchitecture;
					}
					CurrentThread = nullptr;
					nextThread->FaultStatus = restoreStatus == ProcessStatus::Success
						? ThreadManagerStatus::AddressSpaceFailure
						: ThreadManagerStatus::KernelAddressSpaceFailure;
					nextThread->State = KernelThreadState::Faulted;
					WakeJoiner(*nextThread);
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
					{
						CpuArchitecture::RestoreInterrupts(schedulerInterruptState);
						return ThreadManagerStatus::UnsupportedArchitecture;
					}
					CurrentThread = nullptr;
					nextThread->FaultStatus = ThreadManagerStatus::KernelAddressSpaceFailure;
					nextThread->State = KernelThreadState::Faulted;
					WakeJoiner(*nextThread);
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
					{
						CpuArchitecture::RestoreInterrupts(schedulerInterruptState);
						return ThreadManagerStatus::UnsupportedArchitecture;
					}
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
			{
				Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
				if (!lock.Acquired())
					return ThreadManagerStatus::UnsupportedArchitecture;
#if defined(KERNEL_ARCH_X64)
				const BOOLEAN asynchronouslyPreempted = CurrentThread == nullptr &&
					nextThread->State == KernelThreadState::Ready && nextThread->AsyncFrame != nullptr;
#else
				const BOOLEAN asynchronouslyPreempted = FALSE;
#endif
				if ((!asynchronouslyPreempted && CurrentThread != nextThread) ||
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
#if defined(KERNEL_ARCH_X64)
					if (nextThread->AsyncFrame != nullptr || nextThread->AsyncExtendedState != nullptr)
					{
						nextThread->FaultStatus = ThreadManagerStatus::ContextFailure;
						nextThread->State = KernelThreadState::Faulted;
						WakeJoiner(*nextThread);
						IsSchedulerRunning = FALSE;
						return ThreadManagerStatus::ContextFailure;
					}
#endif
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
#if defined(KERNEL_ARCH_X64)
				const ThreadManagerStatus freeStatus = ReleaseThreadStackResources(*nextThread);
				if (freeStatus != ThreadManagerStatus::Success)
				{
					Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
					if (!lock.Acquired())
						return ThreadManagerStatus::UnsupportedArchitecture;
					nextThread->FaultStatus = freeStatus;
					nextThread->State = KernelThreadState::Faulted;
					WakeJoiner(*nextThread);
					IsSchedulerRunning = FALSE;
					return freeStatus;
				}
#else
				const Kernel::Memory::Status freeStatus =
					PageAllocator::FreePages(stackToFree, KernelThreadAllocationPages);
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
#endif
				const ProcessStatus processStatus = processReferenceToRelease == 0
					? ProcessStatus::Success
					: ProcessManager::ReleaseThreadReference(processReferenceToRelease);
				Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
				if (!lock.Acquired())
					return ThreadManagerStatus::UnsupportedArchitecture;
				if (processStatus != ProcessStatus::Success)
				{
					nextThread->Stack = nullptr;
#if defined(KERNEL_ARCH_X64)
					nextThread->ResumeStack = nullptr;
#endif
					nextThread->FaultStatus = ThreadManagerStatus::ProcessFailure;
					nextThread->State = KernelThreadState::Faulted;
					WakeJoiner(*nextThread);
					IsSchedulerRunning = FALSE;
					return ThreadManagerStatus::ProcessFailure;
				}
				nextThread->Stack = nullptr;
#if defined(KERNEL_ARCH_X64)
				nextThread->ResumeStack = nullptr;
#endif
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

	ThreadManagerStatus ThreadManager::BlockCurrentUntil(KernelEvent* event,
		UINT64 deadlineTicks, BOOLEAN hasDeadline)
	{
#if !defined(KERNEL_ARCH_X64) && !defined(KERNEL_ARCH_ARM64)
		(void)event;
		(void)deadlineTicks;
		(void)hasDeadline;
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
		if (durationMilliseconds == 0)
		{
			Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
			if (!lock.Acquired())
				return ThreadManagerStatus::UnsupportedArchitecture;
			if (!IsInitialized)
				return ThreadManagerStatus::NotInitialized;
			return event.Signaled ? ThreadManagerStatus::Success : ThreadManagerStatus::TimedOut;
		}
		UINT64 deadlineTicks = 0;
		const ThreadManagerStatus deadlineStatus = ComputeWakeDeadline(durationMilliseconds,
			&deadlineTicks);
		return deadlineStatus == ThreadManagerStatus::Success
			? BlockCurrentUntil(&event, deadlineTicks, TRUE) : deadlineStatus;
	}

	ThreadManagerStatus ThreadManager::SleepForMilliseconds(UINT64 durationMilliseconds)
	{
		if (durationMilliseconds == 0)
			return ThreadManagerStatus::Success;
		UINT64 deadlineTicks = 0;
		const ThreadManagerStatus deadlineStatus = ComputeWakeDeadline(durationMilliseconds,
			&deadlineTicks);
		return deadlineStatus == ThreadManagerStatus::Success
			? BlockCurrentUntil(nullptr, deadlineTicks, TRUE) : deadlineStatus;
	}

	void ThreadManager::NotifyTimerInterrupt()
	{
#if defined(KERNEL_ARCH_X64)
		if (!IsInitialized)
			return;
		UINT64 currentTicks = 0;
		const BOOLEAN clockAvailable =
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

#if defined(KERNEL_ARCH_X64)
	void ThreadManager::ScheduleFromInterrupt(VOID_PTR interruptFrame, VOID_PTR extendedState)
	{
		const Preemption::State preemptionState = Preemption::GetState();
		if (interruptFrame == nullptr || extendedState == nullptr ||
			(reinterpret_cast<UINTN>(extendedState) & 63) != 0 ||
			!preemptionState.AccountingValid || preemptionState.DisableDepth != 0 ||
			preemptionState.InterruptNesting != 0 || !preemptionState.ReschedulePending)
			return;

		auto* frame = static_cast<Kernel::System::Interrupts::TrapFrameX64*>(interruptFrame);
		if (frame->Vector != Kernel::System::Interrupts::LocalTimerInterruptVector ||
			(frame->CodeSegment & 3) != 0)
			return;

		KernelThread* preemptedThread = nullptr;
		{
			Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
			if (!lock.Acquired() || !IsInitialized || !IsSchedulerRunning ||
				CurrentThread == nullptr || CurrentThread->State != KernelThreadState::Running ||
				CurrentThread->Stack == nullptr || CurrentThread->ResumeStack == nullptr ||
				CurrentThread->AsyncFrame != nullptr || CurrentThread->AsyncExtendedState != nullptr)
				return;

			preemptedThread = CurrentThread;
			preemptedThread->AsyncFrame = frame;
			preemptedThread->AsyncExtendedState = extendedState;
			preemptedThread->State = KernelThreadState::Ready;
			CurrentThread = nullptr;
			Preemption::ClearRescheduleRequest();
		}

		const CpuArchitectureStatus switchStatus =
			CpuArchitecture::SwitchContext(&AsyncInterruptContext, &SchedulerContext);
		if (switchStatus == CpuArchitectureStatus::Success)
			return;

		{
			Kernel::System::Synchronization::ScopedIrqSpinLock lock(ThreadLock);
			if (!lock.Acquired())
				return;
			preemptedThread->AsyncFrame = nullptr;
			preemptedThread->AsyncExtendedState = nullptr;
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
#if defined(KERNEL_ARCH_X64)
			if (CurrentThread == thread || thread->AsyncFrame != nullptr || thread->AsyncExtendedState != nullptr)
				return ThreadManagerStatus::InvalidState;
#endif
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

#if defined(KERNEL_ARCH_X64)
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
#else
		if (stack != nullptr)
		{
			const Kernel::Memory::Status freeStatus =
				PageAllocator::FreePages(stack, KernelThreadAllocationPages);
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
#endif
		const ProcessStatus processStatus = processId == 0
			? ProcessStatus::Success : ProcessManager::ReleaseThreadReference(processId);
		Kernel::System::Synchronization::ScopedIrqSpinLock finalizeLock(ThreadLock);
		if (!finalizeLock.Acquired())
			return ThreadManagerStatus::UnsupportedArchitecture;
		if (stack != nullptr)
			thread->Stack = nullptr;
#if defined(KERNEL_ARCH_X64)
		if (stack != nullptr)
			thread->ResumeStack = nullptr;
#endif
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

#if defined(KERNEL_ARCH_X64)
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
		KernelStack& resumeStack = GetThreadResumeStackOwner(*thread);
		if (!stack.IsAllocated() || !resumeStack.IsAllocated())
			return ThreadManagerStatus::InvalidState;
		bounds->StackLowerGuardAddress = stack.GetLowerGuardAddress();
		bounds->StackUsableBaseAddress = stack.GetUsableBaseAddress();
		bounds->StackTopAddress = stack.GetTopAddress();
		bounds->StackUpperGuardAddress = stack.GetUpperGuardAddress();
		bounds->ResumeStackLowerGuardAddress = resumeStack.GetLowerGuardAddress();
		bounds->ResumeStackUsableBaseAddress = resumeStack.GetUsableBaseAddress();
		bounds->ResumeStackTopAddress = resumeStack.GetTopAddress();
		bounds->ResumeStackUpperGuardAddress = resumeStack.GetUpperGuardAddress();
		bounds->StackExecutionContextReferences = stack.GetExecutionContextReferenceCount();
		bounds->ResumeStackExecutionContextReferences = resumeStack.GetExecutionContextReferenceCount();
		return ThreadManagerStatus::Success;
	}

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
