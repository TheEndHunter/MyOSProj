#pragma once

#include <TypeDefs.h>

namespace Kernel::System::Boot
{
	// Shared data contract; firmware services and protocol pointers are not part of it.
	inline constexpr UINT32 BootInformationVersion = 4;

	enum class MemoryRegionType : UINT32
	{
		/// @brief Unknown, completely broken, or strictly off-limits memory. (EfiReservedMemoryType, EfiUnusableMemory)
		Reserved = 0,

		/// @brief Free, available system RAM. Safe for the kernel physical allocator to immediately claim. (EfiConventionalMemory)
		Usable = 1,

		/// @brief Memory containing the bootloader itself, its stacks, or kernel allocations made by the loader. 
		/// The kernel can reclaim this *only* after it has completely finished parsing the BootInformation struct. (EfiLoaderCode, EfiLoaderData)
		Bootloader = 2,

		/// @brief Firmwares runtime environments (e.g., NVRAM variable access, runtime services). 
		/// The kernel must map these permanently in its virtual memory space and NEVER allocate over them. (EfiRuntimeServicesCode, EfiRuntimeServicesData)
		FirmwareRuntime = 3,

		/// @brief Firmware boot-time services. The kernel can reclaim this memory *immediately* upon taking control. (EfiBootServicesCode, EfiBootServicesData)
		FirmwareBootReclaimable = 4,

		/// @brief ACPI configuration tables. The kernel should read/parse these tables during initialization, and can then safely reclaim the RAM. (EfiACPIReclaimMemory)
		AcpiTables = 5,

		/// @brief Non-volatile ACPI storage. The kernel must preserve this memory through power states (S3 sleep, etc.) and never touch it. (EfiACPIMemoryNVS)
		AcpiNonVolatile = 6,

		/// @brief Memory-mapped hardware registers (PCIe configuration space, APICs, local framebuffers, etc.). (EfiMemoryMappedIO, EfiMemoryMappedIOPortSpace)
		MemoryMappedIO = 7,

		/// @brief Non-volatile, byte-addressable system RAM (NVDIMMs). (EfiPersistentMemory)
		PersistentMemory = 8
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
		UINT64 AcpiRootPointer;
		FramebufferInformation Framebuffer;
		UINT64 KernelImageBase;
		UINTN KernelImageSize;
		UINT64 KernelEntryPoint;
		UINT64 DeviceTreeAddress;
		UINTN MemoryRegionCount;
		const MemoryRegion* MemoryMap;
		UINTN FontSize;
		const UINT8* FontData;
	};
}
