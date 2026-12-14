#pragma once

#include <System/KernelConsole.h>
#include <TypeDefs.h>

namespace Kernel::System::Diagnostics
{
#if defined(_DEBUG) && defined(KERNEL_ARCH_ARM64)
	BOOLEAN RunArm64VirtualMemoryDiagnostics(Console& console, UINT64* userAddressBase);
#endif
}
