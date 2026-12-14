#pragma once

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
	using GuardedEntryStackAllocationFailureCallback = BOOLEAN (*)();

	struct GuardedEntryStackRollbackDiagnosticInputs
	{
		const UINTN* BootstrapStackTops = nullptr;
		const Kernel::Memory::KernelStack* const* Stacks = nullptr;
		UINTN StackCount = 0;
		const BOOLEAN* Configured = nullptr;
		GuardedEntryStackAllocationFailureCallback AttemptAllocationFailure = nullptr;
	};

	BOOLEAN VerifyGuardedEntryStackConfigurationDiagnostics(
		const Kernel::Memory::KernelStack* const* stacks, UINTN stackCount,
		UINT64 expectedStackSize, BOOLEAN configured);
	BOOLEAN RunGuardedEntryStackAllocationRollbackDiagnostics(
		const GuardedEntryStackRollbackDiagnosticInputs& inputs);
#endif
}
