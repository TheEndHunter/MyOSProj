#include <Debugging/Debugger.h>
#include <Protocols/IO/Console/ConsoleColor.h>
#include <System/Environment/Unicode.h>

namespace Common::Debugging
{
    inline static void SetConsoleColor(Efi::SystemTable* systemTable, UINT8 v, BOOLEAN enabled)
    {
        if (enabled && systemTable != nullptr && systemTable->ConOut != nullptr)
        {
            systemTable->ConOut->SetAttribute(systemTable->ConOut, v);
        }
    }

    Debugger::Debugger(Efi::SystemTable* sysTable)
    {
        _sysTbl = sysTable;
        _serial = nullptr;
        _serialStatus = Efi::Status::InvalidParameter;
        _consoleOutputEnabled = TRUE;

        if (_sysTbl == nullptr || _sysTbl->BootServices == nullptr)
        {
            return;
        }

        VOID_PTR serial = nullptr;
        _serialStatus = _sysTbl->BootServices->LocateProtocol(&Efi::SerialIOProtocolGuid, nullptr, &serial);
        if (_serialStatus == Efi::Status::Success)
        {
            _serial = (Efi::SerialIOProtocol*)serial;
            if (_serial == nullptr)
            {
                _serialStatus = Efi::Status::DeviceError;
            }
        }
    }

    Efi::Status Debugger::GetSerialStatus() const
    {
        return _serialStatus;
    }

    Efi::Status Debugger::SetSerialOnly()
    {
        if (_serial == nullptr)
        {
            return _serialStatus == Efi::Status::Success ? Efi::Status::DeviceError : _serialStatus;
        }
        if (_serialStatus != Efi::Status::Success)
        {
            return _serialStatus;
        }

        _consoleOutputEnabled = FALSE;
        return Efi::Status::Success;
    }

    Efi::Status Debugger::WriteSerial(const CHAR16* str) const
    {
        if (_serial == nullptr)
        {
            return _serialStatus;
        }

        if (Common::System::Environment::UTF<CHAR16>::IsNullOrEmpty(str) == TRUE)
        {
            return Efi::Status::Success;
        }

        CHAR8* utf8 = Common::System::Environment::UTF<CHAR16>::ToUTF8String(str);
        if (utf8 == nullptr)
        {
            _serialStatus = Efi::Status::OutOfResources;
            return _serialStatus;
        }

        UINTN length = 0;
        while (utf8[length] != u8'\0')
        {
            ++length;
        }

        UINTN offset = 0;
        while (offset < length)
        {
            UINTN bytesToWrite = length - offset;
            Efi::Status status = _serial->Write(_serial, &bytesToWrite, utf8 + offset);
            if (status != Efi::Status::Success)
            {
                _serialStatus = status;
                break;
            }
            if (bytesToWrite == 0 || bytesToWrite > length - offset)
            {
                _serialStatus = Efi::Status::DeviceError;
                break;
            }
            offset += bytesToWrite;
            _serialStatus = Efi::Status::Success;
        }

        delete[] utf8;
        return _serialStatus;
    }

    void Debugger::PrintLine(const CHAR16* str) const
    {
        if (Common::System::Environment::UTF<CHAR16>::IsNullOrEmpty(str) == TRUE)
        {
            return;
        }

        Efi::Status serialStatus = WriteSerial(str);
        if (serialStatus == Efi::Status::Success)
        {
            WriteSerial(Common::System::Environment::UTF<CHAR16>::NewLine);
        }
        if (_consoleOutputEnabled && _sysTbl != nullptr && _sysTbl->ConOut != nullptr)
        {
            _sysTbl->ConOut->OutputString(_sysTbl->ConOut, str);
            _sysTbl->ConOut->OutputString(_sysTbl->ConOut, Common::System::Environment::UTF<CHAR16>::NewLine);
        }
    }

    void Debugger::Print(const CHAR16* str) const
    {
        if (Common::System::Environment::UTF<CHAR16>::IsNullOrEmpty(str) == TRUE)
        {
            return;
        }

        WriteSerial(str);
        if (_consoleOutputEnabled && _sysTbl != nullptr && _sysTbl->ConOut != nullptr)
        {
            _sysTbl->ConOut->OutputString(_sysTbl->ConOut, str);
        }
    }
    void Debugger::PrintDebugLine(const CHAR16* msg) const
    {
        SetConsoleColor(_sysTbl, Efi::ConsoleColor::_Debug, _consoleOutputEnabled);
        PrintLine(msg);
        SetConsoleColor(_sysTbl, Efi::ConsoleColor::_Default, _consoleOutputEnabled);
    }

    void Debugger::PrintInfoLine(const CHAR16* msg) const
    {
        SetConsoleColor(_sysTbl, Efi::ConsoleColor::_Info, _consoleOutputEnabled);
        PrintLine(msg);
        SetConsoleColor(_sysTbl, Efi::ConsoleColor::_Default, _consoleOutputEnabled);
    }

    void Debugger::PrintWarningLine(const CHAR16* msg) const
    {
        SetConsoleColor(_sysTbl, Efi::ConsoleColor::_Warning, _consoleOutputEnabled);
        PrintLine(msg);
        SetConsoleColor(_sysTbl, Efi::ConsoleColor::_Default, _consoleOutputEnabled);
    }

    void Debugger::PrintErrorLine(const CHAR16* msg) const
    {
        SetConsoleColor(_sysTbl, Efi::ConsoleColor::_Error, _consoleOutputEnabled);
        PrintLine(msg);
        SetConsoleColor(_sysTbl, Efi::ConsoleColor::_Default, _consoleOutputEnabled);
    }

    void Debugger::PrintCriticalLine(const CHAR16* msg) const
    {
        SetConsoleColor(_sysTbl, Efi::ConsoleColor::_Fatal, _consoleOutputEnabled);
        PrintLine(msg);
        SetConsoleColor(_sysTbl, Efi::ConsoleColor::_Default, _consoleOutputEnabled);
    }
    void Debugger::PrintDebug(const CHAR16* msg) const
	{
        SetConsoleColor(_sysTbl, Efi::ConsoleColor::_Debug, _consoleOutputEnabled);
        Print(msg);
        SetConsoleColor(_sysTbl, Efi::ConsoleColor::_Default, _consoleOutputEnabled);
    }
    void Debugger::PrintInfo(const CHAR16* msg) const
    {
        SetConsoleColor(_sysTbl, Efi::ConsoleColor::_Info, _consoleOutputEnabled);
        Print(msg);
        SetConsoleColor(_sysTbl, Efi::ConsoleColor::_Default, _consoleOutputEnabled);
    }
    void Debugger::PrintWarning(const CHAR16* msg) const
    {
        SetConsoleColor(_sysTbl, Efi::ConsoleColor::_Warning, _consoleOutputEnabled);
        Print(msg);
        SetConsoleColor(_sysTbl, Efi::ConsoleColor::_Default, _consoleOutputEnabled);
    }
    void Debugger::PrintError(const CHAR16* msg) const
    {
        SetConsoleColor(_sysTbl, Efi::ConsoleColor::_Error, _consoleOutputEnabled);
        Print(msg);
        SetConsoleColor(_sysTbl, Efi::ConsoleColor::_Default, _consoleOutputEnabled);
    }
    void Debugger::PrintCritical(const CHAR16* msg) const
    {
        SetConsoleColor(_sysTbl, Efi::ConsoleColor::_Fatal, _consoleOutputEnabled);
        Print(msg);
        SetConsoleColor(_sysTbl, Efi::ConsoleColor::_Default, _consoleOutputEnabled);
    }
    void Debugger::WaitForKey(const CHAR16 key) const
    {
        Efi::Status status = Efi::Status::Success;
        Efi::InputKey inputKey = Efi::KEYS::Null;
        _sysTbl->ConIn->Reset(_sysTbl->ConIn, false);
        /*Await for a specific key to be entered, otherwise clear ConsoleIn*/
        do
        {
            status = _sysTbl->BootServices->WaitForEvent(1, &_sysTbl->ConIn->WaitForKey, nullptr);
            if (status != Efi::Status::Success)
            {
                PrintErrorLine(u"Error in WaitForEvent");
                return;
            }

            status = _sysTbl->ConIn->ReadKeyStroke(_sysTbl->ConIn, &inputKey);
			_sysTbl->ConIn->Reset(_sysTbl->ConIn, false);

            if (status != Efi::Status::Success)
            {
                PrintErrorLine(u"Error in ReadKeyStroke");
                return;
            }
        } while (inputKey != key);

        _sysTbl->ConIn->Reset(_sysTbl->ConIn, false);
    }
    void Debugger::WaitForKey() const
    {

        Efi::Status status = Efi::Status::Success;
        Efi::InputKey inputKey = Efi::KEYS::Null;
        
        _sysTbl->ConIn->Reset(_sysTbl->ConIn, false);

        /*Await for a specific key to be entered, otherwise clear ConsoleIn*/
        do
        {
            status = _sysTbl->BootServices->WaitForEvent(1, &_sysTbl->ConIn->WaitForKey, nullptr);
            if (status != Efi::Status::Success)
            {
                PrintErrorLine(u"Error in WaitForEvent");
                return;
            }

            status = _sysTbl->ConIn->ReadKeyStroke(_sysTbl->ConIn, &inputKey);
            _sysTbl->ConIn->Reset(_sysTbl->ConIn, false);

            if (status != Efi::Status::Success)
            {
                PrintErrorLine(u"Error in ReadKeyStroke");
                return;
            }
        } while (inputKey == Efi::KEYS::Null);

        _sysTbl->ConIn->Reset(_sysTbl->ConIn,false);
    }
}