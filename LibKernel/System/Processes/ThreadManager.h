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
		InterruptContext
	};

	struct KernelThreadInformation
	{
		KernelThreadId Id = 0;
		KernelThreadState State = KernelThreadState::Unused;
	};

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
		// Cooperatively dispatches ready threads and idles while threads are blocked on x64.
		static ThreadManagerStatus Run();
		static ThreadManagerStatus Yield();
		static ThreadManagerStatus BlockCurrent();
		static ThreadManagerStatus Wake(KernelThreadId threadId);
		// Manual-reset event operations; keep events alive until all blocked waiters resume.
		static ThreadManagerStatus WaitForEvent(KernelEvent& event);
		// Allocation-free and safe from maskable IRQ handlers; not NMI/FIQ-safe.
		static ThreadManagerStatus SignalEvent(KernelEvent& event);
		static ThreadManagerStatus ResetEvent(KernelEvent& event);
		// Blocks the current thread until its target completes; only one joiner is allowed.
		static ThreadManagerStatus Join(KernelThreadId threadId);
		// Returns zero for kernel worker threads with no process association.
		static ThreadManagerStatus GetCurrentProcessId(ProcessId* processId);
		static ThreadManagerStatus GetInformation(KernelThreadId threadId,
			KernelThreadInformation* information);
		static ThreadManagerStatus Release(KernelThreadId threadId);
#if defined(_DEBUG)
		static ThreadManagerStatus FailNextStackAllocationForTesting();
		static ThreadManagerStatus FailNextContextInitializationForTesting();
#endif

	private:
		static ThreadManagerStatus CreateKernelThreadInternal(ProcessId processId,
			KernelThreadEntry entry, VOID_PTR argument, KernelThreadId* threadId);
	};
}
