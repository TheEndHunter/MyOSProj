#pragma once

#include <System/KernelConsole.h>
#include <TypeDefs.h>

namespace Kernel::System::Diagnostics
{
#if defined(_DEBUG) && defined(KERNEL_ARCH_X64)
	BOOLEAN RunX64LocalTimerDiagnostics(Console& console, BOOLEAN* interruptWaitPassed);
#endif
}