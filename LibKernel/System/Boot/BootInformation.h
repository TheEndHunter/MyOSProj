#pragma once

#include <TypeDefs.h>

namespace Common::System::Boot
{
	// Shared data contract; firmware services and protocol pointers are not part of it.
	inline constexpr UINT32 BootInformationVersion = 4;

	enum class MemoryRegionType : UINT32
	{
		Reserved,
		Usable
	};

	struct MemoryRegion
	{
		UINT64 BaseAddress;
		UINT64 PageCount;
		MemoryRegionType Type;
	};

	struct FramebufferInformation
	{
		UINT64 BaseAddress;
		UINTN Size;
		UINT32 Width;
		UINT32 Height;
		UINT32 PixelsPerScanLine;
		UINT32 PixelFormat;
		UINT32 RedMask;
		UINT32 GreenMask;
		UINT32 BlueMask;
		UINT32 ReservedMask;
	};

	struct BootInformation
	{
		UINT32 Version;
		UINT32 Size;
		const MemoryRegion* MemoryMap;
		UINTN MemoryRegionCount;
		UINT64 AcpiRootPointer;
		const UINT8* FontData;
		UINTN FontSize;
		FramebufferInformation Framebuffer;
		UINT64 KernelImageBase;
		UINTN KernelImageSize;
		UINT64 KernelEntryPoint;
		UINT64 DeviceTreeAddress;
	};
}
