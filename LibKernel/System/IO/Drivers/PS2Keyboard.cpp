#include <System/IO/Drivers/PS2Keyboard.h>

#if defined(_MSC_VER) && (defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64))
#include <intrin.h>
#endif

namespace Kernel::IO::Drivers
{
	namespace
	{
		constexpr UINT16 DataPort = 0x60;
		constexpr UINT16 StatusPort = 0x64;
		constexpr UINT16 CommandPort = 0x64;
		constexpr UINT32 PollLimit = 100000;

		BOOLEAN s_initialized = FALSE;
		BOOLEAN s_leftShiftPressed = FALSE;
		BOOLEAN s_rightShiftPressed = FALSE;
		BOOLEAN s_capsLock = FALSE;
		BOOLEAN s_extendedCode = FALSE;
		UINT8 s_pauseBytesRemaining = 0;

		BOOLEAN IsShiftPressed()
		{
			return s_leftShiftPressed || s_rightShiftPressed;
		}

#if defined(_MSC_VER) && (defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64))
		BOOLEAN WaitForInputBufferEmpty()
		{
			for (UINT32 attempt = 0; attempt < PollLimit; ++attempt)
			{
				const UINT8 status = __inbyte(StatusPort);
				if (status == 0xFF)
					return FALSE;
				if ((status & 0x02) == 0)
					return TRUE;
				__nop();
			}
			return FALSE;
		}

		BOOLEAN WriteControllerCommand(UINT8 command)
		{
			if (!WaitForInputBufferEmpty())
				return FALSE;
			__outbyte(CommandPort, command);
			return TRUE;
		}

		BOOLEAN WriteControllerData(UINT8 data)
		{
			if (!WaitForInputBufferEmpty())
				return FALSE;
			__outbyte(DataPort, data);
			return TRUE;
		}

		BOOLEAN ReadKeyboardResponse(UINT8* response)
		{
			if (response == nullptr)
				return FALSE;
			for (UINT32 attempt = 0; attempt < PollLimit; ++attempt)
			{
				const UINT8 status = __inbyte(StatusPort);
				if (status == 0xFF)
					return FALSE;
				if ((status & 0x01) != 0)
				{
					const UINT8 data = __inbyte(DataPort);
					if ((status & 0x20) == 0)
					{
						*response = data;
						return TRUE;
					}
				}
				__nop();
			}
			return FALSE;
		}

		PS2KeyboardStatus SendKeyboardCommand(UINT8 command)
		{
			for (UINTN attempt = 0; attempt < 3; ++attempt)
			{
				if (!WriteControllerData(command))
					return PS2KeyboardStatus::IoError;

				UINT8 response = 0;
				if (!ReadKeyboardResponse(&response))
					return PS2KeyboardStatus::IoError;
				if (response == 0xFA)
					return PS2KeyboardStatus::Success;
				if (response != 0xFE)
					return PS2KeyboardStatus::IoError;
			}
			return PS2KeyboardStatus::IoError;
		}
#endif

		CHAR16 GetKeyCharacter(UINT8 scanCode)
		{
			if (scanCode >= 0x02 && scanCode <= 0x0D)
			{
				static constexpr CHAR16 normal[] = u"1234567890-=";
				static constexpr CHAR16 shifted[] = u"!@#$%^&*()_+";
				return IsShiftPressed() ? shifted[scanCode - 0x02] : normal[scanCode - 0x02];
			}

			CHAR16 character = 0;
			if (scanCode >= 0x10 && scanCode <= 0x19)
			{
				static constexpr CHAR16 row[] = u"qwertyuiop";
				character = row[scanCode - 0x10];
			}
			else if (scanCode >= 0x1E && scanCode <= 0x26)
			{
				static constexpr CHAR16 row[] = u"asdfghjkl";
				character = row[scanCode - 0x1E];
			}
			else if (scanCode >= 0x2C && scanCode <= 0x32)
			{
				static constexpr CHAR16 row[] = u"zxcvbnm";
				character = row[scanCode - 0x2C];
			}
			else
			{
				switch (scanCode)
				{
				case 0x01: return 0x1B;   // ESC
				case 0x0E: return u'\b';  // Backspace
				case 0x0F: return u'\t';  // Tab
				case 0x1C: return u'\n';  // Enter / Return
				case 0x1A: return IsShiftPressed() ? u'{' : u'[';
				case 0x1B: return IsShiftPressed() ? u'}' : u']';
				case 0x27: return IsShiftPressed() ? u':' : u';';
				case 0x28: return IsShiftPressed() ? u'"' : u'\'';
				case 0x29: return IsShiftPressed() ? u'~' : u'`';
				case 0x2B: return IsShiftPressed() ? u'|' : u'\\';
				case 0x33: return IsShiftPressed() ? u'<' : u',';
				case 0x34: return IsShiftPressed() ? u'>' : u'.';
				case 0x35: return IsShiftPressed() ? u'?' : u'/';
				case 0x39: return u' ';    // Spacebar

					// Numpad key mapping
				case 0x37: return u'*';
				case 0x4A: return u'-';
				case 0x4E: return u'+';
				case 0x47: return u'7';
				case 0x48: return u'8';
				case 0x49: return u'9';
				case 0x4B: return u'4';
				case 0x4C: return u'5';
				case 0x4D: return u'6';
				case 0x4F: return u'1';
				case 0x50: return u'2';
				case 0x51: return u'3';
				case 0x52: return u'0';
				case 0x53: return u'.';
				default: return 0;
				}
			}

			const BOOLEAN uppercase = IsShiftPressed() != s_capsLock;
			return uppercase ? static_cast<CHAR16>(character - u'a' + u'A') : character;
		}
	}

	PS2KeyboardStatus PS2Keyboard::Initialize()
	{
		if (s_initialized)
			return PS2KeyboardStatus::Success;

#if defined(_MSC_VER) && (defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64))
		if (__inbyte(StatusPort) == 0xFF)
			return PS2KeyboardStatus::IoError;

		if (!WriteControllerCommand(0xAD) || !WriteControllerCommand(0xA7))
			return PS2KeyboardStatus::IoError;

		for (UINT32 attempt = 0; attempt < PollLimit; ++attempt)
		{
			const UINT8 status = __inbyte(StatusPort);
			if (status == 0xFF)
				return PS2KeyboardStatus::IoError;
			if ((status & 0x01) == 0)
				break;
			(void)__inbyte(DataPort);
		}

		if (!WriteControllerCommand(0x20))
			return PS2KeyboardStatus::IoError;

		UINT8 commandByte = 0;
		if (!ReadKeyboardResponse(&commandByte))
			return PS2KeyboardStatus::IoError;
		commandByte = static_cast<UINT8>((commandByte & ~0x03) | 0x40);
		if (!WriteControllerCommand(0x60) || !WriteControllerData(commandByte) || !WriteControllerCommand(0xAE))
			return PS2KeyboardStatus::IoError;

		const PS2KeyboardStatus enableStatus = SendKeyboardCommand(0xF4);
		if (enableStatus != PS2KeyboardStatus::Success)
			return enableStatus;

		s_leftShiftPressed = FALSE;
		s_rightShiftPressed = FALSE;
		s_capsLock = FALSE;
		s_extendedCode = FALSE;
		s_pauseBytesRemaining = 0;
		s_initialized = TRUE;
		return PS2KeyboardStatus::Success;
#else
		return PS2KeyboardStatus::UnsupportedArchitecture;
#endif
	}

	PS2KeyboardStatus PS2Keyboard::ReadKey(CHAR16* key)
	{
		if (key == nullptr)
			return PS2KeyboardStatus::InvalidParameters;
		*key = 0;
		if (!s_initialized)
			return PS2KeyboardStatus::NotInitialized;

#if defined(_MSC_VER) && (defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64))
		for (UINT32 attempt = 0; attempt < PollLimit; ++attempt)
		{
			const UINT8 status = __inbyte(StatusPort);
			if (status == 0xFF)
				return PS2KeyboardStatus::IoError;
			if ((status & 0x01) == 0)
				return PS2KeyboardStatus::NoKeyAvailable;

			const UINT8 scanCode = __inbyte(DataPort);
			if ((status & 0x20) != 0)
				continue;
			if (s_pauseBytesRemaining != 0)
			{
				--s_pauseBytesRemaining;
				continue;
			}
			if (scanCode == 0xE1)
			{
				s_pauseBytesRemaining = 5;
				continue;
			}
			if (scanCode == 0xE0)
			{				
				s_extendedCode = TRUE;
				continue;
			}
			if (s_extendedCode)
			{
				s_extendedCode = FALSE;
				continue;
			}

			const BOOLEAN released = (scanCode & 0x80) != 0;
			const UINT8 keyCode = scanCode & 0x7F;
			if (keyCode == 0x2A || keyCode == 0x36)
			{
				if (keyCode == 0x2A)
					s_leftShiftPressed = !released;
				else
					s_rightShiftPressed = !released;
				continue;
			}
			if (keyCode == 0x3A)
			{
				if (!released)
					s_capsLock = !s_capsLock;
				continue;
			}
			if (released)
				continue;

			const CHAR16 character = GetKeyCharacter(keyCode);
			if (character == 0)
				continue;
			*key = character;
			return PS2KeyboardStatus::Success;
		}
		return PS2KeyboardStatus::NoKeyAvailable;
#else
		return PS2KeyboardStatus::UnsupportedArchitecture;
#endif
	}
}
