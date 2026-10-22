#pragma once

#include <TypeDefs.h>
#include <Graphics/Colour.h>
#include <Numerics/Vectors.h>

namespace Common::Graphics
{
	class RenderContext;
	namespace Font::PCSF
	{
		struct PCSF1;
		struct PCSF2;
	}
}

namespace Common::System
{
	enum class ConsoleColour : UINT8
	{
		Black = 0,
		Blue = 1,
		Green = 2,
		Cyan = 3,
		Red = 4,
		Magenta = 5,
		Brown = 6,
		LightGray = 7,
		DarkGray = 8,
		LightBlue = 9,
		LightGreen = 10,
		LightCyan = 11,
		LightRed = 12,
		LightMagenta = 13,
		LightBrown = 14,
		White = 15
	};

	Graphics::Colour GetColour(ConsoleColour colour);

	class Console
	{
	public:
		enum class Status : UINT8
		{
			Success,
			InvalidParameters,
			NotInitialized,
			Unsupported
		};

		Console();
		Status Initialize(Common::Graphics::RenderContext* context, ConsoleColour background, ConsoleColour foreground,
			Common::Graphics::Font::PCSF::PCSF1* pcsf1 = nullptr, Common::Graphics::Font::PCSF::PCSF2* pcsf2 = nullptr);
		// Length is measured in bytes for UTF-8, UTF-16 code units, and UTF-32 code points.
		Status WriteUtf8(const CHAR8* text, UINTN length);
		Status WriteUtf16(const CHAR16* text, UINTN length);
		Status WriteUtf32(const UINT32* text, UINTN length);
		Status Write(const CHAR8* text);
		Status Write(const CHAR16* text);
		Status Write(CHAR8 character);
		Status Write(CHAR16 character);
		Status WriteLine(const CHAR8* text);
		Status WriteLine(const CHAR16* text);
		Status WriteLine(CHAR8 character);
		Status WriteLine(CHAR16 character);
		Status SetConsoleColours(ConsoleColour background, ConsoleColour foreground);
		Status SetConsoleBackground(ConsoleColour background);
		Status SetConsoleForeground(ConsoleColour foreground);
		Status ResetConsoleColour();
		Status ClearScreen();
		Status ClearScreen(ConsoleColour background);
		Status ClearScreen(ConsoleColour background, ConsoleColour foreground);
		Status SetCursorPosition(UINT32 x, UINT32 y);
		Status SetCursorPosition(Common::Numerics::Vect2D<UINT32> position);
		Status UsePCSF1();
		Status UsePCSF2();
		Common::Numerics::Vect2D<UINT32> GetCursorPosition() const;
		UINT64 GetScreenCharWidth() const;
		UINT64 GetScreenCharHeight() const;

	private:
		BOOLEAN IsInitialized() const;
		UINTN GetCellWidth() const;
		UINTN GetCellHeight() const;
		void WriteCodePoint(UINT32 codePoint);
		void AdvanceLine();

		Common::Graphics::RenderContext* _renderContext;
		Common::Graphics::Font::PCSF::PCSF1* _pcsf1Font;
		Common::Graphics::Font::PCSF::PCSF2* _pcsf2Font;
		UINTN _cursorX;
		UINTN _cursorY;
		UINTN _cellWidth;
		UINTN _cellHeight;
		UINT32 _foreground;
		UINT32 _background;
		UINT32 _defaultForeground;
		UINT32 _defaultBackground;
		BOOLEAN _usePCSF1;
		BOOLEAN _usePCSF2;
	};
}