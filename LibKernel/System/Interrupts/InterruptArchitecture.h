#pragma once

#include <TypeDefs.h>

namespace Kernel::System::Interrupts
{
	enum class InterruptArchitectureStatus : UINT8
	{
		Success,
		AlreadyInitialized,
		UnsupportedArchitecture,
		InvalidParameters,
		LoadFailed
	};

	class InterruptArchitecture
	{
	public:
		// xAPIC MMIO and AHCI DMA currently rely on firmware-preserved identity mappings.
		static InterruptArchitectureStatus Initialize();
		static InterruptArchitectureStatus GetPciMsiMessage(UINT8 vector, UINT64* messageAddress, UINT32* messageData);
		static VOID EnableInterrupts();
		static VOID AcknowledgeInterrupt();
		static BOOLEAN IsInitialized();
	};
}
