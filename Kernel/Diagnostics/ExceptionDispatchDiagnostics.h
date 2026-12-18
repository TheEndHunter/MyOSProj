#pragma once

#include <System/KernelConsole.h>
#include <System/Boot/BootInformation.h>
#include <TypeDefs.h>

#if defined(KERNEL_ARCH_X64) && (defined(MYOS_TEST_KERNEL_BREAKPOINT) || defined(_DEBUG))
extern "C" void CDECL TriggerKernelBreakpoint();
#endif
#if defined(KERNEL_ARCH_X64) && defined(MYOS_TEST_KERNEL_PAGE_FAULT)
extern "C" void CDECL TriggerKernelPageFault();
#endif
#if defined(KERNEL_ARCH_X64) && defined(MYOS_TEST_KERNEL_NMI_VECTOR)
extern "C" void CDECL TriggerKernelNmiVector();
#endif
#if defined(KERNEL_ARCH_ARM64) && defined(_DEBUG)
extern "C" UINT32 CDECL Arm64RunKnownBreakpointDiagnostic();
#endif

namespace Kernel::System::Diagnostics
{
#if defined(_DEBUG) && (defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64))
	BOOLEAN RunExceptionDispatchDiagnostics(Console& console,
		const Kernel::System::Boot::BootInformation* bootInformation);
#endif
}