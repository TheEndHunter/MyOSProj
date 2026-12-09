#include <System/KernelConsole.h>
#include <System/Environment/Unicode.h>
#include <Graphics/RenderContext.h>

namespace Kernel::System
{
	namespace
	{
		inline UINT64 GetStringLength(const CHAR* text)
		{
			UINT64 length = 0;
			while (text[length] != '\0')
				++length;
			return length;
		}
		inline UINT64 GetStringLength(const CHAR8* text)
		{
			UINT64 length = 0;
			while (text[length] != u8'\0')
				++length;
			return length;
		}

		inline UINT64 GetStringLength(const CHAR16* text)
		{
			UINT64 length = 0;
			while (text[length] != u'\0')
				++length;
			return length;
		}

		inline UINT64 GetStringLength(const CHAR32* text)
		{
			UINT64 length = 0;
			while (text[length] != U'\0')
				++length;
			return length;
		}

		KernelSerialStatus WriteSerialCodePoint(CHAR32 codePoint)
		{
			CHAR8 encoded[4]{};
			UINTN length = 0;
			if (codePoint <= 0x7F)
				encoded[length++] = static_cast<CHAR8>(codePoint);
			else if (codePoint <= 0x7FF)
			{
				encoded[length++] = static_cast<CHAR8>(0xC0 | (codePoint >> 6));
				encoded[length++] = static_cast<CHAR8>(0x80 | (codePoint & 0x3F));
			}
			else if (codePoint <= 0xFFFF)
			{
				encoded[length++] = static_cast<CHAR8>(0xE0 | (codePoint >> 12));
				encoded[length++] = static_cast<CHAR8>(0x80 | ((codePoint >> 6) & 0x3F));
				encoded[length++] = static_cast<CHAR8>(0x80 | (codePoint & 0x3F));
			}
			else
			{
				encoded[length++] = static_cast<CHAR8>(0xF0 | (codePoint >> 18));
				encoded[length++] = static_cast<CHAR8>(0x80 | ((codePoint >> 12) & 0x3F));
				encoded[length++] = static_cast<CHAR8>(0x80 | ((codePoint >> 6) & 0x3F));
				encoded[length++] = static_cast<CHAR8>(0x80 | (codePoint & 0x3F));
			}
			return KernelSerial::Write(encoded, length);
		}
	}

	BOOLEAN Console::IsInitialized() const
	{
		return _renderContext != nullptr && _renderContext->IsInitialized() &&
			GetCellWidth() != 0 && GetCellHeight() != 0;
	}

	BOOLEAN Console::HasOutput() const
	{
		return IsInitialized() || KernelSerial::IsInitialized();
	}

	UINTN Console::GetCellWidth() const
	{
		return _cellWidth;
	}

	UINTN Console::GetCellHeight() const
	{
		return _cellHeight;
	}

	Console::Status Console::WriteCodePoint(CHAR32 codePoint, BOOLEAN writeSerial)
	{
		const BOOLEAN graphicsInitialized = IsInitialized();
		BOOLEAN serialOutputFailed = FALSE;
		if (writeSerial && KernelSerial::IsInitialized())
			serialOutputFailed = WriteSerialCodePoint(codePoint) != KernelSerialStatus::Success;
		else if (!graphicsInitialized)
			return Status::NotInitialized;
		if (!graphicsInitialized)
			return serialOutputFailed ? Status::OutputFailure : Status::Success;

		const UINTN width = static_cast<UINTN>(_renderContext->GetWidth());
		const UINTN height = static_cast<UINTN>(_renderContext->GetHeight());
		const UINTN cellWidth = GetCellWidth();
		const UINTN lineHeight = GetCellHeight();
		if (codePoint == '\r')
		{
			_cursorX = 0;
			return serialOutputFailed ? Status::OutputFailure : Status::Success;
		}
		if (codePoint == '\n')
		{
			AdvanceLine();
			return serialOutputFailed ? Status::OutputFailure : Status::Success;
		}
		if (codePoint == '\t')
		{
			const UINTN cell = _cursorX / cellWidth;
			const UINTN nextTab = ((cell / 4) + 1) * 4;
			while (_cursorX / cellWidth < nextTab)
				if (WriteCodePoint(' ', FALSE) != Status::Success)
					return Status::OutputFailure;
			return serialOutputFailed ? Status::OutputFailure : Status::Success;
		}

		if (_cursorX > width - cellWidth)
			AdvanceLine();
		if (_cursorY > height - lineHeight)
		{
			_renderContext->ClearScreen();
			_cursorY = 0;
		}
		if (_usePCSF2)
			_renderContext->DrawPCSF2Char(_cursorX, _cursorY, static_cast<CHAR16>(codePoint <= MAX_UINT16 ? codePoint : '?'));
		else
			_renderContext->DrawPSF1CodePoint(_cursorX, _cursorY, codePoint);
		_cursorX += cellWidth;
		return serialOutputFailed ? Status::OutputFailure : Status::Success;
	}

	void Console::AdvanceLine()
	{
		_cursorX = 0;
		_cursorY += GetCellHeight();
		const UINTN height = static_cast<UINTN>(_renderContext->GetHeight());
		if (_cursorY > height - GetCellHeight())
		{
			if (_renderContext != nullptr)
				_renderContext->ClearScreen();
			_cursorY = 0;
		}
	}

	Graphics::Colour GetColour(ConsoleColour colour)
	{
		static constexpr UINT32 palette[] =
		{
			0x000000, 0x0000AA, 0x00AA00, 0x00AAAA,
			0xAA0000, 0xAA00AA, 0xAA5500, 0xAAAAAA,
			0x555555, 0x5555FF, 0x55FF55, 0x55FFFF,
			0xFF5555, 0xFF55FF, 0xFFFF55, 0xFFFFFF
		};
		const UINT8 index = static_cast<UINT8>(colour);
		const UINT32 value = index < sizeof(palette) / sizeof(palette[0]) ? palette[index] : palette[0];
		return Graphics::Colour(static_cast<UINT8>((value >> 16) & 0xFF), static_cast<UINT8>((value >> 8) & 0xFF), static_cast<UINT8>(value & 0xFF));
	}

	Console::Console()
		: _renderContext(nullptr), _pcsf1Font(nullptr), _pcsf2Font(nullptr),
		_cursorX(0), _cursorY(0), _cellWidth(8), _cellHeight(0), _foreground(0x00FFFFFF), _background(0x00000000),
		_defaultForeground(0x00FFFFFF), _defaultBackground(0x00000000), _usePCSF1(FALSE), _usePCSF2(FALSE)
	{}

	Console::Status Console::Initialize(Kernel::Graphics::RenderContext* context, ConsoleColour background,
		ConsoleColour foreground, Kernel::Graphics::Font::PCSF::PCSF1* pcsf1, Kernel::Graphics::Font::PCSF::PCSF2* pcsf2)
	{
		if (context == nullptr || !context->IsInitialized() ||
			(pcsf1 != nullptr && !pcsf1->IsValid()) || (pcsf2 != nullptr && !pcsf2->IsValid()))
			return Status::InvalidParameters;

		const UINTN cellWidth = pcsf1 != nullptr ? 8 : pcsf2 != nullptr ? pcsf2->Header.Width : static_cast<UINTN>(context->GetFontWidth());
		const UINTN cellHeight = pcsf1 != nullptr ? pcsf1->Header.CharSize : pcsf2 != nullptr ? pcsf2->Header.Height : static_cast<UINTN>(context->GetFontHeight());
		if (cellWidth == 0 || cellHeight == 0 || context->GetWidth() < cellWidth || context->GetHeight() < cellHeight)
			return Status::InvalidParameters;

		_renderContext = context;
		_pcsf1Font = pcsf1;
		_pcsf2Font = pcsf2;
		_cursorX = 0;
		_cursorY = 0;
		_cellWidth = cellWidth;
		_cellHeight = cellHeight;
		_foreground = GetColour(foreground).AsRGBA();
		_background = GetColour(background).AsRGBA();
		_defaultForeground = _foreground;
		_defaultBackground = _background;
		_usePCSF1 = pcsf1 != nullptr || (pcsf2 == nullptr && context->HasPCSF1Font());
		_usePCSF2 = !_usePCSF1 && (pcsf2 != nullptr || (pcsf1 == nullptr && context->HasPCSF2Font()));
		context->SetBackgroundColour(GetColour(background));
		context->SetForeground1Colour(GetColour(foreground));
		context->SetTextColour(GetColour(foreground));
		if (pcsf1 != nullptr && pcsf2 != nullptr)
			context->SetFonts(pcsf1, pcsf2);
		else if (pcsf1 != nullptr)
			context->SetPCSF1Font(pcsf1);
		else if (pcsf2 != nullptr)
			context->SetPCSF2Font(pcsf2);
		return Status::Success;
	}


	Console::Status Console::Write(CHAR chr)
	{
		return  Write(&chr);
	}
	Console::Status Console::Write(CHAR8 u8chr)
	{
		return  Write(&u8chr);
	}
	Console::Status Console::Write(CHAR16 u16chr)
	{
		return  Write(&u16chr);
	}
	Console::Status Console::Write(CHAR32 u32chr)
	{
		return  Write(&u32chr);
	}

	Console::Status Console::Write(const CHAR* message)
	{
		return Write(reinterpret_cast<const CHAR8*>(message));
	}
	Console::Status Console::Write(const CHAR8* message)
	{
		if (message == nullptr)
			return Console::Status::InvalidParameters;

		if (!HasOutput())
			return Console::Status::NotInitialized;


		UINT64 len = GetStringLength(message);

		if (len < 1)
			return Console::Status::InvalidParameters;

		for (UINTN offset = 0; offset < len;)
		{
			const Kernel::System::Environment::UnicodeDecodeResult decoded = Kernel::System::Environment::Unicode::DecodeUtf8(message + offset, len - offset);
			if (decoded.UnitsConsumed == 0)
				return Console::Status::InvalidParameters;
			offset += decoded.UnitsConsumed;
			const Status writeStatus = WriteCodePoint(decoded.CodePoint);
			if (writeStatus != Status::Success)
				return writeStatus;
		}
		return Console::Status::Success;
	}
	Console::Status Console::Write(const CHAR16* message)
	{
		if (message == nullptr)
			return Console::Status::InvalidParameters;

		if (!HasOutput())
			return Console::Status::NotInitialized;


		UINT64 len = GetStringLength(message);

		if (len < 1)
			return Console::Status::InvalidParameters;

		for (UINTN offset = 0; offset < len;)
		{
			const Kernel::System::Environment::UnicodeDecodeResult decoded = Kernel::System::Environment::Unicode::DecodeUtf16(message + offset, len - offset);
			if (decoded.UnitsConsumed == 0)
				return Console::Status::InvalidParameters;
			offset += decoded.UnitsConsumed;
			const Status writeStatus = WriteCodePoint(decoded.CodePoint);
			if (writeStatus != Status::Success)
				return writeStatus;
		}
		return Console::Status::Success;
	}
	Console::Status Console::Write(const CHAR32* message)
	{
		if (message == nullptr)
			return Console::Status::InvalidParameters;

		if (!HasOutput())
			return Console::Status::NotInitialized;


		UINT64 len = GetStringLength(message);

		if (len < 1)
			return Console::Status::InvalidParameters;

		for (UINTN offset = 0; offset < len;)
		{
			const Kernel::System::Environment::UnicodeDecodeResult decoded = Kernel::System::Environment::Unicode::DecodeUtf32(message + offset, len - offset);
			if (decoded.UnitsConsumed == 0)
				return Console::Status::InvalidParameters;
			offset += decoded.UnitsConsumed;
			const Status writeStatus = WriteCodePoint(decoded.CodePoint);
			if (writeStatus != Status::Success)
				return writeStatus;
		}
		return Console::Status::Success;
	}

	Console::Status Console::Write(const CHAR* message, UINT64 length) 
	{
		return Write(reinterpret_cast<const CHAR8*>(message), length);
	}
	Console::Status Console::Write(const CHAR8* message, UINT64 length) 
	{
		if (message == nullptr)
			return Console::Status::InvalidParameters;

		if (!HasOutput())
			return Console::Status::NotInitialized;

		UINT64 msgLength = GetStringLength(message);

		if (msgLength < length)
			return Console::Status::InvalidParameters;

		if (length < 1)
			return Console::Status::InvalidParameters;

		for (UINTN offset = 0; offset < length;)
		{
			const Kernel::System::Environment::UnicodeDecodeResult decoded = Kernel::System::Environment::Unicode::DecodeUtf8(message + offset, length - offset);
			if (decoded.UnitsConsumed == 0)
				return Console::Status::InvalidParameters;
			offset += decoded.UnitsConsumed;
			const Status writeStatus = WriteCodePoint(decoded.CodePoint);
			if (writeStatus != Status::Success)
				return writeStatus;
		}
		return Console::Status::Success;
	}
	Console::Status Console::Write(const CHAR16* message, UINT64 length) 
	{
		if (message == nullptr)
			return Console::Status::InvalidParameters;

		if (!HasOutput())
			return Console::Status::NotInitialized;

		UINT64 msgLength = GetStringLength(message);

		if (msgLength < length)
			return Console::Status::InvalidParameters;

		if (length < 1)
			return Console::Status::InvalidParameters;

		for (UINTN offset = 0; offset < length;)
		{
			const Kernel::System::Environment::UnicodeDecodeResult decoded = Kernel::System::Environment::Unicode::DecodeUtf16(message + offset, length - offset);
			if (decoded.UnitsConsumed == 0)
				return Console::Status::InvalidParameters;
			offset += decoded.UnitsConsumed;
			const Status writeStatus = WriteCodePoint(decoded.CodePoint);
			if (writeStatus != Status::Success)
				return writeStatus;
		}
		return Console::Status::Success;
	}
	Console::Status Console::Write(const CHAR32* message, UINT64 length) 
	{
		if (message == nullptr)
			return Console::Status::InvalidParameters;

		if (!HasOutput())
			return Console::Status::NotInitialized;

		UINT64 msgLength = GetStringLength(message);

		if (msgLength < length)
			return Console::Status::InvalidParameters;

		if (length < 1)
			return Console::Status::InvalidParameters;

		for (UINTN offset = 0; offset < length;)
		{
			const Kernel::System::Environment::UnicodeDecodeResult decoded = Kernel::System::Environment::Unicode::DecodeUtf32(message + offset, length - offset);
			if (decoded.UnitsConsumed == 0)
				return Console::Status::InvalidParameters;
			offset += decoded.UnitsConsumed;
			const Status writeStatus = WriteCodePoint(decoded.CodePoint);
			if (writeStatus != Status::Success)
				return writeStatus;
		}
		return Console::Status::Success;
	}

	Console::Status Console::WriteLine(CHAR chr)
	{
		Console::Status s = Write(&chr);
		if (s != Console::Status::Success)
			return s;
		return Write("\r\n");
	}
	Console::Status Console::WriteLine(CHAR8 u8chr)
	{
		Console::Status s = Write(&u8chr);
		if (s != Console::Status::Success)
			return s;
		return Write(u8"\r\n");
	}
	Console::Status Console::WriteLine(CHAR16 u16chr)
	{
		Console::Status s = Write(&u16chr);
		if (s != Console::Status::Success)
			return s;
		return Write(u"\r\n");
	}
	Console::Status Console::WriteLine(CHAR32 u32chr)
	{
		Console::Status s = Write(&u32chr);
		if (s != Console::Status::Success)
			return s;
		return Write(U"\r\n");
	}
	Console::Status Console::WriteLine(const CHAR* message)
	{
		Console::Status s = Write(message);
		if (s != Console::Status::Success)
			return s;
		return Write("\r\n");
	}
	Console::Status Console::WriteLine(const CHAR8* message)
	{
		Console::Status s = Write(message);
		if (s != Console::Status::Success)
			return s;
		return Write(u8"\r\n");
	}
	Console::Status Console::WriteLine(const CHAR16* message)
	{
		Console::Status s = Write(message);
		if (s != Console::Status::Success)
			return s;
		return Write(U"\r\n");
	}
	Console::Status Console::WriteLine(const CHAR32* message)
	{
		Console::Status s = Write(message);
		if (s != Console::Status::Success)
			return s;
		return Write(U"\r\n");
	}

	Console::Status Console::WriteLine(const CHAR* message, UINT64 length)
	{
		Console::Status s = Write(message, length);
		if (s != Console::Status::Success)
			return s;
		return Write("\r\n");
	}
	Console::Status Console::WriteLine(const CHAR8* message, UINT64 length)
	{
		Console::Status s = Write(message, length);
		if (s != Console::Status::Success)
			return s;
		return Write(u8"\r\n");
	}
	Console::Status Console::WriteLine(const CHAR16* message, UINT64 length)
	{
		Console::Status s = Write(message, length);
		if (s != Console::Status::Success)
			return s;
		return Write(u"\r\n");
	}
	Console::Status Console::WriteLine(const CHAR32* message, UINT64 length)
	{
		Console::Status s = Write(message, length);
		if (s != Console::Status::Success)
			return s;
		return Write(U"\r\n");
	}


	Console::Status Console::SetConsoleColours(ConsoleColour background, ConsoleColour foreground)
	{
		if (!IsInitialized())
			return Status::NotInitialized;
		_background = GetColour(background).AsRGBA();
		_foreground = GetColour(foreground).AsRGBA();
		if (_renderContext != nullptr)
		{
			_renderContext->SetBackgroundColour(GetColour(background));
			_renderContext->SetForeground1Colour(GetColour(foreground));
			_renderContext->SetTextColour(GetColour(foreground));
		}
		return Status::Success;
	}

	Console::Status Console::SetConsoleBackground(ConsoleColour background)
	{
		if (!IsInitialized())
			return Status::NotInitialized;
		_background = GetColour(background).AsRGBA();
		if (_renderContext != nullptr)
			_renderContext->SetBackgroundColour(GetColour(background));
		return Status::Success;
	}

	Console::Status Console::SetConsoleForeground(ConsoleColour foreground)
	{
		if (!IsInitialized())
			return Status::NotInitialized;
		_foreground = GetColour(foreground).AsRGBA();
		if (_renderContext != nullptr)
		{
			_renderContext->SetForeground1Colour(GetColour(foreground));
			_renderContext->SetTextColour(GetColour(foreground));
		}
		return Status::Success;
	}

	Console::Status Console::ResetConsoleColour()
	{
		if (!IsInitialized())
			return Status::NotInitialized;
		_foreground = _defaultForeground;
		_background = _defaultBackground;
		if (_renderContext != nullptr)
		{
			_renderContext->SetBackgroundColour(Graphics::Colour::FromRGBA(_defaultBackground));
			_renderContext->SetForeground1Colour(Graphics::Colour::FromRGBA(_defaultForeground));
			_renderContext->SetTextColour(Graphics::Colour::FromRGBA(_defaultForeground));
		}
		return Status::Success;
	}

	Console::Status Console::ClearScreen()
	{
		if (!IsInitialized())
			return Status::NotInitialized;
		_renderContext->ClearScreen();
		_cursorX = 0;
		_cursorY = 0;
		return Status::Success;
	}

	Console::Status Console::ClearScreen(ConsoleColour background)
	{
		const Status status = SetConsoleBackground(background);
		return status == Status::Success ? ClearScreen() : status;
	}

	Console::Status Console::ClearScreen(ConsoleColour background, ConsoleColour foreground)
	{
		const Status status = SetConsoleColours(background, foreground);
		return status == Status::Success ? ClearScreen() : status;
	}

	Console::Status Console::SetCursorPosition(UINT32 x, UINT32 y)
	{
		if (!IsInitialized())
			return Status::NotInitialized;
		if (x >= GetScreenCharWidth() || y >= GetScreenCharHeight())
			return Status::InvalidParameters;
		_cursorX = static_cast<UINTN>(x) * GetCellWidth();
		_cursorY = static_cast<UINTN>(y) * GetCellHeight();
		return Status::Success;
	}

	Console::Status Console::SetCursorPosition(Kernel::Numerics::Vect2D<UINT32> position)
	{
		return SetCursorPosition(position.X, position.Y);
	}

	Kernel::Numerics::Vect2D<UINT32> Console::GetCursorPosition() const
	{
		if (!IsInitialized() || GetCellWidth() == 0 || GetCellHeight() == 0)
			return Kernel::Numerics::Vect2D<UINT32>();
		return Kernel::Numerics::Vect2D<UINT32>(static_cast<UINT32>(_cursorX / GetCellWidth()), static_cast<UINT32>(_cursorY / GetCellHeight()));
	}

	UINT64 Console::GetScreenCharWidth() const
	{
		if (!IsInitialized() || GetCellWidth() == 0)
			return 0;
		const UINT64 width = _renderContext->GetWidth();
		return width / GetCellWidth();
	}

	UINT64 Console::GetScreenCharHeight() const
	{
		if (!IsInitialized() || GetCellHeight() == 0)
			return 0;
		const UINT64 height = _renderContext->GetHeight();
		return height / GetCellHeight();
	}

	Console::Status Console::UsePCSF1()
	{
		if (!IsInitialized())
			return Status::NotInitialized;
		if (_pcsf1Font != nullptr && !_pcsf1Font->IsValid())
			return Status::Unsupported;
		if (_pcsf1Font == nullptr && !_renderContext->HasBootPCSF1Font() && !_renderContext->HasPCSF1Font())
			return Status::Unsupported;
		if (_pcsf1Font != nullptr || _renderContext->HasBootPCSF1Font())
			_renderContext->SetPCSF1Font(_pcsf1Font);
		_usePCSF1 = TRUE;
		_usePCSF2 = FALSE;
		_cellWidth = 8;
		_cellHeight = static_cast<UINTN>(_renderContext->GetFontHeight());
		if (_cellHeight == 0)
			return Status::Unsupported;
		return Status::Success;
	}

	Console::Status Console::UsePCSF2()
	{
		if (!IsInitialized())
			return Status::NotInitialized;
		if (_pcsf2Font == nullptr || !_pcsf2Font->IsValid())
			return Status::Unsupported;
		_usePCSF1 = FALSE;
		_usePCSF2 = TRUE;
		_cellWidth = _pcsf2Font->Header.Width;
		_cellHeight = _pcsf2Font->Header.Height;
		_renderContext->SetPCSF2Font(_pcsf2Font);
		return Status::Success;
	}



}
