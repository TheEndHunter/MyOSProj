#include <Graphics/RenderContext.h>
#include <Graphics/Font/FontManager.h>
#include <System/MemoryManagement/Allocator.h>

namespace
{
	UINT32 EncodeChannel(UINT8 channel, UINT32 mask)
	{
		if (mask == 0)
			return 0;
		UINT32 shift = 0;
		while (((mask >> shift) & 1u) == 0)
			++shift;
		const UINT32 maximum = mask >> shift;
		const UINT32 value = (static_cast<UINT32>(channel) * maximum + 127u) / 255u;
		return (value << shift) & mask;
	}

	UINT64 IntegerSquareRoot(UINT64 value)
	{
		UINT64 low = 0;
		UINT64 high = value < 0xFFFFFFFFULL ? value : 0xFFFFFFFFULL;
		while (low < high)
		{
			const UINT64 middle = low + ((high - low + 1) / 2);
			if (middle == 0 || middle <= value / middle)
				low = middle;
			else
				high = middle - 1;
		}
		return low;
	}
}

namespace Kernel::Graphics
{
	RenderContext::RenderContext()
		: _framebuffer(), _bootFont(), _monitor(), _pcsf1Font(nullptr), _pcsf2Font(nullptr),
		  _backgroundColour(Colours::Black), _defaultBackgroundColour(Colours::Black),
		  _foreground1Colour(Colours::WhiteSmoke), _defaultForeground1Colour(Colours::WhiteSmoke),
		  _foreground2Colour(Colours::AliceBlue), _defaultForeground2Colour(Colours::AliceBlue),
		  _textColour(Colours::White), _defaultTextColour(Colours::White), _initialized(FALSE)
	{
	}

	RenderContext* RenderContext::Initialize(const Kernel::System::Boot::BootInformation* bootInformation,
		Colour text, Colour background, Colour foreground1, Colour foreground2)
	{
		Kernel::System::MemoryManagement::Allocator* allocator = Kernel::System::MemoryManagement::Allocator::GetInstance();
		if (bootInformation == nullptr || allocator == nullptr || !allocator->IsInitalized())
			return nullptr;

		RenderContext* context = new RenderContext();
		if (context == nullptr)
			return nullptr;
		if (!context->_framebuffer.Initialize(bootInformation))
		{
			delete context;
			return nullptr;
		}

		context->_monitor = MonitorContext(bootInformation);
		if (!context->_monitor.IsInitialized())
		{
			delete context;
			return nullptr;
		}
		context->_textColour = context->_defaultTextColour = text;
		context->_backgroundColour = context->_defaultBackgroundColour = background;
		context->_foreground1Colour = context->_defaultForeground1Colour = foreground1;
		context->_foreground2Colour = context->_defaultForeground2Colour = foreground2;
		context->_initialized = TRUE;
		if (Font::FontManager::LoadPSF1Font(bootInformation, &context->_bootFont))
			context->_pcsf1Font = &context->_bootFont;
		return context;
	}

	UINT32 RenderContext::EncodeColour(Colour colour) const
	{
		return EncodeChannel(colour.Red, _framebuffer.GetRedMask()) |
			EncodeChannel(colour.Green, _framebuffer.GetGreenMask()) |
			EncodeChannel(colour.Blue, _framebuffer.GetBlueMask());
	}

	Colour RenderContext::GetBackgroundColour() const { return _backgroundColour; }
	Colour RenderContext::GetForeground1Colour() const { return _foreground1Colour; }
	Colour RenderContext::GetForeground2Colour() const { return _foreground2Colour; }
	Colour RenderContext::GetTextColour() const { return _textColour; }
	MonitorContext* RenderContext::GetMonitorContext() { return &_monitor; }
	UINT64 RenderContext::GetWidth() const { return _initialized ? _framebuffer.GetWidth() : 0; }
	UINT64 RenderContext::GetHeight() const { return _initialized ? _framebuffer.GetHeight() : 0; }
	UINT64 RenderContext::GetFontWidth() const
	{
		if (!_initialized)
			return 0;
		if (_pcsf1Font != nullptr && _pcsf1Font->IsValid())
			return 8;
		if (_pcsf2Font != nullptr && _pcsf2Font->IsValid())
			return _pcsf2Font->Header.Width;
		return 0;
	}
	UINT64 RenderContext::GetFontHeight() const
	{
		if (!_initialized)
			return 0;
		if (_pcsf1Font != nullptr && _pcsf1Font->IsValid())
			return _pcsf1Font->Header.CharSize;
		if (_pcsf2Font != nullptr && _pcsf2Font->IsValid())
			return _pcsf2Font->Header.Height;
		return 0;
	}
	BOOLEAN RenderContext::HasPCSF1Font() const
	{
		return _initialized && _pcsf1Font != nullptr && _pcsf1Font->IsValid();
	}
	BOOLEAN RenderContext::HasBootPCSF1Font() const { return _initialized && _bootFont.IsValid(); }
	BOOLEAN RenderContext::HasPCSF2Font() const
	{
		return _initialized && _pcsf2Font != nullptr && _pcsf2Font->IsValid();
	}
	BOOLEAN RenderContext::IsInitialized() const { return _initialized; }

	void RenderContext::Terminate()
	{
		_bootFont.Release();
		_pcsf1Font = nullptr;
		_pcsf2Font = nullptr;
		_initialized = FALSE;
		_monitor.Terminate();
	}

	void RenderContext::ClearScreen(BOOLEAN resetColours)
	{
		if (!_initialized)
			return;
		if (resetColours)
			ResetToDefaultColours();
		_framebuffer.Clear(EncodeColour(_backgroundColour));
	}
	void RenderContext::ClearScreen(Colour colour) { _backgroundColour = colour; ClearScreen(); }
	void RenderContext::ClearScreen(const Colour* colour) { if (colour != nullptr) ClearScreen(*colour); }
	void RenderContext::ClearScreen(UINT32 colour) { ClearScreen(Colour(colour)); }
	void RenderContext::ClearScreen(UINT8 r, UINT8 g, UINT8 b, UINT8 a) { ClearScreen(Colour(r, g, b, a)); }

	void RenderContext::PaintPixel(UINT64 x, UINT64 y, Colour colour)
	{
		if (_initialized && x < _framebuffer.GetWidth() && y < _framebuffer.GetHeight())
			_framebuffer.FillRectangle(static_cast<UINTN>(x), static_cast<UINTN>(y), 1, 1, EncodeColour(colour));
	}
	void RenderContext::PaintRow(UINT64 x, UINT64 y, UINT64 length, Colour colour)
	{
		if (_initialized && x < _framebuffer.GetWidth() && y < _framebuffer.GetHeight())
			_framebuffer.FillRectangle(static_cast<UINTN>(x), static_cast<UINTN>(y), static_cast<UINTN>(length), 1, EncodeColour(colour));
	}

	void RenderContext::DrawRectangle(UINT64 x, UINT64 y, UINT64 width, UINT64 height)
	{
		if (_initialized)
			_framebuffer.FillRectangle(static_cast<UINTN>(x), static_cast<UINTN>(y), static_cast<UINTN>(width), static_cast<UINTN>(height), EncodeColour(_backgroundColour));
	}
	void RenderContext::DrawRectangle(UINT64 x, UINT64 y, UINT64 width, UINT64 height, Colour colour) { _backgroundColour = colour; DrawRectangle(x, y, width, height); }
	void RenderContext::DrawRectangle(UINT64 x, UINT64 y, UINT64 width, UINT64 height, const Colour* colour) { if (colour != nullptr) DrawRectangle(x, y, width, height, *colour); }
	void RenderContext::DrawRectangle(UINT64 x, UINT64 y, UINT64 width, UINT64 height, UINT32 colour) { DrawRectangle(x, y, width, height, Colour(colour)); }
	void RenderContext::DrawRectangle(UINT64 x, UINT64 y, UINT64 width, UINT64 height, UINT8 r, UINT8 g, UINT8 b, UINT8 a) { DrawRectangle(x, y, width, height, Colour(r, g, b, a)); }

	void RenderContext::DrawFilledRectangle(UINT64 x, UINT64 y, UINT64 width, UINT64 height, UINT64 thickness)
	{
		if (!_initialized || width == 0 || height == 0)
			return;
		_framebuffer.FillRectangle(static_cast<UINTN>(x), static_cast<UINTN>(y), static_cast<UINTN>(width), static_cast<UINTN>(height), EncodeColour(_foreground2Colour));
		if (thickness > width / 2 || thickness > height / 2)
			return;
		_framebuffer.FillRectangle(static_cast<UINTN>(x + thickness), static_cast<UINTN>(y + thickness),
			static_cast<UINTN>(width - thickness * 2), static_cast<UINTN>(height - thickness * 2), EncodeColour(_foreground1Colour));
	}
	void RenderContext::DrawFilledRectangle(UINT64 x, UINT64 y, UINT64 w, UINT64 h, UINT64 t, Colour inner, Colour border)
	{ _foreground1Colour = inner; _foreground2Colour = border; DrawFilledRectangle(x, y, w, h, t); }
	void RenderContext::DrawFilledRectangle(UINT64 x, UINT64 y, UINT64 w, UINT64 h, UINT64 t, const Colour* inner, const Colour* border)
	{ if (inner != nullptr && border != nullptr) DrawFilledRectangle(x, y, w, h, t, *inner, *border); }
	void RenderContext::DrawFilledRectangle(UINT64 x, UINT64 y, UINT64 w, UINT64 h, UINT64 t, UINT32 inner, UINT32 border)
	{ DrawFilledRectangle(x, y, w, h, t, Colour(inner), Colour(border)); }
	void RenderContext::DrawFilledRectangle(UINT64 x, UINT64 y, UINT64 w, UINT64 h, UINT64 t, UINT8 ir, UINT8 ig, UINT8 ib, UINT8 ia, UINT8 br, UINT8 bg, UINT8 bb, UINT8 ba)
	{ DrawFilledRectangle(x, y, w, h, t, Colour(ir, ig, ib, ia), Colour(br, bg, bb, ba)); }

	void RenderContext::DrawFilledCircle(UINT64 x, UINT64 y, UINT64 radius) { DrawFilledCircle(x, y, radius, _foreground1Colour); }
	void RenderContext::DrawFilledCircle(UINT64 x, UINT64 y, UINT64 radius, Colour colour)
	{
		if (!_initialized || x >= _framebuffer.GetWidth() || y >= _framebuffer.GetHeight()) return;
		const UINT64 limit = _framebuffer.GetWidth() > _framebuffer.GetHeight() ? _framebuffer.GetWidth() : _framebuffer.GetHeight();
		if (radius > limit) radius = limit;
		for (INT64 dy = -static_cast<INT64>(radius); dy <= static_cast<INT64>(radius); ++dy)
		{
			const UINT64 absY = static_cast<UINT64>(dy < 0 ? -dy : dy);
			if (dy < 0 && absY > y) continue;
			const UINT64 span = IntegerSquareRoot(radius * radius - absY * absY);
			const UINT64 row = dy < 0 ? y - absY : y + absY;
			if (row >= _framebuffer.GetHeight()) continue;
			const UINT64 left = span > x ? 0 : x - span;
			const UINT64 right = x + span;
			_framebuffer.FillRectangle(static_cast<UINTN>(left), static_cast<UINTN>(row), static_cast<UINTN>(right - left + 1), 1, EncodeColour(colour));
		}
	}
	void RenderContext::DrawFilledCircle(UINT64 x, UINT64 y, UINT64 r, const Colour* c) { if (c != nullptr) DrawFilledCircle(x, y, r, *c); }
	void RenderContext::DrawFilledCircle(UINT64 x, UINT64 y, UINT64 r, UINT32 c) { DrawFilledCircle(x, y, r, Colour(c)); }
	void RenderContext::DrawFilledCircle(UINT64 x, UINT64 y, UINT64 r, UINT8 red, UINT8 green, UINT8 blue, UINT8 alpha) { DrawFilledCircle(x, y, r, Colour(red, green, blue, alpha)); }

	void RenderContext::DrawCircle(UINT64 x, UINT64 y, UINT64 radius, UINT64 thickness) { DrawCircle(x, y, radius, thickness, _foreground1Colour); }
	void RenderContext::DrawCircle(UINT64 x, UINT64 y, UINT64 radius, UINT64 thickness, Colour colour)
	{
		if (!_initialized || x >= _framebuffer.GetWidth() || y >= _framebuffer.GetHeight()) return;
		if (thickness == 0) thickness = 1;
		const UINT64 limit = _framebuffer.GetWidth() > _framebuffer.GetHeight() ? _framebuffer.GetWidth() : _framebuffer.GetHeight();
		if (radius > limit) radius = limit;
		if (radius == 0)
		{
			PaintPixel(x, y, colour);
			return;
		}
		const UINT64 innerRadius = radius > thickness ? radius - thickness : 0;
		const UINT64 innerSquare = innerRadius * innerRadius;
		for (INT64 dy = -static_cast<INT64>(radius); dy <= static_cast<INT64>(radius); ++dy)
		{
			const UINT64 ay = static_cast<UINT64>(dy < 0 ? -dy : dy);
			const UINT64 outer = IntegerSquareRoot(radius * radius - ay * ay);
			const UINT64 row = dy < 0 && static_cast<UINT64>(-dy) > y ? 0 : (dy < 0 ? y - ay : y + ay);
			if (row >= _framebuffer.GetHeight() || (dy < 0 && ay > y)) continue;
			if (ay * ay <= innerSquare)
			{
				const UINT64 inner = IntegerSquareRoot(innerSquare - ay * ay);
				const UINT64 leftEnd = x > outer ? x - outer : 0;
				if (inner < x)
					_framebuffer.FillRectangle(static_cast<UINTN>(leftEnd), static_cast<UINTN>(row), static_cast<UINTN>(x - inner - leftEnd), 1, EncodeColour(colour));
				const UINT64 rightStart = x + inner + 1;
				if (rightStart <= x + outer)
					_framebuffer.FillRectangle(static_cast<UINTN>(rightStart), static_cast<UINTN>(row), static_cast<UINTN>(x + outer - rightStart + 1), 1, EncodeColour(colour));
			}
			else
			{
				const UINT64 left = outer > x ? 0 : x - outer;
				_framebuffer.FillRectangle(static_cast<UINTN>(left), static_cast<UINTN>(row), static_cast<UINTN>(x + outer - left + 1), 1, EncodeColour(colour));
			}
		}
	}
	void RenderContext::DrawCircle(UINT64 x, UINT64 y, UINT64 r, UINT64 t, const Colour* c) { if (c != nullptr) DrawCircle(x, y, r, t, *c); }
	void RenderContext::DrawCircle(UINT64 x, UINT64 y, UINT64 r, UINT64 t, UINT32 c) { DrawCircle(x, y, r, t, Colour(c)); }
	void RenderContext::DrawCircle(UINT64 x, UINT64 y, UINT64 r, UINT64 t, UINT8 red, UINT8 green, UINT8 blue, UINT8 alpha) { DrawCircle(x, y, r, t, Colour(red, green, blue, alpha)); }

	void RenderContext::DrawLine(UINT64 sx, UINT64 sy, UINT64 ex, UINT64 ey, UINT64 thickness) { DrawLine(sx, sy, ex, ey, thickness, _foreground1Colour); }
	void RenderContext::DrawLine(UINT64 sx, UINT64 sy, UINT64 ex, UINT64 ey, UINT64 thickness, Colour colour)
	{
		if (!_initialized || _framebuffer.GetWidth() == 0 || _framebuffer.GetHeight() == 0) return;
		const UINT64 maxX = _framebuffer.GetWidth() - 1;
		const UINT64 maxY = _framebuffer.GetHeight() - 1;
		if (sx > maxX) sx = maxX; if (ex > maxX) ex = maxX;
		if (sy > maxY) sy = maxY; if (ey > maxY) ey = maxY;
		INT64 x = static_cast<INT64>(sx), y = static_cast<INT64>(sy);
		const INT64 targetX = static_cast<INT64>(ex), targetY = static_cast<INT64>(ey);
		const INT64 dx = x < targetX ? targetX - x : x - targetX;
		const INT64 stepX = x < targetX ? 1 : -1;
		const INT64 dy = -(y < targetY ? targetY - y : y - targetY);
		const INT64 stepY = y < targetY ? 1 : -1;
		INT64 error = dx + dy;
		if (thickness == 0) thickness = 1;
		const UINT64 brush = thickness > _framebuffer.GetWidth() || thickness > _framebuffer.GetHeight()
			? (_framebuffer.GetWidth() < _framebuffer.GetHeight() ? _framebuffer.GetWidth() : _framebuffer.GetHeight()) : thickness;
		const UINT64 offset = (brush - 1) / 2;
		for (;;)
		{
			const UINT64 px = static_cast<UINT64>(x), py = static_cast<UINT64>(y);
			const UINT64 left = px > offset ? px - offset : 0;
			const UINT64 top = py > offset ? py - offset : 0;
			_framebuffer.FillRectangle(static_cast<UINTN>(left), static_cast<UINTN>(top), static_cast<UINTN>(brush), static_cast<UINTN>(brush), EncodeColour(colour));
			if (x == targetX && y == targetY) break;
			const INT64 twiceError = error * 2;
			if (twiceError >= dy) { error += dy; x += stepX; }
			if (twiceError <= dx) { error += dx; y += stepY; }
		}
	}
	void RenderContext::DrawLine(UINT64 x1, UINT64 y1, UINT64 x2, UINT64 y2, UINT64 t, const Colour* c) { if (c != nullptr) DrawLine(x1, y1, x2, y2, t, *c); }
	void RenderContext::DrawLine(UINT64 x1, UINT64 y1, UINT64 x2, UINT64 y2, UINT64 t, UINT32 c) { DrawLine(x1, y1, x2, y2, t, Colour(c)); }
	void RenderContext::DrawLine(UINT64 x1, UINT64 y1, UINT64 x2, UINT64 y2, UINT64 t, UINT8 r, UINT8 g, UINT8 b, UINT8 a) { DrawLine(x1, y1, x2, y2, t, Colour(r, g, b, a)); }

	void RenderContext::ResetBackgroundColour() { _backgroundColour = _defaultBackgroundColour; }
	void RenderContext::ResetForeground1Colour() { _foreground1Colour = _defaultForeground1Colour; }
	void RenderContext::ResetForeground2Colour() { _foreground2Colour = _defaultForeground2Colour; }
	void RenderContext::ResetTextColour() { _textColour = _defaultTextColour; }
	void RenderContext::ResetToDefaultColours() { ResetBackgroundColour(); ResetForeground1Colour(); ResetForeground2Colour(); ResetTextColour(); }

#define DEFINE_COLOUR_SETTERS(Name, Member) \
	void RenderContext::Name(Colour colour) { Member = colour; } \
	void RenderContext::Name(const Colour* colour) { if (colour != nullptr) Member = *colour; } \
	void RenderContext::Name(UINT32 colour) { Member = Colour(colour); } \
	void RenderContext::Name(UINT8 r, UINT8 g, UINT8 b, UINT8 a) { Member = Colour(r, g, b, a); }
	DEFINE_COLOUR_SETTERS(SetBackgroundColour, _backgroundColour)
	DEFINE_COLOUR_SETTERS(SetForeground1Colour, _foreground1Colour)
	DEFINE_COLOUR_SETTERS(SetForeground2Colour, _foreground2Colour)
	DEFINE_COLOUR_SETTERS(SetTextColour, _textColour)
#undef DEFINE_COLOUR_SETTERS

#define DEFINE_PIXEL_SETTERS(Name, Member) \
	void RenderContext::Name(UINT64 x, UINT64 y) { PaintPixel(x, y, Member); } \
	void RenderContext::Name(UINT64 x, UINT64 y, Colour colour) { PaintPixel(x, y, colour); } \
	void RenderContext::Name(UINT64 x, UINT64 y, const Colour* colour) { if (colour != nullptr) PaintPixel(x, y, *colour); } \
	void RenderContext::Name(UINT64 x, UINT64 y, UINT32 colour) { PaintPixel(x, y, Colour(colour)); } \
	void RenderContext::Name(UINT64 x, UINT64 y, UINT8 r, UINT8 g, UINT8 b, UINT8 a) { PaintPixel(x, y, Colour(r, g, b, a)); }
	DEFINE_PIXEL_SETTERS(SetPixelBackgroundColour, _backgroundColour)
	DEFINE_PIXEL_SETTERS(SetPixelForeground1Colour, _foreground1Colour)
	DEFINE_PIXEL_SETTERS(SetPixelForeground2Colour, _foreground2Colour)
	DEFINE_PIXEL_SETTERS(SetPixelTextColour, _textColour)
#undef DEFINE_PIXEL_SETTERS

#define DEFINE_ROW_SETTERS(Name, Member) \
	void RenderContext::Name(UINT64 x, UINT64 y, UINT64 length) { PaintRow(x, y, length, Member); } \
	void RenderContext::Name(UINT64 x, UINT64 y, UINT64 length, Colour colour) { PaintRow(x, y, length, colour); } \
	void RenderContext::Name(UINT64 x, UINT64 y, UINT64 length, const Colour* colour) { if (colour != nullptr) PaintRow(x, y, length, *colour); } \
	void RenderContext::Name(UINT64 x, UINT64 y, UINT64 length, UINT32 colour) { PaintRow(x, y, length, Colour(colour)); } \
	void RenderContext::Name(UINT64 x, UINT64 y, UINT64 length, UINT8 r, UINT8 g, UINT8 b, UINT8 a) { PaintRow(x, y, length, Colour(r, g, b, a)); }
	DEFINE_ROW_SETTERS(SetPixelRowBackgroundColour, _backgroundColour)
	DEFINE_ROW_SETTERS(SetPixelRowForeground1Colour, _foreground1Colour)
	DEFINE_ROW_SETTERS(SetPixelRowForeground2Colour, _foreground2Colour)
	DEFINE_ROW_SETTERS(SetPixelRowTextColour, _textColour)
#undef DEFINE_ROW_SETTERS

	void RenderContext::SetPCSF1Font(Kernel::Graphics::Font::PCSF::PCSF1* font)
	{
		_pcsf1Font = font != nullptr ? font : (_bootFont.IsValid() ? &_bootFont : nullptr);
		_pcsf2Font = nullptr;
	}

	void RenderContext::SetPCSF2Font(Kernel::Graphics::Font::PCSF::PCSF2* font)
	{
		_pcsf1Font = nullptr;
		_pcsf2Font = font;
	}

	void RenderContext::SetFonts(Kernel::Graphics::Font::PCSF::PCSF1* pcsf1, Kernel::Graphics::Font::PCSF::PCSF2* pcsf2)
	{
		_pcsf1Font = pcsf1 != nullptr || pcsf2 != nullptr ? pcsf1 : (_bootFont.IsValid() ? &_bootFont : nullptr);
		_pcsf2Font = pcsf2;
	}

	void RenderContext::DrawPSF1CodePoint(UINT64 x, UINT64 y, UINT32 codePoint) { DrawPSF1CodePoint(x, y, codePoint, _textColour); }
	void RenderContext::DrawPSF1CodePoint(UINT64 x, UINT64 y, UINT32 codePoint, Colour colour)
	{
		if (!_initialized || _pcsf1Font == nullptr || !_pcsf1Font->IsValid())
			return;
		if (x >= _framebuffer.GetWidth() || y >= _framebuffer.GetHeight())
			return;
		const UINT8* glyph = _pcsf1Font->GetGlyphForCodePoint(codePoint);
		const UINTN height = _pcsf1Font->Header.CharSize;
		if (glyph == nullptr || height == 0)
			return;
		_framebuffer.FillRectangle(static_cast<UINTN>(x), static_cast<UINTN>(y), 8, height, EncodeColour(_backgroundColour));
		for (UINTN row = 0; row < height; ++row)
			for (UINTN column = 0; column < 8; ++column)
				if ((glyph[row] & (0x80u >> column)) != 0)
					PaintPixel(x + column, y + row, colour);
	}
	void RenderContext::DrawPSF1Char(UINT64 x, UINT64 y, CHAR16 c) { DrawPSF1CodePoint(x, y, static_cast<UINT16>(c)); }
	void RenderContext::DrawPSF1Char(UINT64 x, UINT64 y, CHAR16 c, Colour colour) { DrawPSF1CodePoint(x, y, static_cast<UINT16>(c), colour); }
	void RenderContext::DrawPSF1Char(UINT64 x, UINT64 y, CHAR16 c, const Colour* colour) { if (colour != nullptr) DrawPSF1Char(x, y, c, *colour); }
	void RenderContext::DrawPSF1Char(UINT64 x, UINT64 y, CHAR16 c, UINT32 colour) { DrawPSF1Char(x, y, c, Colour(colour)); }
	void RenderContext::DrawPSF1Char(UINT64 x, UINT64 y, CHAR16 c, UINT8 r, UINT8 g, UINT8 b, UINT8 a) { DrawPSF1Char(x, y, c, Colour(r, g, b, a)); }
	void RenderContext::DrawPSF1Char(UINT64 x, UINT64 y, CHAR8 c) { DrawPSF1CodePoint(x, y, static_cast<UINT8>(c)); }
	void RenderContext::DrawPSF1Char(UINT64 x, UINT64 y, CHAR8 c, Colour colour) { DrawPSF1CodePoint(x, y, static_cast<UINT8>(c), colour); }
	void RenderContext::DrawPSF1Char(UINT64 x, UINT64 y, CHAR8 c, const Colour* colour) { if (colour != nullptr) DrawPSF1Char(x, y, c, *colour); }
	void RenderContext::DrawPSF1Char(UINT64 x, UINT64 y, CHAR8 c, UINT32 colour) { DrawPSF1Char(x, y, c, Colour(colour)); }
	void RenderContext::DrawPSF1Char(UINT64 x, UINT64 y, CHAR8 c, UINT8 r, UINT8 g, UINT8 b, UINT8 a) { DrawPSF1Char(x, y, c, Colour(r, g, b, a)); }

	void RenderContext::DrawPSF2CodePoint(UINT64 x, UINT64 y, UINT32 codePoint, Colour colour)
	{
		if (!_initialized || _pcsf2Font == nullptr || !_pcsf2Font->IsValid() ||
			x >= _framebuffer.GetWidth() || y >= _framebuffer.GetHeight())
			return;
		UINT32 glyphIndex = codePoint < _pcsf2Font->Header.Length ? codePoint : static_cast<UINT32>('?');
		if (glyphIndex >= _pcsf2Font->Header.Length)
			return;
		const UINT8* glyph = _pcsf2Font->GetGlyphData(glyphIndex);
		const UINTN width = _pcsf2Font->Header.Width;
		const UINTN height = _pcsf2Font->Header.Height;
		const UINTN rowBytes = (width + 7) / 8;
		if (glyph == nullptr || width == 0 || height == 0)
			return;
		_framebuffer.FillRectangle(static_cast<UINTN>(x), static_cast<UINTN>(y), width, height, EncodeColour(_backgroundColour));
		for (UINTN row = 0; row < height; ++row)
			for (UINTN column = 0; column < width; ++column)
				if ((glyph[row * rowBytes + column / 8] & (0x80u >> (column % 8))) != 0)
					PaintPixel(x + column, y + row, colour);
	}

	void RenderContext::DrawPCSF2Char(UINT64 x, UINT64 y, CHAR16 c) { DrawPSF2CodePoint(x, y, static_cast<UINT16>(c), _textColour); }
	void RenderContext::DrawPCSF2Char(UINT64 x, UINT64 y, CHAR16 c, Colour colour) { DrawPSF2CodePoint(x, y, static_cast<UINT16>(c), colour); }
	void RenderContext::DrawPCSF2Char(UINT64 x, UINT64 y, CHAR16 c, const Colour* colour) { if (colour != nullptr) DrawPCSF2Char(x, y, c, *colour); }
	void RenderContext::DrawPCSF2Char(UINT64 x, UINT64 y, CHAR16 c, UINT32 colour) { DrawPCSF2Char(x, y, c, Colour(colour)); }
	void RenderContext::DrawPCSF2Char(UINT64 x, UINT64 y, CHAR16 c, UINT8 r, UINT8 g, UINT8 b, UINT8 a) { DrawPCSF2Char(x, y, c, Colour(r, g, b, a)); }
	void RenderContext::DrawPCSF2Char(UINT64 x, UINT64 y, CHAR8 c) { DrawPSF2CodePoint(x, y, static_cast<UINT8>(c), _textColour); }
	void RenderContext::DrawPCSF2Char(UINT64 x, UINT64 y, CHAR8 c, Colour colour) { DrawPSF2CodePoint(x, y, static_cast<UINT8>(c), colour); }
	void RenderContext::DrawPCSF2Char(UINT64 x, UINT64 y, CHAR8 c, const Colour* colour) { if (colour != nullptr) DrawPCSF2Char(x, y, c, *colour); }
	void RenderContext::DrawPCSF2Char(UINT64 x, UINT64 y, CHAR8 c, UINT32 colour) { DrawPCSF2Char(x, y, c, Colour(colour)); }
	void RenderContext::DrawPCSF2Char(UINT64 x, UINT64 y, CHAR8 c, UINT8 r, UINT8 g, UINT8 b, UINT8 a) { DrawPCSF2Char(x, y, c, Colour(r, g, b, a)); }
}
