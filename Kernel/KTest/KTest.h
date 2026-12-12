#pragma once

#include "../TypeDefs.h"
#include <System/IO/KernelSerial.h>
#include <System/KernelConsole.h>

namespace Kernel
{
	namespace Memory
	{
		class KernelStack;
	}
}

#if defined(KERNEL_ARCH_X64) && (defined(MYOS_TEST_KERNEL_BREAKPOINT) || defined(_DEBUG))
extern "C" void CDECL TriggerKernelBreakpoint();
#endif
#if defined(KERNEL_ARCH_X64) && defined(MYOS_TEST_KERNEL_PAGE_FAULT)
extern "C" void CDECL TriggerKernelPageFault();
#endif
#if defined(KERNEL_ARCH_X64) && defined(MYOS_TEST_KERNEL_NMI_VECTOR)
extern "C" void CDECL TriggerKernelNmiVector();
#endif
#if defined(KERNEL_ARCH_X64) && defined(_DEBUG)
extern "C" UINT32 CDECL RunAsyncExtendedStateDiagnostic(VOID_PTR state, UINTN threadIndex);
extern "C" UINT32 CDECL RunAsyncRegisterDiagnostic(VOID_PTR state, UINTN threadIndex);
extern "C" UINT32 CDECL RunKernelExtendedStateDiagnostic();
extern "C" UINT32 CDECL RunX64NonvolatileStatePattern(UINT32(CDECL* callback)());
extern "C" UINT64 CDECL ReadCpuFlagsX64();
extern "C" UINT64 CDECL ReadCurrentPageTableRoot();
extern "C" void CDECL ClobberKernelExtendedState();
extern "C" void CDECL RunInitialExtendedStateDiagnosticThread(VOID_PTR argument);
extern "C" UINT32 CDECL ClobberKernelExtendedStateDiagnosticCallback();
extern "C" UINT32 CDECL YieldForExtendedStateDiagnostic();
#endif
#if defined(KERNEL_ARCH_ARM64)
extern "C" UINT64 VmmArm64ReadTcr();
extern "C" UINT32 CDECL Arm64RunExceptionFrameDiagnostic();
#endif
#if defined(KERNEL_ARCH_ARM64) && defined(_DEBUG)
extern "C" UINT32 CDECL Arm64RunKnownBreakpointDiagnostic();
#endif

namespace Kernel
{
	namespace System
	{
		namespace KTest
		{

			struct ThreadExtendedStateDiagnosticState
			{
				UINT32 Results[2]{};
			};

			struct ThreadExtendedStateDiagnosticThreadArgument
			{
				ThreadExtendedStateDiagnosticState* State = nullptr;
				UINT32 Pattern = 0;
			};

			struct AsyncRegisterDiagnosticState
			{
				volatile UINT64 Counts[2]{};
				UINT64 RegisterResults[2]{};
				UINT64 SavedFlags[2]{};
				UINT64 PeerProgressAtFinish[2]{};
				UINT64 StackResults[2]{};
				UINT64 InitialFlags[2]{};
				volatile UINT64 Ready[2]{};
				UINT64 BarrierResults[2]{};
			};

			static_assert(__builtin_offsetof(AsyncRegisterDiagnosticState, RegisterResults) == 16);
			static_assert(__builtin_offsetof(AsyncRegisterDiagnosticState, SavedFlags) == 32);
			static_assert(__builtin_offsetof(AsyncRegisterDiagnosticState, PeerProgressAtFinish) == 48);
			static_assert(__builtin_offsetof(AsyncRegisterDiagnosticState, StackResults) == 64);
			static_assert(__builtin_offsetof(AsyncRegisterDiagnosticState, InitialFlags) == 80);
			static_assert(__builtin_offsetof(AsyncRegisterDiagnosticState, Ready) == 96);
			static_assert(__builtin_offsetof(AsyncRegisterDiagnosticState, BarrierResults) == 112);

			struct AsyncRegisterDiagnosticThreadArgument
			{
				AsyncRegisterDiagnosticState* State = nullptr;
				UINTN ThreadIndex = 0;
			};

			struct AsyncExtendedStateDiagnosticState
			{
				volatile UINT64 Progress[2]{};
				UINT64 PeerProgressAtFinish[2]{};
				volatile UINT64 Ready[2]{};
				volatile UINT64 Finished[2]{};
				UINT32 Results[2]{};
			};
			static_assert(__builtin_offsetof(AsyncExtendedStateDiagnosticState, Progress) == 0);
			static_assert(__builtin_offsetof(AsyncExtendedStateDiagnosticState, PeerProgressAtFinish) == 16);
			static_assert(__builtin_offsetof(AsyncExtendedStateDiagnosticState, Ready) == 32);
			static_assert(__builtin_offsetof(AsyncExtendedStateDiagnosticState, Finished) == 48);
			static_assert(__builtin_offsetof(AsyncExtendedStateDiagnosticState, Results) == 64);

			struct AsyncExtendedStateDiagnosticThreadArgument
			{
				AsyncExtendedStateDiagnosticState* State = nullptr;
				UINTN ThreadIndex = 0;
			};

			struct DeferredPreemptionDiagnosticState
			{
				volatile BOOLEAN PeerReady = FALSE;
				volatile BOOLEAN LockHeld = FALSE;
				volatile BOOLEAN LockEverHeld = FALSE;
				volatile BOOLEAN HolderDone = FALSE;
				volatile BOOLEAN HolderTimingPassed = FALSE;
				volatile BOOLEAN PeerTimedOut = FALSE;
				volatile UINT64 PeerProgress = 0;
				volatile UINT64 ProgressWhileHeld = 0;
				volatile UINT64 ProgressAfterRelease = 0;
			};

			void WriteSerialText(const CHAR8* text);

			const CHAR8* GetResultColor(const CHAR8* result);

			ConsoleColour GetResultConsoleColour(const CHAR8* result);

			void WriteResult(Console& console, const CHAR8* name, const CHAR8* result);		

			void WriteEarlyResult(const CHAR8* name, const CHAR8* result);

#if defined(_DEBUG)
			BOOLEAN RunSerialReceiveDiagnostics(Console& console, KernelSerialStatus serialInitializationStatus);
			BOOLEAN RunSchedulerStackAllocationRollbackDiagnostic(Console& console);
			BOOLEAN RunSchedulerStackOwnershipDiagnostic(Console& console);
			BOOLEAN RunFreestandingRuntimeDiagnostics(Console& console, UINT32& crtProbeCount,
				UINT32& crtPhase, BOOLEAN* runtimeDiagnosticsPassed);
			BOOLEAN RunContextSwitchTest(Console& console);
			BOOLEAN RunTimedWaitDiagnostics(Console& console);
			BOOLEAN RunThreadManagerDiagnostics(Console& console);
			BOOLEAN RunKernelRangeReservationDiagnostics(Console& console);
			BOOLEAN RunUserMemoryRangeDiagnostics(Console& console);
			BOOLEAN RunInterruptSourceDiagnostics();
			BOOLEAN RunExceptionDispatchDiagnostics(Console& console);
			BOOLEAN RunFat12Diagnostics(Console& console);
			BOOLEAN RunExtDiagnostics(Console& console);
			BOOLEAN RunExFatDiagnostics(Console& console);
#if defined(KERNEL_ARCH_ARM64)
			BOOLEAN RunArm64VirtualMemoryDiagnostics(Console& console);
			BOOLEAN RunArm64ContextSwitchDiagnostics(Console& console);
			BOOLEAN RunArm64CooperativeThreadDiagnostics(Console& console);
			BOOLEAN RunArm64TimerPreemptionDiagnostics(Console& console, BOOLEAN timerAvailable);
#endif
#if defined(KERNEL_ARCH_X64)
			using GuardedEntryStackInitializationFailureCallback = BOOLEAN (*)(VOID_PTR);

			struct GuardedEntryStackRollbackDiagnosticInputs
			{
				const UINTN* BootstrapStackTops = nullptr;
				Kernel::Memory::KernelStack* const* Stacks = nullptr;
				UINTN StackCount = 0;
				const BOOLEAN* Configured = nullptr;
				GuardedEntryStackInitializationFailureCallback InitializeAndReportAllocationFailure = nullptr;
				VOID_PTR Context = nullptr;
			};

			BOOLEAN RunGuardedEntryStackVerificationDiagnostics(Console& console,
				Kernel::Memory::KernelStack* const* stacks, UINTN stackCount, UINT64 expectedStackSize,
				BOOLEAN configured);
			BOOLEAN RunGuardedEntryStackAllocationRollbackDiagnostics(Console& console,
				const GuardedEntryStackRollbackDiagnosticInputs& inputs);
			BOOLEAN RunAddressSpaceDiagnostics(Console& console, UINT64 firmwareCr3,
				UINT64* userAddressBase);
			BOOLEAN RunVfsDiagnostics(Console& console, const UINTN* mountedVolumeIndices,
				UINTN mountedVolumeCount);
			BOOLEAN RunCapabilityDiagnostics(Console& console, UINT64 userAddressBase);
			BOOLEAN RunInitialExtendedStateDiagnostics(Console& console);
			BOOLEAN RunAsyncPreemptionDiagnostics(Console& console);
			BOOLEAN RunExtendedStateDiagnostics(Console& console);
			BOOLEAN RunSyscallSafetyDiagnostics(Console& console);
			BOOLEAN RunCpuContextDiagnostics(Console& console);
			BOOLEAN RunIrqSpinLockDiagnostics(Console& console);
			BOOLEAN RunLocalTimerDiagnostics(Console& console, BOOLEAN* interruptWaitPassed);
#endif
#endif
		}
	}
}