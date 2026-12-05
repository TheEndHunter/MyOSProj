#pragma once

#include <System/IO/BlockDevice.h>
#include <System/Boot/BootInformation.h>

namespace Kernel::IO::Drivers
{
	// x86/x64 AHCI uses identity-addressed MMIO and coherent DMA memory.
	class AhciController
	{
	public:
		static BlockIoStatus Initialize(const Kernel::System::Boot::BootInformation* bootInformation);
		static UINTN GetDeviceCount();
		static BlockDevice* GetDevice(UINTN index);
		static BOOLEAN UsesHardwareInterrupts();
		static UINT64 GetInterruptHandlerInvocationCount();
	};
}
