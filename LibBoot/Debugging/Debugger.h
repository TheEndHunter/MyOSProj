#pragma once
#include <TypeDefs.h>
#include <SystemTable.h>
#include <Protocols/IO/Serial/SerialIOProtocol.h>

namespace Common::Debugging
{
	typedef void (*LOGDEBUGMSG)(const CHAR16* message);
	typedef void (*LOGINFOMSG)(const CHAR16* message);
	typedef void (*LOGWARNINGMSG)(const CHAR16* message);
	typedef void (*LOGERRORMSG)(const CHAR16* message);
	typedef void (*LOGCRITICALMSG)(const CHAR16* message);
	typedef void (*DGBWAITFORKEY)(CHAR16 key);
	
	struct Debugger
	{
	public:
		Debugger(Efi::SystemTable* sysTable);

		void PrintDebugLine(const CHAR16* msg) const;
		void PrintInfoLine(const CHAR16* msg) const;
		void PrintWarningLine(const CHAR16* msg) const;
		void PrintErrorLine(const CHAR16* msg) const;
		void PrintCriticalLine(const CHAR16* msg) const;
		void PrintDebug(const CHAR16* msg) const;
		void PrintInfo(const CHAR16* msg) const;
		void PrintWarning(const CHAR16* msg) const;
		void PrintError(const CHAR16* msg) const;
		void PrintCritical(const CHAR16* msg) const;
		void WaitForKey(const CHAR16 key) const;
		void WaitForKey() const;
		Efi::Status GetSerialStatus() const;
		Efi::Status SetSerialOnly();
	private:
		Efi::SystemTable* _sysTbl;
		Efi::SerialIOProtocol* _serial;
		mutable Efi::Status _serialStatus;
		BOOLEAN _consoleOutputEnabled;

		void PrintLine(const CHAR16* str) const;
		void Print(const CHAR16* str) const;
		Efi::Status WriteSerial(const CHAR16* str) const;
	};
}