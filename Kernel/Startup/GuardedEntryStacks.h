#pragma once

#include <TypeDefs.h>

namespace Kernel::Memory
{
	class KernelStack;
}

#if defined(KERNEL_ARCH_X64)
namespace Kernel::Startup
{
	constexpr UINTN X64GuardedEntryStackCount = 5;

	struct X64BootstrapDescriptorStackTops
	{
		UINTN KernelStackTop;
		UINTN DoubleFaultStackTop;
		UINTN NmiStackTop;
		UINTN MachineCheckStackTop;
		UINTN PageFaultStackTop;
	};

	enum class X64GuardedEntryStackStatus : UINT8
	{
		Success,
		StackAllocationFailure,
		ContextReferenceFailure,
		CleanupFailure,
		InterruptStateFailure,
		DescriptorConfigurationFailure
	};

#if defined(_DEBUG)
	struct X64GuardedEntryStackDiagnosticsView
	{
		UINTN BootstrapStackTops[X64GuardedEntryStackCount]{};
		const Kernel::Memory::KernelStack* Stacks[X64GuardedEntryStackCount]{};
		UINTN StackCount = 0;
		UINTN StackSize = 0;
		const BOOLEAN* Configured = nullptr;
	};
#endif

	X64BootstrapDescriptorStackTops GetX64BootstrapDescriptorStackTops();
	X64GuardedEntryStackStatus InitializeX64GuardedEntryStacks();
#if defined(_DEBUG)
	X64GuardedEntryStackDiagnosticsView GetX64GuardedEntryStackDiagnosticsView();
#endif
}
#endif