#pragma once

#include <System/KernelConsole.h>
#include <TypeDefs.h>

#if defined(KERNEL_ARCH_ARM64) && defined(_DEBUG)
extern "C" UINT32 CDECL Arm64RunExceptionFrameDiagnostic();
#endif

namespace Kernel::System::Diagnostics
{
#if defined(_DEBUG) && defined(KERNEL_ARCH_ARM64)
	BOOLEAN RunArm64ContextSwitchDiagnostics(Console& console);
#endif
}
