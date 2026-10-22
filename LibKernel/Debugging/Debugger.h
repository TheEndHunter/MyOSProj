#pragma once

#include <System/Environment/KernelErrors.h>
#include <System/Console.h>

namespace Common::Debugging
{
	struct Debugger
	{
		explicit Debugger(Common::System::Console& console);

		Common::System::Console::Status PrintDebugLine(const CHAR16* message) const;
		Common::System::Console::Status PrintInfoLine(const CHAR16* message) const;
		Common::System::Console::Status PrintWarningLine(const CHAR16* message) const;
		Common::System::Console::Status PrintErrorLine(const CHAR16* message) const;
		Common::System::Console::Status PrintCriticalLine(const CHAR16* message) const;
		Common::System::Console::Status PrintDebug(const CHAR16* message) const;
		Common::System::Console::Status PrintInfo(const CHAR16* message) const;
		Common::System::Console::Status PrintWarning(const CHAR16* message) const;
		Common::System::Console::Status PrintError(const CHAR16* message) const;
		Common::System::Console::Status PrintCritical(const CHAR16* message) const;

		Common::System::Environment::KernelError WaitForKey(CHAR16 key) const;
		Common::System::Environment::KernelError WaitForKey() const;

	private:
		Common::System::Console& _console;

		Common::System::Console::Status Write(const CHAR16* text) const;
		Common::System::Console::Status PrintTagged(const CHAR16* tag, const CHAR16* message, BOOLEAN line) const;
	};
}