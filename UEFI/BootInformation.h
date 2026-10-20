#pragma once

#include "UEFIDef.h"
#include "MemoryDescriptor.h"
#include "Protocols/Configuration/ConfigurationTable.h"
#include "Services/RuntimeServices.h"

namespace Efi
{
	inline constexpr UINT32 BootInformationVersion = 1;

	struct FramebufferInformation
	{
		PhysicalAddress BaseAddress;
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
		// Descriptor starts are separated by MemoryDescriptorSize, not sizeof(MemoryDescriptor).
		MemoryDescriptor* MemoryMap;
		UINTN MemoryMapSize;
		UINTN MemoryDescriptorSize;
		UINT32 MemoryDescriptorVersion;
		UINTN MemoryMapKey;
		// Use only while runtime code/data remain reserved and correctly mapped.
		Services::RuntimeServices* RuntimeServices;
		// This entry array is copied; VendorTable targets still refer to firmware-owned memory.
		ConfigurationTable* ConfigurationTables;
		UINTN ConfigurationTableCount;
		FramebufferInformation Framebuffer;
		PhysicalAddress KernelImageBase;
		UINTN KernelImageSize;
		PhysicalAddress KernelEntryPoint;
	};
}