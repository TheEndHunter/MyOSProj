#pragma once

#include <System/Boot/BootInformation.h>
#include <TypeDefs.h>

namespace Kernel::System
{
	class Console;
}

namespace Kernel::Startup
{
	struct GraphicsConsoleInitializationResult
	{
		BOOLEAN GraphicsAvailable;
		BOOLEAN ConsoleAvailable;
	};

	GraphicsConsoleInitializationResult InitializeGraphicsAndConsole(
		const Kernel::System::Boot::BootInformation* bootInformation,
		Kernel::System::Console& console);
}
