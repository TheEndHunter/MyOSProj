#include "MonitorContext.h"
#include <System\MemoryManagement\Allocator.h>

namespace Boot::Graphics
{
	MonitorContext::MonitorContext()
	{
		protocol = nullptr;
		modes = nullptr;
		maxMode = 0;
		currentModeNumber = 0;
		currentMode = nullptr;
	};

	MonitorContext::MonitorContext(Efi::GraphicsOutputProtocol* ptr)
	{
		currentMode = nullptr;
		currentModeNumber = 0;
		modes = nullptr;

		protocol = ptr;
		maxMode = ptr->Mode->MaxMode;

		if (maxMode == 0)
		{
			return;
		}

		currentModeNumber = ptr->Mode->Mode;

		auto allocator = Boot::System::MemoryManagement::Allocator::GetInstance();
		modes = allocator->AllocateZeroedArray<MonitorMode>(maxMode);

		if (modes == nullptr)
		{
			maxMode = 0;
			return;
		}

		// Loop through all modes and query them safely without switching video modes
		for (UINT32 i = 0; i < maxMode; i++)
		{
			UINTN infoSize = 0;
			Efi::GraphicsOutputModeInformation* modeInfo = nullptr;

			// QueryMode fetches the details for mode 'i' instantly
			if (ptr->QueryMode(ptr, i, &infoSize, &modeInfo) == Efi::Status::Success)
			{
				new(&modes[i]) MonitorMode(modeInfo, ptr->Mode->FrameBufferBase);
			}
		}

		currentMode = &modes[currentModeNumber];
	}

	MonitorMode* MonitorContext::GetCurrentMode()
	{
		return currentMode;
	}

	MonitorMode* MonitorContext::GetMode(UINT32 modeNumber)
	{
		return &modes[modeNumber];
	}

	// Inside SetMode:
	BOOLEAN MonitorContext::SetMode(UINT32 modeNumber)
	{
		Efi::Status s = protocol->SetMode(protocol, modeNumber);

		if (s != Efi::Status::Success)
		{
			return FALSE;
		}
		currentModeNumber = modeNumber;
		currentMode = &modes[modeNumber];
		currentMode->FrameBufferBase = protocol->Mode->FrameBufferBase;
		currentMode->FrameBufferSize = protocol->Mode->FrameBufferSize;

		return TRUE;
	}

	UINT32 MonitorContext::GetMaxMode()
	{
		return maxMode;
	}

	UINTN MonitorContext::GetFrameBufferSize() 
	{
		return currentMode->FrameBufferSize;
	}

	UINT32 MonitorContext::GetHorizontalResolution()
	{
		return currentMode->HorizontalResolution;
	}

	UINT32 MonitorContext::GetVerticalResolution()
	{
		return currentMode->VerticalResolution;
	}

	UINT32 MonitorContext::GetPixelsPerScanLine()
	{
		return currentMode->PixelsPerScanLine;
	}

	VOID_PTR MonitorContext::GetFrameBuffer()
	{
		return currentMode->FrameBufferBase;
	}

	PixelFormat MonitorContext::GetPixelFormat()
	{
		return currentMode->Format;
	}

	PixelBitMask MonitorContext::GetPixelBitMask()
	{
		return currentMode->BitMask;
	}


	void MonitorContext::Terminate()
	{
		delete[] modes;
	}
}
