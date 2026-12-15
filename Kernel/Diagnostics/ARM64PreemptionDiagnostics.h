#pragma once

#include <System/KernelConsole.h>
#include <TypeDefs.h>

namespace Kernel::System::Diagnostics
{
#if defined(_DEBUG) && defined(KERNEL_ARCH_ARM64)
	BOOLEAN RunArm64TimerPreemptionDiagnostics(Console& console, BOOLEAN timerAvailable);
	BOOLEAN RunArm64DeferredPreemptionDiagnostics(Console& console, BOOLEAN timerAvailable);
#endif
}
