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
extern "C" UINT64 CDECL ReadCurrentPageTableRoot();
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

			void WriteSerialText(const CHAR8* text);

			const CHAR8* GetResultColor(const CHAR8* result);

			ConsoleColour GetResultConsoleColour(const CHAR8* result);

			void WriteResult(Console& console, const CHAR8* name, const CHAR8* result);		

			void WriteEarlyResult(const CHAR8* name, const CHAR8* result);

#if defined(_DEBUG)
			BOOLEAN RunSerialReceiveDiagnostics(Console& console, KernelSerialStatus serialInitializationStatus);
			BOOLEAN RunSchedulerStackAllocationRollbackDiagnostic(Console& console);
			BOOLEAN RunSchedulerStackOwnershipDiagnostic(Console& console);
			BOOLEAN RunContextSwitchTest(Console& console);
			BOOLEAN RunTimedWaitDiagnostics(Console& console);
			BOOLEAN RunThreadManagerDiagnostics(Console& console);
			BOOLEAN RunKernelRangeReservationDiagnostics(Console& console);
			BOOLEAN RunUserMemoryRangeDiagnostics(Console& console);
			BOOLEAN RunInterruptSourceDiagnostics();
			BOOLEAN RunExceptionDispatchDiagnostics(Console& console);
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
			BOOLEAN RunCapabilityDiagnostics(Console& console, UINT64 userAddressBase);
			BOOLEAN RunSyscallSafetyDiagnostics(Console& console);
			BOOLEAN RunCpuContextDiagnostics(Console& console);
			BOOLEAN RunIrqSpinLockDiagnostics(Console& console);
			BOOLEAN RunLocalTimerDiagnostics(Console& console, BOOLEAN* interruptWaitPassed);
#endif
#endif
		}
	}
}