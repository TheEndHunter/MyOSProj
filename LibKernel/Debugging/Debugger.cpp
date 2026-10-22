#include <Debugging/Debugger.h>

namespace Common::Debugging
{
	Debugger::Debugger(Common::System::Console& console)
		: _console(console)
	{
	}

	Common::System::Console::Status Debugger::Write(const CHAR16* text) const
	{
		if (text == nullptr)
			return Common::System::Console::Status::InvalidParameters;

		UINTN length = 0;
		while (text[length] != u'\0')
			++length;
		return _console.WriteUtf16(text, length);
	}

	Common::System::Console::Status Debugger::PrintTagged(const CHAR16* tag, const CHAR16* message, BOOLEAN line) const
	{
		if (message == nullptr)
			return Common::System::Console::Status::InvalidParameters;

		Common::System::Console::Status status = Write(tag);
		if (status != Common::System::Console::Status::Success)
			return status;

		status = Write(message);
		if (status != Common::System::Console::Status::Success || !line)
			return status;

		return Write(u"\r\n");
	}

	Common::System::Console::Status Debugger::PrintDebugLine(const CHAR16* message) const { return PrintTagged(u"[DEBUG] ", message, TRUE); }
	Common::System::Console::Status Debugger::PrintInfoLine(const CHAR16* message) const { return PrintTagged(u"[INFO] ", message, TRUE); }
	Common::System::Console::Status Debugger::PrintWarningLine(const CHAR16* message) const { return PrintTagged(u"[WARN] ", message, TRUE); }
	Common::System::Console::Status Debugger::PrintErrorLine(const CHAR16* message) const { return PrintTagged(u"[ERROR] ", message, TRUE); }
	Common::System::Console::Status Debugger::PrintCriticalLine(const CHAR16* message) const { return PrintTagged(u"[CRITICAL] ", message, TRUE); }
	Common::System::Console::Status Debugger::PrintDebug(const CHAR16* message) const { return PrintTagged(u"[DEBUG] ", message, FALSE); }
	Common::System::Console::Status Debugger::PrintInfo(const CHAR16* message) const { return PrintTagged(u"[INFO] ", message, FALSE); }
	Common::System::Console::Status Debugger::PrintWarning(const CHAR16* message) const { return PrintTagged(u"[WARN] ", message, FALSE); }
	Common::System::Console::Status Debugger::PrintError(const CHAR16* message) const { return PrintTagged(u"[ERROR] ", message, FALSE); }
	Common::System::Console::Status Debugger::PrintCritical(const CHAR16* message) const { return PrintTagged(u"[CRITICAL] ", message, FALSE); }

	Common::System::Environment::KernelError Debugger::WaitForKey(CHAR16) const
	{
		return Common::System::Environment::KernelError::InputReadFailed;
	}

	Common::System::Environment::KernelError Debugger::WaitForKey() const
	{
		return Common::System::Environment::KernelError::InputReadFailed;
	}
}