#pragma once

#include <System/KernelConsole.h>
#include <TypeDefs.h>

#if defined(KERNEL_ARCH_X64) && defined(_DEBUG)
extern "C" UINT64 CDECL ReadCurrentPageTableRoot();
#endif

namespace Kernel::System::Diagnostics
{
#if defined(_DEBUG) && defined(KERNEL_ARCH_X64)
	BOOLEAN RunAddressSpaceDiagnostics(Console& console, UINT64 firmwareCr3,
		UINT64* userAddressBase);
#endif
}
