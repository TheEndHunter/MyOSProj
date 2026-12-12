#pragma once

#include <System/KernelConsole.h>
#include <TypeDefs.h>

namespace Kernel::System::Diagnostics
{
#if defined(_DEBUG) && defined(KERNEL_ARCH_X64)
	BOOLEAN RunCapabilityDiagnostics(Console& console, UINT64 userAddressBase);
#endif
}
