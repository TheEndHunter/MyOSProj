#pragma once

#include <System/Boot/BootInformation.h>
#include <System/IO/BlockDevice.h>

namespace Kernel::IO::Drivers
{
	class VirtioBlockController
	{
	public:
		static BlockIoStatus Initialize(const Kernel::System::Boot::BootInformation* bootInformation);
		static UINTN GetDeviceCount();
		static BlockDevice* GetDevice(UINTN index);
	};
}