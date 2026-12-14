#pragma once

#include <System/Processes/ThreadManager.h>

namespace Kernel::Startup
{
	Kernel::System::Processes::ThreadManagerStatus StartPersistentKernelWorker();
}
