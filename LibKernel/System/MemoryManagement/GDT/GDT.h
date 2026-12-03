#pragma once
#include <TypeDefs.h>

namespace Kernel::System::MemoryManagement::GDT
{
	enum class GDTStatus : UINT8
	{
		Success,
		AlreadyInitialized,
		NotInitialized,
		InvalidParameters,
		UnsupportedArchitecture
	};

	inline constexpr UINT16 KernelCodeSelector = 0x08;
	inline constexpr UINT16 KernelDataSelector = 0x10;
	inline constexpr UINT16 UserDataSelector = 0x1B;
	inline constexpr UINT16 UserCodeSelector = 0x23;
	inline constexpr UINT16 TaskStateSegmentSelector = 0x28;

	GDTStatus Initialize();
	// Replaces the active CPU GDT; call only after boot services are no longer in use.
	GDTStatus Load();
	// Stack tops must be nonzero and appropriately aligned for the target architecture.
	GDTStatus SetKernelStack(UINTN stackTop);
	GDTStatus SetInterruptStack(UINT8 index, UINTN stackTop);
	BOOLEAN IsInitialized();
	BOOLEAN IsLoaded();
}
