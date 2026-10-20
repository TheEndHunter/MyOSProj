#include <System/Console.h>
#include <System/Environment/Unicode.h>

namespace Common::System
{
	Common::Numerics::Vect2D<UINT32> Empty_V2DU32 = Common::Numerics::Vect2D<UINT32>();

	Console::Console(Graphics::RenderContext* c, ConsoleColour backgroundDefault, ConsoleColour foregroundDefault, Graphics::Font::PCSF::PCSF1* pcsf1, Efi::SystemTable* systemTable)
	{
		_context = c;
		_systemTable = systemTable;
		if (_context != nullptr)
		{
			_context->SetPCSF1Font(pcsf1);
			_context->SetBackgroundColour(GetColour(backgroundDefault));
			_context->SetForeground1Colour(GetColour(foregroundDefault));
			_context->SetTextColour(GetColour(foregroundDefault));
		}
		_pcsf1 = pcsf1;
		_pcsf2 = nullptr;

		_bgColour = backgroundDefault;
		_bgColourDefault = backgroundDefault;
		_fgColour = foregroundDefault;
		_fgColourDefault = foregroundDefault;

		_cursorPos = Empty_V2DU32;

		_usePCSF1 = pcsf1 != nullptr;
		_usePCSF2 = FALSE;
		_cursorVisible = FALSE;
	}

	Console::Console(Graphics::RenderContext* c, ConsoleColour backgroundDefault, ConsoleColour foregroundDefault, Graphics::Font::PCSF::PCSF2* pcsf2, Efi::SystemTable* systemTable)
	{
		_context = c;
		_systemTable = systemTable;
		if (_context != nullptr)
		{
			_context->SetPCSF2Font(pcsf2);
			_context->SetBackgroundColour(GetColour(backgroundDefault));
			_context->SetForeground1Colour(GetColour(foregroundDefault));
			_context->SetTextColour(GetColour(foregroundDefault));
		}
		_pcsf1 = nullptr;
		_pcsf2 = pcsf2;
		_bgColour = backgroundDefault;
		_bgColourDefault = backgroundDefault;
		_fgColour = foregroundDefault;
		_fgColourDefault = foregroundDefault;
		_cursorPos = Empty_V2DU32;
		
		_usePCSF1 = FALSE;
		_usePCSF2 = pcsf2 != nullptr;
		_cursorVisible = FALSE;
	}

	Console::Console(Graphics::RenderContext* c, ConsoleColour backgroundDefault, ConsoleColour foregroundDefault, Graphics::Font::PCSF::PCSF1* pcsf1, Graphics::Font::PCSF::PCSF2* pcsf2, Efi::SystemTable* systemTable)
	{
		_context = c;
		_systemTable = systemTable;
		if (_context != nullptr)
		{
			_context->SetPCSF1Font(pcsf1);
			_context->SetPCSF2Font(pcsf2);
			_context->SetBackgroundColour(GetColour(backgroundDefault));
			_context->SetForeground1Colour(GetColour(foregroundDefault));
			_context->SetTextColour(GetColour(foregroundDefault));
		}
		_pcsf1 = pcsf1;
		_pcsf2 = pcsf2;
		_bgColour = backgroundDefault;
		_bgColourDefault = backgroundDefault;
		_fgColour = foregroundDefault;
		_fgColourDefault = foregroundDefault;
		_cursorPos = Empty_V2DU32;
		_usePCSF1 = pcsf1 != nullptr;
		_usePCSF2 = pcsf1 == nullptr && pcsf2 != nullptr;
		_cursorVisible = FALSE;
	}

	void Console::Write(const CHAR16* str)
	{
		if (_context == nullptr || str == nullptr)
		{
			return;
		}

		UINT64 charWidth = 0;
		UINT64 charHeight = 0;
		if (_usePCSF1 && _pcsf1 != nullptr)
		{
			charWidth = 8;
			charHeight = _pcsf1->Header.CharSize;
		}
		else if (_usePCSF2 && _pcsf2 != nullptr)
		{
			charWidth = _pcsf2->Header.Width;
			charHeight = _pcsf2->Header.Height;
		}
		if (charWidth == 0 || charHeight == 0)
		{
			return;
		}

		const UINT64 columns = GetScreenCharWidth();
		const UINT64 rows = GetScreenCharHeight();
		if (columns == 0 || rows == 0)
		{
			return;
		}

		UINT64 x = _cursorPos.X;
		UINT64 y = _cursorPos.Y;

		for (UINT64 i = 0; str[i] != u'\0'; ++i)
		{
			if (str[i] == u'\r')
			{
				continue;
			}
			if (str[i] == u'\n')
			{
				x = 0;
				++y;
			}
			else
			{
				if (x >= columns)
				{
					x = 0;
					++y;
				}
				if (y >= rows)
				{
					break;
				}

				if (_usePCSF1)
				{
					_context->DrawPCSF1Char(x * charWidth, y * charHeight, str[i]);
				}
				else
				{
					_context->DrawPCSF2Char(x * charWidth, y * charHeight, str[i]);
				}

				++x;
			}
			if (y >= rows)
			{
				break;
			}
		}

		_cursorPos = Common::Numerics::Vect2D<UINT32>((UINT32)x, (UINT32)y);
	}

	void Console::WriteLine(const CHAR16* str)
	{
		if (_context == nullptr)
		{
			return;
		}

		Write(str);
		Write(Common::System::Environment::UTF<CHAR16>::NewLine);
	}

	void Console::Write(const CHAR8* str)
	{
		if (_context == nullptr || str == nullptr)
		{
			return;
		}

		CHAR16* utf16 = Common::System::Environment::UTF<CHAR16>::FromUTF8String(str);
		if (utf16 == nullptr)
		{
			return;
		}
		Write(utf16);
		delete[] utf16;
	}

	void Console::WriteLine(const CHAR8* str)
	{
		if (_context == nullptr)
		{
			return;
		}

		Write(str);
		Write(Common::System::Environment::UTF<CHAR8>::NewLine);
	}

	void Console::Write(const CHAR16 c)
	{
		const CHAR16 str[] = { c, u'\0' };
		Write(str);
	}

	void Console::WriteLine(const CHAR16 c)
	{
		if (_context == nullptr)
		{
			return;
		}

		Write(c);
		Write(Common::System::Environment::UTF<CHAR16>::NewLine);
	}

	void Console::Write(const CHAR8 c)
	{
		const CHAR8 str[] = { c, u8'\0' };
		Write(str);
	}

	void Console::WriteLine(const CHAR8 c)
	{
		if (_context == nullptr)
		{
			return;
		}

		Write(c);
		Write(Common::System::Environment::UTF<CHAR8>::NewLine);
	}

	void Console::SetConsoleColours(ConsoleColour bg, ConsoleColour fg)
	{
		if (_context == nullptr)
		{
			return;
		}

		_bgColour = bg;
		_fgColour = fg;

		_context->SetBackgroundColour(GetColour(_bgColour));
		_context->SetForeground1Colour(GetColour(fg));
		_context->SetTextColour(GetColour(fg));

	}

	void Console::SetConsoleBackground(ConsoleColour bg)
	{
		if (_context == nullptr)
		{
			return;
		}

		_bgColour = bg;

		_context->SetBackgroundColour(GetColour(_bgColour));
	}

	void Console::SetConsoleForeground(ConsoleColour fg)
	{
		if (_context == nullptr)
		{
			return;
		}

		_fgColour = fg;

		_context->SetForeground1Colour(GetColour(_fgColour));
		_context->SetTextColour(GetColour(_fgColour));
	}

	void Console::ResetConsoleColour()
	{
		if (_context == nullptr)
		{
			return;
		}

		_bgColour = _bgColourDefault;
		_fgColour = _fgColourDefault;

		_context->SetBackgroundColour(GetColour(_bgColour));
		_context->SetForeground1Colour(GetColour(_fgColour));
		_context->SetTextColour(GetColour(_fgColour));

	}

	CHAR16 Console::ReadKey()
	{
		Efi::InputKey key;
		if (ReadKeyStroke(key) != Efi::Status::Success)
		{
			return u'\0';
		}

		return key.UnicodeChar;
	}

	Efi::Status Console::ReadKeyStroke(Efi::InputKey& key)
	{
		return ReadInputKey(key);
	}

	CHAR16* Console::ReadLine()
	{
		if (_systemTable == nullptr || _systemTable->ConIn == nullptr || _systemTable->BootServices == nullptr)
		{
			return nullptr;
		}

		const UINT64 columns = GetScreenCharWidth();
		const UINT64 rows = GetScreenCharHeight();
		UINT64 startX = _cursorPos.X;
		UINT64 startY = _cursorPos.Y;

		if (columns != 0 && rows != 0)
		{
			if (startX >= columns)
			{
				startX = 0;
				++startY;
			}
		}

		const UINT64 maxLength = (UINT64)((UINTN)-1) - 1;
		UINT64 capacity = maxLength < 31 ? maxLength + 1 : 32;
		CHAR16* buffer = new CHAR16[(UINTN)capacity];
		if (buffer == nullptr)
		{
			return nullptr;
		}

		UINT64 length = 0;
		buffer[0] = u'\0';
		for (;;)
		{
			Efi::InputKey key;
			if (ReadInputKey(key) != Efi::Status::Success)
			{
				delete[] buffer;
				return nullptr;
			}

			if (key.UnicodeChar == u'\r' || key.UnicodeChar == u'\n')
			{
				Write(Common::System::Environment::UTF<CHAR16>::NewLine);
				return buffer;
			}

			if (key.UnicodeChar == Common::System::Environment::UTF<CHAR16>::Backspace)
			{
				if (length == 0)
				{
					continue;
				}

				--length;
				buffer[length] = u'\0';
				if (_context != nullptr && columns != 0 && rows != 0)
				{
					const UINT64 previousCell = startX + length;
					const UINT64 eraseX = previousCell % columns;
					const UINT64 eraseY = startY + previousCell / columns;
					UINT64 charWidth = 0;
					UINT64 charHeight = 0;
					if (_usePCSF1 && _pcsf1 != nullptr)
					{
			charWidth = 8;
						charHeight = _pcsf1->Header.CharSize;
					}
					else if (_usePCSF2 && _pcsf2 != nullptr)
					{
						charWidth = _pcsf2->Header.Width;
						charHeight = _pcsf2->Header.Height;
					}
					if (charWidth != 0 && charHeight != 0 && eraseY < rows)
					{
						SetCursorPosition((UINT32)eraseX, (UINT32)eraseY);
						for (UINT64 y = 0; y < charHeight; ++y)
						{
							_context->SetPixelRowBackgroundColour(eraseX * charWidth, eraseY * charHeight + y, charWidth, GetColour(_bgColour));
						}
					}
				}
				continue;
			}

			if (key.UnicodeChar < u' ' || key.UnicodeChar == 0x7F || length >= maxLength)
			{
				continue;
			}

			if (length + 1 >= capacity)
			{
				UINT64 newCapacity = capacity * 2;
				if (newCapacity <= capacity || newCapacity > maxLength + 1)
				{
					newCapacity = maxLength + 1;
				}
				CHAR16* newBuffer = new CHAR16[(UINTN)newCapacity];
				if (newBuffer == nullptr)
				{
					delete[] buffer;
					return nullptr;
				}
				for (UINT64 i = 0; i <= length; ++i)
				{
					newBuffer[i] = buffer[i];
				}
				delete[] buffer;
				buffer = newBuffer;
				capacity = newCapacity;
			}

			buffer[length++] = key.UnicodeChar;
			buffer[length] = u'\0';
			Write(key.UnicodeChar);
		}
	}

	Efi::Status Console::ReadInputKey(Efi::InputKey& key)
	{
		if (_systemTable == nullptr || _systemTable->ConIn == nullptr || _systemTable->BootServices == nullptr)
		{
			return Efi::Status::InvalidParameter;
		}

		for (;;)
		{
			UINTN eventIndex = 0;
			Efi::Status status = _systemTable->BootServices->WaitForEvent(1, &_systemTable->ConIn->WaitForKey, &eventIndex);
			if (status != Efi::Status::Success)
			{
				return status;
			}

			status = _systemTable->ConIn->ReadKeyStroke(_systemTable->ConIn, &key);
			if (status == Efi::Status::NotReady)
			{
				continue;
			}
			return status;
		}
	}

	void Console::ClearScreen()
	{
		if (_context == nullptr)
		{
			return;
		}

		_context->ClearScreen();
		_cursorPos = Empty_V2DU32;
	}

	void Console::ClearScreen(ConsoleColour bg)
	{
		if (_context == nullptr)
		{
			return;
		}

		_bgColour = bg;

		_context->SetBackgroundColour(GetColour(bg));
		_context->ClearScreen();
		_cursorPos = Empty_V2DU32;
	}

	void Console::ClearScreen(ConsoleColour bg, ConsoleColour fg)
	{
		if (_context == nullptr)
		{
			return;
		}

		_bgColour = bg;
		_fgColour = fg;

		_context->SetBackgroundColour(GetColour(bg));
		_context->SetForeground1Colour(GetColour(fg));
		_context->SetTextColour(GetColour(fg));

		_context->ClearScreen();
		_cursorPos = Empty_V2DU32;
	}

	void Console::SetCursorPosition(UINT32 x, UINT32 y)
	{
		if (_context == nullptr)
		{
			return;
		}

		_cursorPos = Common::Numerics::Vect2D<UINT32>(x, y);
	}

	void Console::SetCursorPosition(Common::Numerics::Vect2D<UINT32> pos)
	{
		if (_context == nullptr)
		{
			return;
		}

		_cursorPos = pos;
	}

	void Console::SetCursorVisibility(BOOLEAN visible)
	{
		if (_context == nullptr)
		{
			return;
		}

		_cursorVisible = visible;
	}

	Common::Numerics::Vect2D<UINT32> Console::GetCursorPosition()
	{
		if (_context == nullptr)
		{
			return Empty_V2DU32;
		}

		return _cursorPos;
	}

	BOOLEAN Console::GetCursorVisibility()
	{
		return _cursorVisible;
	}

	UINT64 Console::GetScreenCharWidth()
	{
		if (_context == nullptr)
		{
			return 0;
		}

		// Return the number of character cells that fit across the screen.
		UINT64 charWidth = 0;
		if (_usePCSF1 && _pcsf1 != nullptr)
		{
			charWidth = 8;
		}
		else if (_usePCSF2 && _pcsf2 != nullptr)
		{
			charWidth = _pcsf2->Header.Width;
		}
		return charWidth == 0 ? 0 : _context->GetWidth() / charWidth;
	}

	UINT64 Console::GetScreenCharHeight()
	{
		if (_context == nullptr)
		{
			return 0;
		}

		// Return the number of character cells that fit down the screen.
		UINT64 charHeight = 0;
		if (_usePCSF1 && _pcsf1 != nullptr)
		{
			charHeight = _pcsf1->Header.CharSize;
		}
		else if (_usePCSF2 && _pcsf2 != nullptr)
		{
			charHeight = _pcsf2->Header.Height;
		}
		return charHeight == 0 ? 0 : _context->GetHeight() / charHeight;
	}

	void Console::UsePCSF1()
	{
		if (_pcsf1 == nullptr)
		{
			return;
		}
		_usePCSF1 = TRUE;
		_usePCSF2 = FALSE;
	}

	void Console::UsePCSF2()
	{
		if (_pcsf2 == nullptr)
		{
			return;
		}
		_usePCSF1 = FALSE;
		_usePCSF2 = TRUE;
	}

	Console::~Console()
	{
	}

	Graphics::Colour GetColour(const ConsoleColour colour)
	{
		switch (colour)
		{
		case ConsoleColour::Black:
			return Graphics::Colours::Black;
		case ConsoleColour::Blue:
			return Graphics::Colours::Blue;
		case ConsoleColour::Green:
			return Graphics::Colours::Green;
		case ConsoleColour::Cyan:
			return Graphics::Colours::Cyan;
		case ConsoleColour::Red:
			return Graphics::Colours::Red;
		case ConsoleColour::Magenta:
			return Graphics::Colours::Magenta;
		case ConsoleColour::Brown:
			return Graphics::Colours::Brown;
		case ConsoleColour::LightGray:
			return Graphics::Colours::LightGray;
		case ConsoleColour::DarkGray:
			return Graphics::Colours::DarkGray;
		case ConsoleColour::LightBlue:
			return Graphics::Colours::LightBlue;
		case ConsoleColour::LightGreen:
			return Graphics::Colours::LightGreen;
		case ConsoleColour::LightCyan:
			return Graphics::Colours::LightCyan;
		case ConsoleColour::LightRed:
			return Graphics::Colours::LightRed;
		case ConsoleColour::LightMagenta:
			return Graphics::Colours::LightMagenta;
		case ConsoleColour::LightBrown:
			return Graphics::Colours::LightBrown;
		case ConsoleColour::White:
			return Graphics::Colours::White;
		default:
			return Graphics::Colours::Black;
		}
	}
}