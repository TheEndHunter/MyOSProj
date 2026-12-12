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
			BOOLEAN RunFreestandingRuntimeDiagnostics(Console& console);
		}
	}
}
#endif