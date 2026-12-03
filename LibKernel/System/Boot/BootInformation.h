#pragma once

#include <TypeDefs.h>
#include <LibCommon/BootProtocol/BootInformation.h>

namespace Kernel::System::Boot
{
	using Architecture = MyOS::BootProtocol::Architecture;
	using BootInformationFlags = MyOS::BootProtocol::BootInformationFlags;
	using BootModule = MyOS::BootProtocol::BootModule;
	using BootModuleFlags = MyOS::BootProtocol::BootModuleFlags;
	using BootModuleType = MyOS::BootProtocol::BootModuleType;
	using BootDeviceInformation = MyOS::BootProtocol::BootDeviceInformation;
	using BootInformation = MyOS::BootProtocol::BootInformation;
	using FramebufferInformation = MyOS::BootProtocol::FramebufferInformation;
	using MemoryRegion = MyOS::BootProtocol::MemoryRegion;
	using MemoryRegionType = MyOS::BootProtocol::MemoryRegionType;
	using ReservedRange = MyOS::BootProtocol::ReservedRange;
	using ReservedRangeFlags = MyOS::BootProtocol::ReservedRangeFlags;
	using ReservedRangeType = MyOS::BootProtocol::ReservedRangeType;
	using UInt8 = MyOS::BootProtocol::UInt8;
	using UInt32 = MyOS::BootProtocol::UInt32;
	using UInt64 = MyOS::BootProtocol::UInt64;
	inline constexpr UInt32 BootInformationVersion = MyOS::BootProtocol::BootInformationVersion;
}
