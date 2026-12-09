#pragma once

#include <System/IO/KernelSerial.h>
#include <TypeDefs.h>
#include <Graphics/Colour.h>
#include <Numerics/Vectors.h>

namespace Kernel::Graphics
{
	class RenderContext;
	namespace Font::PCSF
	{
		struct PCSF1;
		struct PCSF2;
	}
}

namespace Kernel::System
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
			Unsupported,
			OutputFailure
		};

		Console();
		Status Initialize(Kernel::Graphics::RenderContext* context, ConsoleColour background, ConsoleColour foreground,
			Kernel::Graphics::Font::PCSF::PCSF1* pcsf1 = nullptr, Kernel::Graphics::Font::PCSF::PCSF2* pcsf2 = nullptr);

		Status Write(CHAR chr);
		Status Write(CHAR8 u8chr);
		Status Write(CHAR16 u16chr);
		Status Write(CHAR32 u32chr);

		Status Write(const CHAR* message);
		Status Write(const CHAR8* message);
		Status Write(const CHAR16* message);
		Status Write(const CHAR32* message);

		Status Write(const CHAR* message, UINT64 length);
		Status Write(const CHAR8* message, UINT64 length);
		Status Write(const CHAR16* message, UINT64 length);
		Status Write(const CHAR32* message, UINT64 length);

		Status WriteLine(CHAR chr);
		Status WriteLine(CHAR8 u8chr);
		Status WriteLine(CHAR16 u16chr);
		Status WriteLine(CHAR32 u32chr);

		Status WriteLine(const CHAR* message);
		Status WriteLine(const CHAR8* message);
		Status WriteLine(const CHAR16* message);
		Status WriteLine(const CHAR32* message);

		Status WriteLine(const CHAR* message, UINT64 length);
		Status WriteLine(const CHAR8* message, UINT64 length);
		Status WriteLine(const CHAR16* message, UINT64 length);
		Status WriteLine(const CHAR32* message, UINT64 length);

		Status SetConsoleColours(ConsoleColour background, ConsoleColour foreground);
		Status SetConsoleBackground(ConsoleColour background);
		Status SetConsoleForeground(ConsoleColour foreground);
		Status ResetConsoleColour();
		Status ClearScreen();
		Status ClearScreen(ConsoleColour background);
		Status ClearScreen(ConsoleColour background, ConsoleColour foreground);
		Status SetCursorPosition(UINT32 x, UINT32 y);
		Status SetCursorPosition(Kernel::Numerics::Vect2D<UINT32> position);
		Status UsePCSF1();
		Status UsePCSF2();
		Kernel::Numerics::Vect2D<UINT32> GetCursorPosition() const;
		UINT64 GetScreenCharWidth() const;
		UINT64 GetScreenCharHeight() const;

	private:
		BOOLEAN IsInitialized() const;
		BOOLEAN HasOutput() const;
		UINTN GetCellWidth() const;
		UINTN GetCellHeight() const;
		Status WriteCodePoint(CHAR32 codePoint, BOOLEAN writeSerial = TRUE);
		void AdvanceLine();

		Kernel::Graphics::RenderContext* _renderContext;
		Kernel::Graphics::Font::PCSF::PCSF1* _pcsf1Font;
		Kernel::Graphics::Font::PCSF::PCSF2* _pcsf2Font;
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
