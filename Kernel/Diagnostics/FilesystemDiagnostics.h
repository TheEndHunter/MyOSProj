#pragma once

#include "../TypeDefs.h"

#if defined(_DEBUG)
namespace Kernel
{
	namespace System
	{
		class Console;

		namespace Diagnostics
		{
			BOOLEAN RunFat12Diagnostics(Console& console);
			BOOLEAN RunExtDiagnostics(Console& console);
			BOOLEAN RunExFatDiagnostics(Console& console);
#if defined(KERNEL_ARCH_X64)
			BOOLEAN RunVfsDiagnostics(Console& console, const UINTN* mountedVolumeIndices,
				UINTN mountedVolumeCount);
#endif
		}
	}
}
#endif