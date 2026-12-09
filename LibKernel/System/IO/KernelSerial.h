#pragma once

#include <System/Boot/BootInformation.h>
#include <TypeDefs.h>

namespace Kernel::System
{
	enum class KernelSerialStatus : UINT8
	{
		Success,
		AlreadyInitialized,
		NotInitialized,
		InvalidParameters,
		UnsupportedDevice,
		DeviceNotMapped,
		TransmitTimeout
	};

	class KernelSerial
	{
	public:
		static KernelSerialStatus InitializeEarly(const Kernel::System::Boot::BootInformation* bootInformation);
		static KernelSerialStatus Initialize(const Kernel::System::Boot::BootInformation* bootInformation);
		static KernelSerialStatus Write(const CHAR8* text, UINTN length);
		static BOOLEAN IsInitialized();
	};
}
