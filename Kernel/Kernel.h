#pragma once

#include "TypeDefs.h"
#include <System/Boot/BootInformation.h>

namespace kernel
{
	void CDECL KrnlMain(const Kernel::System::Boot::BootInformation* bootInformation);
}

#if defined(KERNEL_ARCH_X64) && defined(MYOS_TEST_KERNEL_BREAKPOINT)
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

#endif
#if defined(KERNEL_ARCH_ARM64)
extern "C" UINT64 VmmArm64ReadTcr();
extern "C" UINT32 CDECL Arm64RunExceptionFrameDiagnostic();
#endif