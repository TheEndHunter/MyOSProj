#pragma once

#include <LibCommon/Alignment.h>
#include <LibCommon/CheckedArithmetic.h>

namespace MyOS::BootProtocol
{
	using UInt8 = unsigned char;
	using UInt16 = unsigned short;
	using UInt32 = unsigned int;
	using UInt64 = unsigned long long;

	inline constexpr UInt64 BootInformationMagic = 0x4D594F53424F4F54ull;
	inline constexpr UInt32 BootInformationVersion = 1;
	inline constexpr UInt32 ModuleNameCapacity = 32;

	enum class Architecture : UInt32
	{
		Unknown = 0,
		X86 = 1,
		X64 = 2,
		Arm = 3,
		Arm64 = 4,
		RiscV32 = 5,
		RiscV64 = 6
	};

	enum class BootInformationFlags : UInt32
	{
		None = 0,
		AddressValuesArePhysical = 1u << 0,
		MemoryRegionsAreNormalized = 1u << 1,
		HasFramebuffer = 1u << 2,
		HasCurrentStackPointer = 1u << 3,
		HasPageTableRoot = 1u << 4
	};

	constexpr BootInformationFlags operator&(BootInformationFlags left, BootInformationFlags right)
	{
		return static_cast<BootInformationFlags>(static_cast<UInt32>(left) & static_cast<UInt32>(right));
	}

	constexpr BootInformationFlags operator|(BootInformationFlags left, BootInformationFlags right)
	{
		return static_cast<BootInformationFlags>(static_cast<UInt32>(left) | static_cast<UInt32>(right));
	}

	enum class MemoryRegionType : UInt32
	{
		Unknown = 0,
		Reserved = 1,
		Usable = 2,
		Bootloader = 3,
		FirmwareBootReclaimable = 4,
		FirmwareRuntime = 5,
		AcpiTables = 6,
		AcpiNonVolatile = 7,
		MemoryMappedIO = 8,
		PersistentMemory = 9,
		Unusable = 10,
		Unaccepted = 11
	};

	enum class ReservedRangeType : UInt32
	{
		Unknown = 0,
		KernelImage = 1,
		CurrentStack = 2,
		PageTables = 3,
		BootInformation = 4,
		MemoryMap = 5,
		ReservedRangeDescriptors = 6,
		BootModuleDescriptors = 7,
		BootModuleData = 8,
		FirmwareData = 9,
		Other = 10
	};

	enum class ReservedRangeFlags : UInt32
	{
		None = 0,
		PreserveUntilKernelOwns = 1u << 0,
		ReclaimableAfterBootInformationCopied = 1u << 1,
		NeverReclaim = 1u << 2
	};

	enum class BootModuleType : UInt32
	{
		Unknown = 0,
		HardwareDriver = 1,
		FilesystemDriver = 2,
		KernelModule = 3,
		Font = 4,
		Configuration = 5,
		BinaryData = 6
	};

	enum class BootModuleFlags : UInt32
	{
		None = 0,
		Required = 1u << 0,
		Optional = 1u << 1
	};

	enum class BootDeviceFlags : UInt32
	{
		None = 0,
		HasDeviceIdentifier = 1u << 0,
		HasPartitionBounds = 1u << 1,
		HasPartitionTypeGuid = 1u << 2,
		HasPartitionUniqueGuid = 1u << 3
	};

#pragma pack(push, 8)
	struct alignas(8) Guid
	{
		UInt32 Data1;
		UInt16 Data2;
		UInt16 Data3;
		UInt8 Data4[8];
	};

	struct alignas(8) MemoryRegion
	{
		// BaseAddress is physical; VirtualAddress preserves the firmware descriptor value.
		UInt64 BaseAddress;
		UInt64 PageCount;
		UInt64 VirtualAddress;
		UInt64 Attributes;
		MemoryRegionType Type;
		UInt32 FirmwareType;
	};

	struct alignas(8) ReservedRange
	{
		UInt64 BaseAddress;
		UInt64 Size;
		ReservedRangeType Type;
		ReservedRangeFlags Flags;
	};

	struct alignas(8) BootModule
	{
		// The module bytes are retained at this physical address for at least AllocationSize bytes.
		UInt64 PhysicalAddress;
		UInt64 FileSize;
		UInt64 AllocationSize;
		BootModuleType Type;
		BootModuleFlags Flags;
		char Name[ModuleNameCapacity];
	};

	struct alignas(8) FramebufferInformation
	{
		UInt64 BaseAddress;
		UInt64 Size;
		UInt32 Width;
		UInt32 Height;
		UInt32 PixelsPerScanLine;
		UInt32 PixelFormat;
		UInt32 RedMask;
		UInt32 GreenMask;
		UInt32 BlueMask;
		UInt32 ReservedMask;
	};

	struct alignas(8) BootDeviceInformation
	{
		// Flags describe which identity fields below were obtained from firmware.
		UInt32 Flags;
		UInt32 InterfaceType;
		UInt64 DeviceIdentifier;
		UInt64 PartitionStartLba;
		UInt64 PartitionSizeLba;
		Guid PartitionTypeGuid;
		Guid PartitionUniqueGuid;
	};

	struct alignas(8) BootInformation
	{
		// Addresses and array locations are physical except MemoryRegion::VirtualAddress; the initial
		// kernel entry mapping must make these addresses readable. One memory region represents each
		// source descriptor, retaining its raw type and attributes without coalescing. Version must
		// match exactly; a larger StructureSize is accepted for append-only extensions.
		UInt64 Magic;
		UInt32 Version;
		UInt32 StructureSize;
		Architecture CpuArchitecture;
		BootInformationFlags Flags;
		UInt64 KernelImageBase;
		UInt64 KernelImageSize;
		UInt64 KernelEntryPoint;
		// A marker within the active firmware stack, used to reserve its containing descriptor.
		UInt64 CurrentStackPointer;
		UInt64 PageTableRoot;
		UInt64 MemoryMapAddress;
		UInt64 MemoryRegionCount;
		UInt64 MemoryMapSize;
		UInt64 ReservedRangesAddress;
		UInt64 ReservedRangeCount;
		UInt64 BootModulesAddress;
		UInt64 BootModuleCount;
		UInt64 AcpiRootPointer;
		UInt64 DeviceTreeAddress;
		UInt32 FirmwareMemoryMapVersion;
		UInt32 Reserved;
		FramebufferInformation Framebuffer;
		BootDeviceInformation BootDevice;
		UInt64 KernelConfigurationAddress;
		UInt64 KernelConfigurationSize;
	};
#pragma pack(pop)

	inline bool IsValidHeader(const BootInformation* information)
	{
		UInt64 kernelEndAddress;
		if (information == nullptr || reinterpret_cast<UInt64>(information) % alignof(BootInformation) != 0 ||
			information->Magic != BootInformationMagic ||
			information->Version != BootInformationVersion || information->StructureSize < sizeof(BootInformation) ||
			information->CpuArchitecture == Architecture::Unknown ||
			(information->Flags & BootInformationFlags::AddressValuesArePhysical) == BootInformationFlags::None ||
			(information->Flags & BootInformationFlags::MemoryRegionsAreNormalized) == BootInformationFlags::None ||
			(information->Flags & BootInformationFlags::HasCurrentStackPointer) == BootInformationFlags::None ||
			information->KernelImageBase == 0 || information->KernelImageSize == 0 ||
			!MyOS::Common::TryAdd(information->KernelImageBase, information->KernelImageSize, kernelEndAddress) ||
			information->KernelEntryPoint < information->KernelImageBase ||
			information->KernelEntryPoint - information->KernelImageBase >= information->KernelImageSize ||
			information->CurrentStackPointer == 0 || information->MemoryMapAddress == 0 ||
			information->MemoryRegionCount == 0)
			return false;
		if (((information->Flags & BootInformationFlags::HasFramebuffer) != BootInformationFlags::None) !=
			(information->Framebuffer.BaseAddress != 0) ||
			((information->Flags & BootInformationFlags::HasPageTableRoot) != BootInformationFlags::None) !=
			(information->PageTableRoot != 0))
			return false;

		constexpr UInt64 maximumValue = ~static_cast<UInt64>(0);
		if (information->MemoryRegionCount > maximumValue / sizeof(MemoryRegion) ||
			information->MemoryMapSize != information->MemoryRegionCount * sizeof(MemoryRegion) ||
			information->MemoryMapAddress > maximumValue - information->MemoryMapSize ||
			information->MemoryMapAddress % alignof(MemoryRegion) != 0)
			return false;

		if (information->ReservedRangeCount != 0 &&
			(information->ReservedRangesAddress == 0 ||
				information->ReservedRangeCount > maximumValue / sizeof(ReservedRange) ||
				information->ReservedRangesAddress > maximumValue - information->ReservedRangeCount * sizeof(ReservedRange) ||
				information->ReservedRangesAddress % alignof(ReservedRange) != 0))
			return false;

		if (information->BootModuleCount != 0 &&
			(information->BootModulesAddress == 0 ||
				information->BootModuleCount > maximumValue / sizeof(BootModule) ||
				information->BootModulesAddress > maximumValue - information->BootModuleCount * sizeof(BootModule) ||
				information->BootModulesAddress % alignof(BootModule) != 0))
			return false;

		return true;
	}

	inline bool IsValidBootInformation(const BootInformation* information)
	{
		if (!IsValidHeader(information))
			return false;

		const UInt64 informationAddress = reinterpret_cast<UInt64>(information);
		const UInt64 maximumPointerAddress = sizeof(void*) == sizeof(UInt32)
			? static_cast<UInt64>(0xFFFFFFFFu) : ~static_cast<UInt64>(0);
		const UInt32 knownInformationFlags = static_cast<UInt32>(BootInformationFlags::AddressValuesArePhysical) |
			static_cast<UInt32>(BootInformationFlags::MemoryRegionsAreNormalized) |
			static_cast<UInt32>(BootInformationFlags::HasFramebuffer) |
			static_cast<UInt32>(BootInformationFlags::HasCurrentStackPointer) |
			static_cast<UInt32>(BootInformationFlags::HasPageTableRoot);
		UInt64 informationEnd;
		if (informationAddress > maximumPointerAddress ||
			!MyOS::Common::TryAdd(informationAddress, information->StructureSize, informationEnd) ||
			informationEnd > maximumPointerAddress ||
			(static_cast<UInt32>(information->Flags) & ~knownInformationFlags) != 0 ||
			static_cast<UInt32>(information->CpuArchitecture) > static_cast<UInt32>(Architecture::RiscV64) ||
			information->KernelImageBase > maximumPointerAddress ||
			information->KernelImageSize > maximumPointerAddress - information->KernelImageBase ||
			information->CurrentStackPointer > maximumPointerAddress ||
			(information->PageTableRoot != 0 && (information->PageTableRoot > maximumPointerAddress ||
				information->PageTableRoot % 4096 != 0)) ||
			(information->KernelConfigurationSize == 0) != (information->KernelConfigurationAddress == 0) ||
			(information->KernelConfigurationAddress != 0 &&
				(information->KernelConfigurationAddress > maximumPointerAddress ||
					information->KernelConfigurationSize > maximumPointerAddress - information->KernelConfigurationAddress)))
			return false;

		const UInt64 memoryMapSize = information->MemoryMapSize;
		const UInt64 reservedRangesSize = information->ReservedRangeCount * sizeof(ReservedRange);
		const UInt64 bootModulesSize = information->BootModuleCount * sizeof(BootModule);
		if (information->MemoryMapAddress > maximumPointerAddress ||
			memoryMapSize > maximumPointerAddress - information->MemoryMapAddress ||
			(information->ReservedRangeCount != 0 && (information->ReservedRangesAddress > maximumPointerAddress ||
				reservedRangesSize > maximumPointerAddress - information->ReservedRangesAddress)) ||
			(information->BootModuleCount != 0 && (information->BootModulesAddress > maximumPointerAddress ||
				bootModulesSize > maximumPointerAddress - information->BootModulesAddress)))
			return false;
		const auto overlaps = [](UInt64 firstBase, UInt64 firstSize, UInt64 secondBase, UInt64 secondSize)
		{
			return firstBase < secondBase + secondSize && secondBase < firstBase + firstSize;
		};
		if (information->KernelConfigurationSize != 0 &&
			(overlaps(informationAddress, information->StructureSize, information->KernelConfigurationAddress,
				information->KernelConfigurationSize) ||
				overlaps(information->MemoryMapAddress, memoryMapSize, information->KernelConfigurationAddress,
					information->KernelConfigurationSize) ||
				(information->ReservedRangeCount != 0 && overlaps(information->ReservedRangesAddress,
					reservedRangesSize, information->KernelConfigurationAddress, information->KernelConfigurationSize)) ||
				(information->BootModuleCount != 0 && overlaps(information->BootModulesAddress, bootModulesSize,
					information->KernelConfigurationAddress, information->KernelConfigurationSize))))
			return false;

		if (overlaps(informationAddress, information->StructureSize, information->MemoryMapAddress, memoryMapSize) ||
			(information->ReservedRangeCount != 0 &&
				(overlaps(informationAddress, information->StructureSize, information->ReservedRangesAddress, reservedRangesSize) ||
					overlaps(information->MemoryMapAddress, memoryMapSize, information->ReservedRangesAddress, reservedRangesSize))) ||
			(information->BootModuleCount != 0 &&
				(overlaps(informationAddress, information->StructureSize, information->BootModulesAddress, bootModulesSize) ||
					overlaps(information->MemoryMapAddress, memoryMapSize, information->BootModulesAddress, bootModulesSize) ||
					(information->ReservedRangeCount != 0 &&
						overlaps(information->ReservedRangesAddress, reservedRangesSize, information->BootModulesAddress, bootModulesSize)))))
			return false;

		const auto* regions = reinterpret_cast<const MemoryRegion*>(information->MemoryMapAddress);
		for (UInt64 index = 0; index < information->MemoryRegionCount; ++index)
		{
			const MemoryRegion& region = regions[index];
			UInt64 regionSize;
			UInt64 regionEnd;
			UInt64 virtualRegionEnd = 0;
			if (region.PageCount == 0 || region.BaseAddress % 4096 != 0 ||
				static_cast<UInt32>(region.Type) > static_cast<UInt32>(MemoryRegionType::Unaccepted) ||
				!MyOS::Common::TryMultiply(region.PageCount, 4096, regionSize) ||
				!MyOS::Common::TryAdd(region.BaseAddress, regionSize, regionEnd) ||
				(region.Type == MemoryRegionType::Usable && (region.BaseAddress > maximumPointerAddress ||
					regionSize > maximumPointerAddress - region.BaseAddress)) ||
				(region.VirtualAddress != 0 && (region.VirtualAddress % 4096 != 0 ||
					!MyOS::Common::TryAdd(region.VirtualAddress, regionSize, virtualRegionEnd))))
				return false;
			for (UInt64 previousIndex = 0; previousIndex < index; ++previousIndex)
			{
				const MemoryRegion& previousRegion = regions[previousIndex];
				const UInt64 previousRegionSize = previousRegion.PageCount * 4096;
				const UInt64 previousRegionEnd = previousRegion.BaseAddress + previousRegionSize;
				if (region.BaseAddress < previousRegionEnd && previousRegion.BaseAddress < regionEnd)
					return false;
				if (region.VirtualAddress != 0 && previousRegion.VirtualAddress != 0)
				{
					const UInt64 previousVirtualEnd = previousRegion.VirtualAddress + previousRegionSize;
					if (region.VirtualAddress < previousVirtualEnd && previousRegion.VirtualAddress < virtualRegionEnd)
						return false;
				}
			}
		}

		const UInt32 knownReservedFlags = static_cast<UInt32>(ReservedRangeFlags::PreserveUntilKernelOwns) |
			static_cast<UInt32>(ReservedRangeFlags::ReclaimableAfterBootInformationCopied) |
			static_cast<UInt32>(ReservedRangeFlags::NeverReclaim);
		const auto* reservedRanges = information->ReservedRangeCount == 0 ? nullptr :
			reinterpret_cast<const ReservedRange*>(information->ReservedRangesAddress);
		for (UInt64 index = 0; index < information->ReservedRangeCount; ++index)
		{
			const ReservedRange& range = reservedRanges[index];
			UInt64 rangeEnd;
			if (range.Size == 0 || static_cast<UInt32>(range.Type) > static_cast<UInt32>(ReservedRangeType::Other) ||
				(static_cast<UInt32>(range.Flags) & ~knownReservedFlags) != 0 ||
				range.BaseAddress > maximumPointerAddress || range.Size > maximumPointerAddress - range.BaseAddress ||
				!MyOS::Common::TryAdd(range.BaseAddress, range.Size, rangeEnd))
				return false;
		}

		const UInt32 knownModuleFlags = static_cast<UInt32>(BootModuleFlags::Required) |
			static_cast<UInt32>(BootModuleFlags::Optional);
		const auto* modules = information->BootModuleCount == 0 ? nullptr :
			reinterpret_cast<const BootModule*>(information->BootModulesAddress);
		for (UInt64 index = 0; index < information->BootModuleCount; ++index)
		{
			const BootModule& module = modules[index];
			UInt64 moduleEnd;
			const UInt32 moduleFlags = static_cast<UInt32>(module.Flags);
			if (module.PhysicalAddress == 0 || module.FileSize == 0 || module.AllocationSize < module.FileSize ||
				module.PhysicalAddress > maximumPointerAddress ||
				module.AllocationSize > maximumPointerAddress - module.PhysicalAddress ||
				static_cast<UInt32>(module.Type) > static_cast<UInt32>(BootModuleType::BinaryData) ||
				(moduleFlags & ~knownModuleFlags) != 0 || moduleFlags == knownModuleFlags ||
				!MyOS::Common::TryAdd(module.PhysicalAddress, module.AllocationSize, moduleEnd) ||
				overlaps(module.PhysicalAddress, module.AllocationSize, informationAddress, information->StructureSize) ||
				overlaps(module.PhysicalAddress, module.AllocationSize, information->MemoryMapAddress, memoryMapSize) ||
				(information->ReservedRangeCount != 0 &&
					overlaps(module.PhysicalAddress, module.AllocationSize, information->ReservedRangesAddress, reservedRangesSize)) ||
				overlaps(module.PhysicalAddress, module.AllocationSize, information->BootModulesAddress, bootModulesSize) ||
				(information->KernelConfigurationSize != 0 && overlaps(module.PhysicalAddress, module.AllocationSize,
					information->KernelConfigurationAddress, information->KernelConfigurationSize)))
				return false;
		}

		const UInt32 knownDeviceFlags = static_cast<UInt32>(BootDeviceFlags::HasDeviceIdentifier) |
			static_cast<UInt32>(BootDeviceFlags::HasPartitionBounds) |
			static_cast<UInt32>(BootDeviceFlags::HasPartitionTypeGuid) |
			static_cast<UInt32>(BootDeviceFlags::HasPartitionUniqueGuid);
		UInt64 partitionEnd;
		const auto guidIsZero = [](const Guid& guid)
		{
			if (guid.Data1 != 0 || guid.Data2 != 0 || guid.Data3 != 0)
				return false;
			for (UInt8 value : guid.Data4)
				if (value != 0)
					return false;
			return true;
		};
		if ((information->BootDevice.Flags & ~knownDeviceFlags) != 0 ||
			((information->BootDevice.Flags & static_cast<UInt32>(BootDeviceFlags::HasPartitionBounds)) != 0 &&
				(information->BootDevice.PartitionSizeLba == 0 ||
					!MyOS::Common::TryAdd(information->BootDevice.PartitionStartLba,
						information->BootDevice.PartitionSizeLba, partitionEnd))) ||
			((information->BootDevice.Flags & static_cast<UInt32>(BootDeviceFlags::HasPartitionTypeGuid)) != 0 &&
				guidIsZero(information->BootDevice.PartitionTypeGuid)) ||
			((information->BootDevice.Flags & static_cast<UInt32>(BootDeviceFlags::HasPartitionUniqueGuid)) != 0 &&
				guidIsZero(information->BootDevice.PartitionUniqueGuid)))
			return false;

		if (information->Framebuffer.BaseAddress != 0)
		{
			UInt64 pixelCount;
			UInt64 requiredFramebufferSize;
			UInt64 framebufferEnd;
			if (information->Framebuffer.Size == 0 || information->Framebuffer.Width == 0 ||
				information->Framebuffer.Height == 0 ||
				information->Framebuffer.BaseAddress > maximumPointerAddress ||
				information->Framebuffer.Size > maximumPointerAddress - information->Framebuffer.BaseAddress ||
				information->Framebuffer.PixelsPerScanLine < information->Framebuffer.Width ||
				information->Framebuffer.PixelFormat > 2 ||
				!MyOS::Common::TryMultiply(information->Framebuffer.PixelsPerScanLine,
					information->Framebuffer.Height, pixelCount) ||
				!MyOS::Common::TryMultiply(pixelCount, 4, requiredFramebufferSize) ||
				requiredFramebufferSize > information->Framebuffer.Size ||
				!MyOS::Common::TryAdd(information->Framebuffer.BaseAddress,
					information->Framebuffer.Size, framebufferEnd))
				return false;
		}

		return true;
	}

	static_assert(sizeof(UInt8) == 1, "Boot protocol UInt8 must be 8 bits");
	static_assert(sizeof(UInt16) == 2, "Boot protocol UInt16 must be 16 bits");
	static_assert(sizeof(UInt32) == 4, "Boot protocol UInt32 must be 32 bits");
	static_assert(sizeof(UInt64) == 8, "Boot protocol UInt64 must be 64 bits");
	static_assert(sizeof(Guid) == 16, "Boot protocol GUID layout changed");
	static_assert(sizeof(MemoryRegion) == 40, "Boot protocol memory region layout changed");
	static_assert(sizeof(ReservedRange) == 24, "Boot protocol reserved range layout changed");
	static_assert(sizeof(BootModule) == 64, "Boot protocol module layout changed");
	static_assert(sizeof(FramebufferInformation) == 48, "Boot protocol framebuffer layout changed");
	static_assert(sizeof(BootDeviceInformation) == 64, "Boot protocol boot device layout changed");
	static_assert(alignof(BootInformation) == 8, "Boot protocol structure alignment changed");
	static_assert(alignof(MemoryRegion) == 8, "Boot protocol memory region alignment changed");
	static_assert(__builtin_offsetof(MemoryRegion, Type) == 32, "Boot protocol memory type offset changed");
	static_assert(__builtin_offsetof(BootModule, Name) == 32, "Boot protocol module name offset changed");
	static_assert(__builtin_offsetof(BootInformation, KernelImageBase) == 24, "Boot protocol kernel base offset changed");
	static_assert(__builtin_offsetof(BootInformation, MemoryMapAddress) == 64, "Boot protocol memory map offset changed");
	static_assert(__builtin_offsetof(BootInformation, Framebuffer) == 144, "Boot protocol framebuffer offset changed");
	static_assert(__builtin_offsetof(BootInformation, BootDevice) == 192, "Boot protocol boot device offset changed");
	static_assert(__builtin_offsetof(BootInformation, KernelConfigurationAddress) == 256, "Boot protocol configuration offset changed");
	static_assert(sizeof(BootInformation) == 272, "Boot protocol boot information layout changed");
}
