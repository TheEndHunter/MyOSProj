#pragma once

#include <System/KernelConsole.h>
#include <TypeDefs.h>

namespace Kernel::System::Diagnostics
{
#if defined(_DEBUG)
	BOOLEAN RunKernelRangeReservationDiagnostics(Console& console);
	BOOLEAN RunUserMemoryRangeDiagnostics(Console& console);
#endif
}
