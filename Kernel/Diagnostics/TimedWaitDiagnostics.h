#pragma once

#include <System/KernelConsole.h>
#include <TypeDefs.h>

namespace Kernel::System::Diagnostics
{
#if defined(_DEBUG)
	BOOLEAN RunTimedWaitDiagnostics(Console& console);
#endif
}
