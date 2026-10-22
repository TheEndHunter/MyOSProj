#pragma once

#include <TypeDefs.h>
#include <Graphics/Colour.h>
#include <Graphics/MonitorContext.h>
#include <FileTypes/PCSF/PCSF1.h>
#include <FileTypes/PCSF/PCSF2.h>
#include <System/Graphics/KernelGraphics.h>
#include <System/Boot/BootInformation.h>

namespace Common::Graphics
{
	class RenderContext
	{
	public:
		RenderContext();
		static RenderContext* Initialize(
			const Common::System::Boot::BootInformation* bootInformation,
			Colour text = Colours::White, Colour background = Colours::Black,
			Colour foreground1 = Colours::WhiteSmoke, Colour foreground2 = Colours::AliceBlue);

		Colour GetBackgroundColour() const;
		Colour GetForeground1Colour() const;
		Colour GetForeground2Colour() const;
		Colour GetTextColour() const;
		MonitorContext* GetMonitorContext();
		UINT64 GetWidth() const;
		UINT64 GetHeight() const;
		UINT64 GetFontWidth() const;
		UINT64 GetFontHeight() const;
		BOOLEAN HasPCSF1Font() const;
		BOOLEAN HasBootPCSF1Font() const;
		BOOLEAN HasPCSF2Font() const;
		BOOLEAN IsInitialized() const;
		void Terminate();

		void ClearScreen(BOOLEAN resetColours = FALSE);
		void ClearScreen(Colour colour);
		void ClearScreen(const Colour* colour);
		void ClearScreen(UINT32 colour);
		void ClearScreen(UINT8 r, UINT8 g, UINT8 b, UINT8 a = 0xFFu);

		void DrawCircle(UINT64 x, UINT64 y, UINT64 radius, UINT64 thickness);
		void DrawCircle(UINT64 x, UINT64 y, UINT64 radius, UINT64 thickness, Colour colour);
		void DrawCircle(UINT64 x, UINT64 y, UINT64 radius, UINT64 thickness, const Colour* colour);
		void DrawCircle(UINT64 x, UINT64 y, UINT64 radius, UINT64 thickness, UINT32 colour);
		void DrawCircle(UINT64 x, UINT64 y, UINT64 radius, UINT64 thickness, UINT8 r, UINT8 g, UINT8 b, UINT8 a = 0xFFu);
		void DrawFilledCircle(UINT64 x, UINT64 y, UINT64 radius);
		void DrawFilledCircle(UINT64 x, UINT64 y, UINT64 radius, Colour colour);
		void DrawFilledCircle(UINT64 x, UINT64 y, UINT64 radius, const Colour* colour);
		void DrawFilledCircle(UINT64 x, UINT64 y, UINT64 radius, UINT32 colour);
		void DrawFilledCircle(UINT64 x, UINT64 y, UINT64 radius, UINT8 r, UINT8 g, UINT8 b, UINT8 a = 0xFFu);

		void DrawFilledRectangle(UINT64 x, UINT64 y, UINT64 width, UINT64 height, UINT64 thickness);
		void DrawFilledRectangle(UINT64 x, UINT64 y, UINT64 width, UINT64 height, UINT64 thickness, Colour inner, Colour border);
		void DrawFilledRectangle(UINT64 x, UINT64 y, UINT64 width, UINT64 height, UINT64 thickness, const Colour* inner, const Colour* border);
		void DrawFilledRectangle(UINT64 x, UINT64 y, UINT64 width, UINT64 height, UINT64 thickness, UINT32 inner, UINT32 border);
		void DrawFilledRectangle(UINT64 x, UINT64 y, UINT64 width, UINT64 height, UINT64 thickness,
			UINT8 innerR, UINT8 innerG, UINT8 innerB, UINT8 innerA, UINT8 borderR, UINT8 borderG, UINT8 borderB, UINT8 borderA);

		void DrawLine(UINT64 startX, UINT64 startY, UINT64 endX, UINT64 endY, UINT64 thickness);
		void DrawLine(UINT64 startX, UINT64 startY, UINT64 endX, UINT64 endY, UINT64 thickness, Colour colour);
		void DrawLine(UINT64 startX, UINT64 startY, UINT64 endX, UINT64 endY, UINT64 thickness, const Colour* colour);
		void DrawLine(UINT64 startX, UINT64 y, UINT64 endX, UINT64 endY, UINT64 thickness, UINT32 colour);
		void DrawLine(UINT64 startX, UINT64 startY, UINT64 endX, UINT64 endY, UINT64 thickness, UINT8 r, UINT8 g, UINT8 b, UINT8 a = 0xFFu);

		void DrawRectangle(UINT64 x, UINT64 y, UINT64 width, UINT64 height);
		void DrawRectangle(UINT64 x, UINT64 y, UINT64 width, UINT64 height, Colour colour);
		void DrawRectangle(UINT64 x, UINT64 y, UINT64 width, UINT64 height, const Colour* colour);
		void DrawRectangle(UINT64 x, UINT64 y, UINT64 width, UINT64 height, UINT32 colour);
		void DrawRectangle(UINT64 x, UINT64 y, UINT64 width, UINT64 height, UINT8 r, UINT8 g, UINT8 b, UINT8 a = 0xFFu);

		void ResetBackgroundColour();
		void ResetForeground1Colour();
		void ResetForeground2Colour();
		void ResetTextColour();
		void ResetToDefaultColours();
		void SetBackgroundColour(Colour colour);
		void SetBackgroundColour(const Colour* colour);
		void SetBackgroundColour(UINT32 colour);
		void SetBackgroundColour(UINT8 r, UINT8 g, UINT8 b, UINT8 a = 0xFFu);
		void SetForeground1Colour(Colour colour);
		void SetForeground1Colour(const Colour* colour);
		void SetForeground1Colour(UINT32 colour);
		void SetForeground1Colour(UINT8 r, UINT8 g, UINT8 b, UINT8 a = 0xFFu);
		void SetForeground2Colour(Colour colour);
		void SetForeground2Colour(const Colour* colour);
		void SetForeground2Colour(UINT32 colour);
		void SetForeground2Colour(UINT8 r, UINT8 g, UINT8 b, UINT8 a = 0xFFu);
		void SetTextColour(Colour colour);
		void SetTextColour(const Colour* colour);
		void SetTextColour(UINT32 colour);
		void SetTextColour(UINT8 r, UINT8 g, UINT8 b, UINT8 a = 0xFFu);

		void SetPixelBackgroundColour(UINT64 x, UINT64 y);
		void SetPixelBackgroundColour(UINT64 x, UINT64 y, Colour colour);
		void SetPixelBackgroundColour(UINT64 x, UINT64 y, const Colour* colour);
		void SetPixelBackgroundColour(UINT64 x, UINT64 y, UINT32 colour);
		void SetPixelBackgroundColour(UINT64 x, UINT64 y, UINT8 r, UINT8 g, UINT8 b, UINT8 a = 0xFFu);
		void SetPixelForeground1Colour(UINT64 x, UINT64 y);
		void SetPixelForeground1Colour(UINT64 x, UINT64 y, Colour colour);
		void SetPixelForeground1Colour(UINT64 x, UINT64 y, const Colour* colour);
		void SetPixelForeground1Colour(UINT64 x, UINT64 y, UINT32 colour);
		void SetPixelForeground1Colour(UINT64 x, UINT64 y, UINT8 r, UINT8 g, UINT8 b, UINT8 a = 0xFFu);
		void SetPixelForeground2Colour(UINT64 x, UINT64 y);
		void SetPixelForeground2Colour(UINT64 x, UINT64 y, Colour colour);
		void SetPixelForeground2Colour(UINT64 x, UINT64 y, const Colour* colour);
		void SetPixelForeground2Colour(UINT64 x, UINT64 y, UINT32 colour);
		void SetPixelForeground2Colour(UINT64 x, UINT64 y, UINT8 r, UINT8 g, UINT8 b, UINT8 a = 0xFFu);
		void SetPixelTextColour(UINT64 x, UINT64 y);
		void SetPixelTextColour(UINT64 x, UINT64 y, Colour colour);
		void SetPixelTextColour(UINT64 x, UINT64 y, const Colour* colour);
		void SetPixelTextColour(UINT64 x, UINT64 y, UINT32 colour);
		void SetPixelTextColour(UINT64 x, UINT64 y, UINT8 r, UINT8 g, UINT8 b, UINT8 a = 0xFFu);

		void SetPixelRowBackgroundColour(UINT64 x, UINT64 y, UINT64 length);
		void SetPixelRowBackgroundColour(UINT64 x, UINT64 y, UINT64 length, Colour colour);
		void SetPixelRowBackgroundColour(UINT64 x, UINT64 y, UINT64 length, const Colour* colour);
		void SetPixelRowBackgroundColour(UINT64 x, UINT64 y, UINT64 length, UINT32 colour);
		void SetPixelRowBackgroundColour(UINT64 x, UINT64 y, UINT64 length, UINT8 r, UINT8 g, UINT8 b, UINT8 a = 0xFFu);
		void SetPixelRowForeground1Colour(UINT64 x, UINT64 y, UINT64 length);
		void SetPixelRowForeground1Colour(UINT64 x, UINT64 y, UINT64 length, Colour colour);
		void SetPixelRowForeground1Colour(UINT64 x, UINT64 y, UINT64 length, const Colour* colour);
		void SetPixelRowForeground1Colour(UINT64 x, UINT64 y, UINT64 length, UINT32 colour);
		void SetPixelRowForeground1Colour(UINT64 x, UINT64 y, UINT64 length, UINT8 r, UINT8 g, UINT8 b, UINT8 a = 0xFFu);
		void SetPixelRowForeground2Colour(UINT64 x, UINT64 y, UINT64 length);
		void SetPixelRowForeground2Colour(UINT64 x, UINT64 y, UINT64 length, Colour colour);
		void SetPixelRowForeground2Colour(UINT64 x, UINT64 y, UINT64 length, const Colour* colour);
		void SetPixelRowForeground2Colour(UINT64 x, UINT64 y, UINT64 length, UINT32 colour);
		void SetPixelRowForeground2Colour(UINT64 x, UINT64 y, UINT64 length, UINT8 r, UINT8 g, UINT8 b, UINT8 a = 0xFFu);
		void SetPixelRowTextColour(UINT64 x, UINT64 y, UINT64 length);
		void SetPixelRowTextColour(UINT64 x, UINT64 y, UINT64 length, Colour colour);
		void SetPixelRowTextColour(UINT64 x, UINT64 y, UINT64 length, const Colour* colour);
		void SetPixelRowTextColour(UINT64 x, UINT64 y, UINT64 length, UINT32 colour);
		void SetPixelRowTextColour(UINT64 x, UINT64 y, UINT64 length, UINT8 r, UINT8 g, UINT8 b, UINT8 a = 0xFFu);

		void SetPCSF1Font(Common::Graphics::Font::PCSF::PCSF1* font);
		void SetPCSF2Font(Common::Graphics::Font::PCSF::PCSF2* font);
		void SetFonts(Common::Graphics::Font::PCSF::PCSF1* pcsf1, Common::Graphics::Font::PCSF::PCSF2* pcsf2);
		void DrawPSF1CodePoint(UINT64 x, UINT64 y, UINT32 codePoint);
		void DrawPSF1CodePoint(UINT64 x, UINT64 y, UINT32 codePoint, Colour colour);
		void DrawPSF1Char(UINT64 x, UINT64 y, CHAR16 c);
		void DrawPSF1Char(UINT64 x, UINT64 y, CHAR16 c, Colour colour);
		void DrawPSF1Char(UINT64 x, UINT64 y, CHAR16 c, const Colour* colour);
		void DrawPSF1Char(UINT64 x, UINT64 y, CHAR16 c, UINT32 colour);
		void DrawPSF1Char(UINT64 x, UINT64 y, CHAR16 c, UINT8 r, UINT8 g, UINT8 b, UINT8 a = 0xFFu);
		void DrawPSF1Char(UINT64 x, UINT64 y, CHAR8 c);
		void DrawPSF1Char(UINT64 x, UINT64 y, CHAR8 c, Colour colour);
		void DrawPSF1Char(UINT64 x, UINT64 y, CHAR8 c, const Colour* colour);
		void DrawPSF1Char(UINT64 x, UINT64 y, CHAR8 c, UINT32 colour);
		void DrawPSF1Char(UINT64 x, UINT64 y, CHAR8 c, UINT8 r, UINT8 g, UINT8 b, UINT8 a = 0xFFu);
		void DrawPCSF1Char(UINT64 x, UINT64 y, CHAR16 c) { DrawPSF1Char(x, y, c); }
		void DrawPCSF1Char(UINT64 x, UINT64 y, CHAR16 c, Colour colour) { DrawPSF1Char(x, y, c, colour); }
		void DrawPCSF1Char(UINT64 x, UINT64 y, CHAR16 c, const Colour* colour) { DrawPSF1Char(x, y, c, colour); }
		void DrawPCSF1Char(UINT64 x, UINT64 y, CHAR16 c, UINT32 colour) { DrawPSF1Char(x, y, c, colour); }
		void DrawPCSF1Char(UINT64 x, UINT64 y, CHAR16 c, UINT8 r, UINT8 g, UINT8 b, UINT8 a = 0xFFu) { DrawPSF1Char(x, y, c, r, g, b, a); }
		void DrawPCSF1Char(UINT64 x, UINT64 y, CHAR8 c) { DrawPSF1Char(x, y, c); }
		void DrawPCSF1Char(UINT64 x, UINT64 y, CHAR8 c, Colour colour) { DrawPSF1Char(x, y, c, colour); }
		void DrawPCSF1Char(UINT64 x, UINT64 y, CHAR8 c, const Colour* colour) { DrawPSF1Char(x, y, c, colour); }
		void DrawPCSF1Char(UINT64 x, UINT64 y, CHAR8 c, UINT32 colour) { DrawPSF1Char(x, y, c, colour); }
		void DrawPCSF1Char(UINT64 x, UINT64 y, CHAR8 c, UINT8 r, UINT8 g, UINT8 b, UINT8 a = 0xFFu) { DrawPSF1Char(x, y, c, r, g, b, a); }
		void DrawPCSF2Char(UINT64 x, UINT64 y, CHAR16 c);
		void DrawPCSF2Char(UINT64 x, UINT64 y, CHAR16 c, Colour colour);
		void DrawPCSF2Char(UINT64 x, UINT64 y, CHAR16 c, const Colour* colour);
		void DrawPCSF2Char(UINT64 x, UINT64 y, CHAR16 c, UINT32 colour);
		void DrawPCSF2Char(UINT64 x, UINT64 y, CHAR16 c, UINT8 r, UINT8 g, UINT8 b, UINT8 a = 0xFFu);
		void DrawPCSF2Char(UINT64 x, UINT64 y, CHAR8 c);
		void DrawPCSF2Char(UINT64 x, UINT64 y, CHAR8 c, Colour colour);
		void DrawPCSF2Char(UINT64 x, UINT64 y, CHAR8 c, const Colour* colour);
		void DrawPCSF2Char(UINT64 x, UINT64 y, CHAR8 c, UINT32 colour);
		void DrawPCSF2Char(UINT64 x, UINT64 y, CHAR8 c, UINT8 r, UINT8 g, UINT8 b, UINT8 a = 0xFFu);

	private:
		UINT32 EncodeColour(Colour colour) const;
		void PaintPixel(UINT64 x, UINT64 y, Colour colour);
		void PaintRow(UINT64 x, UINT64 y, UINT64 length, Colour colour);
		void DrawPSF2CodePoint(UINT64 x, UINT64 y, UINT32 codePoint, Colour colour);

		Kernel::Graphics::Framebuffer _framebuffer;
		Common::Graphics::Font::PCSF::PCSF1 _bootFont;
		MonitorContext _monitor;
		Common::Graphics::Font::PCSF::PCSF1* _pcsf1Font;
		Common::Graphics::Font::PCSF::PCSF2* _pcsf2Font;
		Colour _backgroundColour;
		Colour _defaultBackgroundColour;
		Colour _foreground1Colour;
		Colour _defaultForeground1Colour;
		Colour _foreground2Colour;
		Colour _defaultForeground2Colour;
		Colour _textColour;
		Colour _defaultTextColour;
		BOOLEAN _initialized;
	};
}
