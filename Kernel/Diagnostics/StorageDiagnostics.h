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
			BOOLEAN RunPartitionDiagnostics(Console& console);
			BOOLEAN RunF01StorageDiagnostics(Console& console);
			BOOLEAN RunMonitorContextDiagnostics(Console& console);
		}
	}
}
#endif