#pragma once

#include "../TypeDefs.h"
#include <System/KernelConsole.h>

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
			void WriteDiagnosticText(Console& console, const CHAR8* text);
			void WriteDiagnosticHex64(Console& console, UINT64 value);
#endif
		}
	}
}
