#pragma once

#include "../TypeDefs.h"

#if defined(_DEBUG) && defined(KERNEL_ARCH_X64)
namespace Kernel
{
	namespace System
	{
		class Console;

		namespace Diagnostics
		{
			BOOLEAN RunInterruptExtendedStateDiagnostics(Console& console);
			BOOLEAN RunThreadExtendedStateDiagnostics(Console& console);
			BOOLEAN RunAsyncExtendedStateDiagnostics(Console& console);
		}
	}
}
#endif
