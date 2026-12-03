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
		if (information == nullptr || information->Magic != BootInformationMagic ||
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
