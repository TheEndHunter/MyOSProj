#pragma once

#include <TypeDefs.h>
#include <Graphics/MonitorMode.h>

namespace Common::System::Boot
{
	struct BootInformation;
}

namespace Common::Graphics
{
	class MonitorContext
	{
	public:
		MonitorContext();
		explicit MonitorContext(const Common::System::Boot::BootInformation* bootInformation);

		BOOLEAN IsInitialized() const;
		BOOLEAN SetMode(UINT32 modeNumber);
		MonitorMode* GetCurrentMode();
		MonitorMode* GetMode(UINT32 modeNumber);
		UINT32 GetMaxMode() const;
		UINTN GetFrameBufferSize() const;
		UINT32 GetHorizontalResolution() const;
		UINT32 GetVerticalResolution() const;
		UINT32 GetPixelsPerScanLine() const;
		VOID_PTR GetFrameBuffer() const;
		PixelFormat GetPixelFormat() const;
		PixelBitMask GetPixelBitMask() const;
		void Terminate();

	private:
		MonitorMode _mode;
		BOOLEAN _initialized;
	};
}
