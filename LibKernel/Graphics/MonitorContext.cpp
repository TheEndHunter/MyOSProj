#include <Graphics/MonitorContext.h>
#include <System/Boot/BootInformation.h>

namespace
{
	void ResetMonitorMode(Kernel::Graphics::MonitorMode& mode)
	{
		mode.Version = 0;
		mode.HorizontalResolution = 0;
		mode.VerticalResolution = 0;
		mode.Format = Kernel::Graphics::PixelFormat::RedGreenBlueReserved8BitPerColor;
		mode.BitMask.RedMask = 0;
		mode.BitMask.GreenMask = 0;
		mode.BitMask.BlueMask = 0;
		mode.BitMask.AlphaMask = 0;
		mode.PixelsPerScanLine = 0;
		mode.FrameBufferSize = 0;
		mode.FrameBufferBase = nullptr;
	}
}

namespace Kernel::Graphics
{
	MonitorContext::MonitorContext() : _mode(), _initialized(FALSE)
	{
	}

	MonitorContext::MonitorContext(const Kernel::System::Boot::BootInformation* bootInformation) : MonitorContext()
	{
		Initialize(bootInformation);
	}

	BOOLEAN MonitorContext::Initialize(const Kernel::System::Boot::BootInformation* bootInformation)
	{
		ResetMonitorMode(_mode);
		_initialized = FALSE;
		if (!MyOS::BootProtocol::IsValidHeader(bootInformation))
			return FALSE;

		const auto& framebuffer = bootInformation->Framebuffer;
		const UINTN maximumAddress = static_cast<UINTN>(-1);
		if (framebuffer.BaseAddress == 0 || framebuffer.BaseAddress > maximumAddress ||
			framebuffer.Width == 0 || framebuffer.Height == 0 ||
			framebuffer.PixelsPerScanLine < framebuffer.Width || framebuffer.Size == 0 ||
			framebuffer.PixelsPerScanLine > maximumAddress / framebuffer.Height ||
			static_cast<UINTN>(framebuffer.PixelsPerScanLine) * framebuffer.Height > framebuffer.Size / sizeof(UINT32) ||
			framebuffer.Size > maximumAddress - static_cast<UINTN>(framebuffer.BaseAddress) ||
			framebuffer.PixelFormat >= static_cast<UINT32>(PixelFormat::FormatMax))
			return FALSE;

		_mode.HorizontalResolution = framebuffer.Width;
		_mode.VerticalResolution = framebuffer.Height;
		_mode.Format = static_cast<PixelFormat>(framebuffer.PixelFormat);
		_mode.BitMask.RedMask = framebuffer.RedMask;
		_mode.BitMask.GreenMask = framebuffer.GreenMask;
		_mode.BitMask.BlueMask = framebuffer.BlueMask;
		_mode.BitMask.AlphaMask = framebuffer.ReservedMask;
		_mode.PixelsPerScanLine = framebuffer.PixelsPerScanLine;
		_mode.FrameBufferSize = static_cast<UINTN>(framebuffer.Size);
		_mode.FrameBufferBase = reinterpret_cast<VOID_PTR>(static_cast<UINTN>(framebuffer.BaseAddress));
		_initialized = TRUE;
		return TRUE;
	}

	BOOLEAN MonitorContext::IsInitialized() const { return _initialized; }
	BOOLEAN MonitorContext::SetMode(UINT32 modeNumber) { return _initialized && modeNumber == 0; }
	MonitorMode* MonitorContext::GetCurrentMode() { return _initialized ? &_mode : nullptr; }
	MonitorMode* MonitorContext::GetMode(UINT32 modeNumber) { return _initialized && modeNumber == 0 ? &_mode : nullptr; }
	UINT32 MonitorContext::GetMaxMode() const { return _initialized ? 1u : 0u; }
	UINTN MonitorContext::GetFrameBufferSize() const { return _initialized ? _mode.FrameBufferSize : 0; }
	UINT32 MonitorContext::GetHorizontalResolution() const { return _initialized ? _mode.HorizontalResolution : 0; }
	UINT32 MonitorContext::GetVerticalResolution() const { return _initialized ? _mode.VerticalResolution : 0; }
	UINT32 MonitorContext::GetPixelsPerScanLine() const { return _initialized ? _mode.PixelsPerScanLine : 0; }
	VOID_PTR MonitorContext::GetFrameBuffer() const { return _initialized ? _mode.FrameBufferBase : nullptr; }
	PixelFormat MonitorContext::GetPixelFormat() const { return _mode.Format; }
	PixelBitMask MonitorContext::GetPixelBitMask() const { return _mode.BitMask; }
	void MonitorContext::Terminate()
	{
		ResetMonitorMode(_mode);
		_initialized = FALSE;
	}
}
