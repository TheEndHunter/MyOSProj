#pragma once

#include <System/KernelConsole.h>
#include <TypeDefs.h>

namespace Kernel
{
	namespace Memory
	{
		class KernelStack;
	}
}

namespace Kernel::System::Diagnostics
{
#if defined(_DEBUG) && defined(KERNEL_ARCH_X64)
	using GuardedEntryStackInitializationFailureCallback = BOOLEAN (*)(VOID_PTR);

	struct GuardedEntryStackRollbackDiagnosticInputs
	{
		const UINTN* BootstrapStackTops = nullptr;
		Kernel::Memory::KernelStack* const* Stacks = nullptr;
		UINTN StackCount = 0;
		const BOOLEAN* Configured = nullptr;
		GuardedEntryStackInitializationFailureCallback InitializeAndReportAllocationFailure = nullptr;
		VOID_PTR Context = nullptr;
	};

	BOOLEAN RunGuardedEntryStackVerificationDiagnostics(Console& console,
		Kernel::Memory::KernelStack* const* stacks, UINTN stackCount, UINT64 expectedStackSize,
		BOOLEAN configured);
	BOOLEAN RunGuardedEntryStackAllocationRollbackDiagnostics(Console& console,
		const GuardedEntryStackRollbackDiagnosticInputs& inputs);
	BOOLEAN RunAddressSpaceDiagnostics(Console& console, UINT64 firmwareCr3,
		UINT64* userAddressBase);
#endif
}
