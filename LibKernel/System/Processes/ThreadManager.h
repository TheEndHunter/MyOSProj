#pragma once

#include <System/Processes/ProcessManager.h>
#include <TypeDefs.h>

namespace Kernel::System::Processes
{
	using KernelThreadId = UINT64;
	using KernelThreadEntry = void (*)(VOID_PTR argument);

	enum class KernelThreadState : UINT8
	{
		Unused,
		Creating,
		Ready,
		Running,
		Blocked,
		ExitRequested,
		Reaping,
		Terminated,
		Faulted
	};

	enum class ThreadManagerStatus : UINT8
	{
		Success,
		AlreadyInitialized,
		NotInitialized,
		UnsupportedArchitecture,
		InvalidParameters,
		InvalidThread,
		InvalidProcess,
		InvalidState,
		CapacityExceeded,
		OutOfMemory,
		ContextFailure,
		AllocatorFailure,
		ProcessFailure,
		AddressSpaceFailure,
		KernelAddressSpaceFailure,
		NoRunnableThreads,
		Deadlock,
		PreemptionDisabled,
		InterruptContext,
		ClockUnavailable,
		TimerUnavailable,
		TimedOut,
		InvalidExecutionContext
	};

	struct KernelThreadInformation
	{
		KernelThreadId Id = 0;
		KernelThreadState State = KernelThreadState::Unused;
		ThreadManagerStatus FaultStatus = ThreadManagerStatus::Success;
#if defined(_DEBUG)
		enum class FaultPointForTesting : UINT8
		{
			None,
			InvalidReturnedState,
			PreemptedThreadExit
		};
		FaultPointForTesting FaultPoint = FaultPointForTesting::None;
		KernelThreadState StateBeforeFault = KernelThreadState::Unused;
		BOOLEAN CurrentThreadMatched = FALSE;
		BOOLEAN WasInterruptPreempted = FALSE;
#endif
	};

#if defined(_DEBUG)
	struct KernelThreadStackBoundsForTesting
	{
		UINT64 StackLowerGuardAddress = 0;
		UINT64 StackUsableBaseAddress = 0;
		UINT64 StackTopAddress = 0;
		UINT64 StackUpperGuardAddress = 0;
		UINTN StackExecutionContextReferences = 0;
	};

#if defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
	struct KernelSchedulerStackBoundsForTesting
	{
		UINT64 StackLowerGuardAddress = 0;
		UINT64 StackUsableBaseAddress = 0;
		UINT64 StackTopAddress = 0;
		UINT64 StackUpperGuardAddress = 0;
		UINT64 ObservedStackAddress = 0;
		UINTN StackExecutionContextReferences = 0;
		BOOLEAN LowerGuardUnmapped = FALSE;
		BOOLEAN UpperGuardUnmapped = FALSE;
		BOOLEAN SupervisorWritableNx = FALSE;
		BOOLEAN ReleasedAfterReturn = FALSE;
	};
#endif
#endif

	class KernelEvent
	{
		friend class ThreadManager;

	public:
		KernelEvent() = default;
		KernelEvent(const KernelEvent&) = delete;
		KernelEvent& operator=(const KernelEvent&) = delete;

	private:
		BOOLEAN Signaled = FALSE;
	};

	class ThreadManager
	{
	public:
		static constexpr UINTN MaximumThreadCount = 64;

		// Scheduler APIs are kernel-context operations; only SignalEvent is safe from a maskable IRQ handler.
		static ThreadManagerStatus Initialize();
		static ThreadManagerStatus CreateKernelThread(KernelThreadEntry entry, VOID_PTR argument,
			KernelThreadId* threadId);
		// Carries process identity to a privileged kernel callback; this neither creates user entry nor grants capabilities.
		static ThreadManagerStatus CreateKernelThreadForProcess(ProcessId processId,
			KernelThreadEntry entry, VOID_PTR argument, KernelThreadId* threadId);
		// Dispatches ready threads and idles while threads are blocked on x64 and ARM64.
		static ThreadManagerStatus Run();
		static ThreadManagerStatus Yield();
		static ThreadManagerStatus BlockCurrent();
		static ThreadManagerStatus Wake(KernelThreadId threadId);
		// Manual-reset event operations; keep events alive until all blocked waiters resume.
		static ThreadManagerStatus WaitForEvent(KernelEvent& event);
		static ThreadManagerStatus WaitForEventFor(KernelEvent& event, UINT64 durationMilliseconds);
		// deadlineTicks is an absolute KernelClock monotonic deadline.
		static ThreadManagerStatus WaitForEventUntil(KernelEvent& event, UINT64 deadlineTicks);
		static ThreadManagerStatus SleepForMilliseconds(UINT64 durationMilliseconds);
		// Allocation-free and safe from maskable IRQ handlers; not NMI/FIQ-safe.
		static ThreadManagerStatus SignalEvent(KernelEvent& event);
		// Called from the local timer interrupt; only timed waits are examined.
		static void NotifyTimerInterrupt();
#if defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
		// Invoked after local-timer EOI; may switch only from a safe, top-level interrupt boundary.
		static void ScheduleFromInterrupt(VOID_PTR interruptFrame);
#endif
		static ThreadManagerStatus ResetEvent(KernelEvent& event);
		// Blocks the current thread until its target completes; only one joiner is allowed.
		static ThreadManagerStatus Join(KernelThreadId threadId);
		// Returns zero for kernel worker threads with no process association.
		static ThreadManagerStatus GetCurrentProcessId(ProcessId* processId);
		static ThreadManagerStatus GetInformation(KernelThreadId threadId,
			KernelThreadInformation* information);
#if defined(_DEBUG)
		static ThreadManagerStatus GetFaultedThreadForTesting(KernelThreadInformation* information);
#endif
		static ThreadManagerStatus Release(KernelThreadId threadId);
#if defined(_DEBUG)
		static ThreadManagerStatus FailNextStackAllocationForTesting();
		static ThreadManagerStatus FailNextSchedulerStackAllocationForTesting();
		static ThreadManagerStatus FailNextContextInitializationForTesting();
		static ThreadManagerStatus FailNextWakeDeadlineClockReadForTesting();
		static ThreadManagerStatus FailNextWakeDeadlineTimerReadForTesting();
		static ThreadManagerStatus FailNextTimedWakeClockReadForTesting();
		static ThreadManagerStatus SetTimedWaitContextSwitchHookForTesting(
			KernelThreadEntry callback, VOID_PTR argument);
		static ThreadManagerStatus RunWithSpinLockForTesting(KernelThreadEntry callback, VOID_PTR argument);
		static BOOLEAN VerifyPreemptionAccountingForTesting();
		static BOOLEAN VerifyExecutionContextForTesting();
#if defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
		static ThreadManagerStatus GetStackBoundsForTesting(KernelThreadId threadId,
			KernelThreadStackBoundsForTesting* bounds);
#endif
#if defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
		static ThreadManagerStatus GetSchedulerStackBoundsForTesting(
			KernelSchedulerStackBoundsForTesting* bounds);
#endif
#endif

	private:
		static ThreadManagerStatus CreateKernelThreadInternal(ProcessId processId,
			KernelThreadEntry entry, VOID_PTR argument, KernelThreadId* threadId);
		static ThreadManagerStatus BlockCurrentUntil(KernelEvent* event, UINT64 deadlineTicks,
			BOOLEAN hasDeadline);
	};
}
