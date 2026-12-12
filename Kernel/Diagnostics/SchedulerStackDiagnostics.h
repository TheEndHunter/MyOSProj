#pragma once

#include <System/KernelConsole.h>
#include <TypeDefs.h>

namespace Kernel::System::Diagnostics
{
#if defined(_DEBUG)
	BOOLEAN RunSchedulerStackAllocationRollbackDiagnostic(Console& console);
	BOOLEAN RunSchedulerStackOwnershipDiagnostic(Console& console);
#if defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
	BOOLEAN HasSupervisorWritableNxKernelStack(UINT64 baseAddress, UINT64 topAddress);
	BOOLEAN GuardedStackReservationsAreDisjoint(UINT64 firstLowerGuard, UINT64 firstUpperGuard,
		UINT64 secondLowerGuard, UINT64 secondUpperGuard);
#endif
#endif
}