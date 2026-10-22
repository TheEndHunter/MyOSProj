#include <System/Console.h>
#include <System/Environment/Unicode.h>
#include <Graphics/RenderContext.h>

namespace Common::System
{
	namespace
	{
		UINTN GetStringLength(const CHAR8* text)
		{
			UINTN length = 0;
			while (text[length] != 0)
				++length;
			return length;
		}

		UINTN GetStringLength(const CHAR16* text)
		{
			UINTN length = 0;
			while (text[length] != 0)
				++length;
			return length;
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
	{
	}

	Console::Status Console::Initialize(Common::Graphics::RenderContext* context, ConsoleColour background,
		ConsoleColour foreground, Common::Graphics::Font::PCSF::PCSF1* pcsf1, Common::Graphics::Font::PCSF::PCSF2* pcsf2)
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

	Console::Status Console::WriteUtf8(const CHAR8* text, UINTN length)
	{
		if (!IsInitialized())
			return Status::NotInitialized;
		if (text == nullptr && length != 0)
			return Status::InvalidParameters;

		for (UINTN offset = 0; offset < length;)
		{
			const auto decoded = Kernel::System::Environment::Unicode::DecodeUtf8(text + offset, length - offset);
			if (decoded.UnitsConsumed == 0)
				return Status::InvalidParameters;
			offset += decoded.UnitsConsumed;
			WriteCodePoint(decoded.CodePoint);
		}
		return Status::Success;
	}

	Console::Status Console::WriteUtf16(const CHAR16* text, UINTN length)
	{
		if (!IsInitialized())
			return Status::NotInitialized;
		if (text == nullptr && length != 0)
			return Status::InvalidParameters;

		for (UINTN offset = 0; offset < length;)
		{
			const auto decoded = Kernel::System::Environment::Unicode::DecodeUtf16(text + offset, length - offset);
			if (decoded.UnitsConsumed == 0)
				return Status::InvalidParameters;
			offset += decoded.UnitsConsumed;
			WriteCodePoint(decoded.CodePoint);
		}
		return Status::Success;
	}

	Console::Status Console::WriteUtf32(const UINT32* text, UINTN length)
	{
		if (!IsInitialized())
			return Status::NotInitialized;
		if (text == nullptr && length != 0)
			return Status::InvalidParameters;

		for (UINTN offset = 0; offset < length;)
		{
			const auto decoded = Kernel::System::Environment::Unicode::DecodeUtf32(text + offset, length - offset);
			if (decoded.UnitsConsumed == 0)
				return Status::InvalidParameters;
			offset += decoded.UnitsConsumed;
			WriteCodePoint(decoded.CodePoint);
		}
		return Status::Success;
	}

	Console::Status Console::Write(const CHAR8* text)
	{
		return text == nullptr ? Status::InvalidParameters : WriteUtf8(text, GetStringLength(text));
	}

	Console::Status Console::Write(const CHAR16* text)
	{
		return text == nullptr ? Status::InvalidParameters : WriteUtf16(text, GetStringLength(text));
	}

	Console::Status Console::Write(CHAR8 character)
	{
		return WriteUtf8(&character, 1);
	}

	Console::Status Console::Write(CHAR16 character)
	{
		return WriteUtf16(&character, 1);
	}

	Console::Status Console::WriteLine(const CHAR8* text)
	{
		const Status status = Write(text);
		return status == Status::Success ? WriteUtf8("\n", 1) : status;
	}

	Console::Status Console::WriteLine(const CHAR16* text)
	{
		const Status status = Write(text);
		return status == Status::Success ? WriteUtf16(u"\n", 1) : status;
	}

	Console::Status Console::WriteLine(CHAR8 character)
	{
		const Status status = Write(character);
		return status == Status::Success ? WriteUtf8("\n", 1) : status;
	}

	Console::Status Console::WriteLine(CHAR16 character)
	{
		const Status status = Write(character);
		return status == Status::Success ? WriteUtf16(u"\n", 1) : status;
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

	Console::Status Console::SetCursorPosition(Common::Numerics::Vect2D<UINT32> position)
	{
		return SetCursorPosition(position.X, position.Y);
	}

	Common::Numerics::Vect2D<UINT32> Console::GetCursorPosition() const
	{
		if (!IsInitialized() || GetCellWidth() == 0 || GetCellHeight() == 0)
			return Common::Numerics::Vect2D<UINT32>();
		return Common::Numerics::Vect2D<UINT32>(static_cast<UINT32>(_cursorX / GetCellWidth()), static_cast<UINT32>(_cursorY / GetCellHeight()));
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

	BOOLEAN Console::IsInitialized() const
	{
		return _renderContext != nullptr && _renderContext->IsInitialized() &&
			GetCellWidth() != 0 && GetCellHeight() != 0;
	}

	UINTN Console::GetCellWidth() const
	{
		return _cellWidth;
	}

	UINTN Console::GetCellHeight() const
	{
		return _cellHeight;
	}

	void Console::WriteCodePoint(UINT32 codePoint)
	{
		if (!IsInitialized())
			return;
		const UINTN width = static_cast<UINTN>(_renderContext->GetWidth());
		const UINTN height = static_cast<UINTN>(_renderContext->GetHeight());
		const UINTN cellWidth = GetCellWidth();
		const UINTN lineHeight = GetCellHeight();
		if (codePoint == '\r')
		{
			_cursorX = 0;
			return;
		}
		if (codePoint == '\n')
		{
			AdvanceLine();
			return;
		}
		if (codePoint == '\t')
		{
			const UINTN cell = _cursorX / cellWidth;
			const UINTN nextTab = ((cell / 4) + 1) * 4;
			while (_cursorX / cellWidth < nextTab)
				WriteCodePoint(' ');
			return;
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
}
