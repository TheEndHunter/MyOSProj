#include "ConsoleInitialization.h"

#include <Graphics/RenderContext.h>
#include <System/KernelConsole.h>

namespace Kernel::Startup
{
	GraphicsConsoleInitializationResult InitializeGraphicsAndConsole(
		const Kernel::System::Boot::BootInformation* bootInformation,
		Kernel::System::Console& console)
	{
		Kernel::Graphics::RenderContext* renderContext =
			Kernel::Graphics::RenderContext::Initialize(bootInformation);
		const BOOLEAN graphicsAvailable = renderContext != nullptr && renderContext->IsInitialized();
		if (graphicsAvailable)
		{
			renderContext->ClearScreen(Kernel::Graphics::Colour(16, 32, 48));
			renderContext->DrawFilledRectangle(200, 200, 200, 200, 10,
				Kernel::Graphics::Colours::White, Kernel::Graphics::Colours::Red);
			renderContext->DrawFilledCircle(renderContext->GetWidth() / 2, renderContext->GetHeight() / 2, 100,
				Kernel::Graphics::Colours::Magenta);
		}

		const BOOLEAN consoleAvailable = graphicsAvailable &&
			console.Initialize(renderContext, Kernel::System::ConsoleColour::Blue, Kernel::System::ConsoleColour::White) ==
			Kernel::System::Console::Status::Success;
		return { graphicsAvailable, consoleAvailable };
	}
}
