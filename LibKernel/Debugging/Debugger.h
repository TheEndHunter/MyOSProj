#pragma once

#include <System/Environment/KernelErrors.h>
#include <System/KernelConsole.h>

namespace Kernel::Debugging
{
	struct Debugger
	{
		explicit Debugger(Kernel::System::Console& console);

		Kernel::System::Console::Status PrintDebugLine(const CHAR16* message) const;
		Kernel::System::Console::Status PrintInfoLine(const CHAR16* message) const;
		Kernel::System::Console::Status PrintWarningLine(const CHAR16* message) const;
		Kernel::System::Console::Status PrintErrorLine(const CHAR16* message) const;
		Kernel::System::Console::Status PrintCriticalLine(const CHAR16* message) const;
		Kernel::System::Console::Status PrintDebug(const CHAR16* message) const;
		Kernel::System::Console::Status PrintInfo(const CHAR16* message) const;
		Kernel::System::Console::Status PrintWarning(const CHAR16* message) const;
		Kernel::System::Console::Status PrintError(const CHAR16* message) const;
		Kernel::System::Console::Status PrintCritical(const CHAR16* message) const;

		Kernel::System::Environment::KernelError WaitForKey(CHAR16 key) const;
		Kernel::System::Environment::KernelError WaitForKey() const;

	private:
		Kernel::System::Console& _console;

		Kernel::System::Console::Status Write(const CHAR16* text) const;
		Kernel::System::Console::Status PrintTagged(const CHAR16* tag, const CHAR16* message, BOOLEAN line) const;
	};
}