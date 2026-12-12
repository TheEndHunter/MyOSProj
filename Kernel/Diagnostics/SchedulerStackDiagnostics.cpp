#include "SchedulerStackDiagnostics.h"

#if defined(_DEBUG)
#include <KTest/KTest.h>
#include <System/Memory/VirtualMemoryManager.h>
#include <System/Processes/ThreadManager.h>

namespace Kernel::System::Diagnostics
{
#if defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
BOOLEAN HasSupervisorWritableNxKernelStack(UINT64 baseAddress, UINT64 topAddress)
{
	if (baseAddress == 0 || topAddress <= baseAddress ||
		(baseAddress & (Kernel::Memory::VirtualMemoryPageSize - 1)) != 0 ||
		(topAddress - baseAddress) % Kernel::Memory::VirtualMemoryPageSize != 0)
		return FALSE;
	const UINTN pageCount = (topAddress - baseAddress) / Kernel::Memory::VirtualMemoryPageSize;
	for (UINTN pageIndex = 0; pageIndex < pageCount; ++pageIndex)
	{
		Kernel::Memory::PagePermissions permissions = Kernel::Memory::PagePermissions::None;
		const UINT64 pageAddress = baseAddress + pageIndex * Kernel::Memory::VirtualMemoryPageSize;
		if (Kernel::Memory::VirtualMemoryManager::GetKernelPagePermissions(pageAddress, &permissions) !=
			Kernel::Memory::VirtualMemoryStatus::Success ||
			permissions != Kernel::Memory::PagePermissions::Writable)
			return FALSE;
	}
	return TRUE;
}

BOOLEAN GuardedStackReservationsAreDisjoint(UINT64 firstLowerGuard, UINT64 firstUpperGuard,
	UINT64 secondLowerGuard, UINT64 secondUpperGuard)
{
	constexpr UINT64 pageSize = Kernel::Memory::VirtualMemoryPageSize;
	constexpr UINT64 maximum = ~static_cast<UINT64>(0);
	if (firstUpperGuard <= firstLowerGuard || secondUpperGuard <= secondLowerGuard ||
		firstUpperGuard > maximum - pageSize || secondUpperGuard > maximum - pageSize)
		return FALSE;
	return firstUpperGuard + pageSize <= secondLowerGuard ||
		secondUpperGuard + pageSize <= firstLowerGuard;
}
#endif

namespace
{
	void WriteDiagnosticHex64(Console& console, UINT64 value)
	{
		static constexpr CHAR8 digits[] = u8"0123456789ABCDEF";
		console.Write(u8"0x");
		for (INT32 shift = 60; shift >= 0; shift -= 4)
			console.Write(&digits[(value >> shift) & 0xF], 1);
	}
}

BOOLEAN RunSchedulerStackAllocationRollbackDiagnostic(Console& console)
{
	using Kernel::System::Processes::ThreadManager;
	using Kernel::System::Processes::ThreadManagerStatus;

	const ThreadManagerStatus allocationFailureArmed =
		ThreadManager::FailNextSchedulerStackAllocationForTesting();
	const ThreadManagerStatus failedRunStatus = allocationFailureArmed == ThreadManagerStatus::Success
		? ThreadManager::Run() : allocationFailureArmed;
	const ThreadManagerStatus recoveryRunStatus = allocationFailureArmed == ThreadManagerStatus::Success
		? ThreadManager::Run() : allocationFailureArmed;
	const BOOLEAN passed = allocationFailureArmed == ThreadManagerStatus::Success &&
		failedRunStatus == ThreadManagerStatus::OutOfMemory &&
		recoveryRunStatus == ThreadManagerStatus::Success;
	KTest::WriteResult(console, u8"scheduler stack allocation failure rolls back before retry",
		passed ? u8"PASS" : u8"FAIL");
	return passed;
}

BOOLEAN RunSchedulerStackOwnershipDiagnostic(Console& console)
{
	using Kernel::System::Processes::KernelSchedulerStackBoundsForTesting;
	using Kernel::System::Processes::ThreadManager;
	using Kernel::System::Processes::ThreadManagerStatus;

	KernelSchedulerStackBoundsForTesting bounds{};
	const ThreadManagerStatus boundsStatus = ThreadManager::GetSchedulerStackBoundsForTesting(&bounds);
	const BOOLEAN passed = boundsStatus == ThreadManagerStatus::Success &&
		bounds.StackUsableBaseAddress >= bounds.StackLowerGuardAddress &&
		bounds.StackTopAddress >= bounds.StackUsableBaseAddress &&
		bounds.StackUsableBaseAddress - bounds.StackLowerGuardAddress ==
		Kernel::Memory::VirtualMemoryPageSize &&
		bounds.StackTopAddress - bounds.StackUsableBaseAddress ==
		4 * Kernel::Memory::VirtualMemoryPageSize &&
		(bounds.StackTopAddress & 15) == 0 &&
		bounds.StackUpperGuardAddress == bounds.StackTopAddress &&
		bounds.ObservedStackAddress >= bounds.StackUsableBaseAddress &&
		bounds.ObservedStackAddress < bounds.StackTopAddress &&
		bounds.StackExecutionContextReferences == 1 &&
		bounds.LowerGuardUnmapped && bounds.UpperGuardUnmapped &&
		bounds.SupervisorWritableNx && bounds.ReleasedAfterReturn;
	KTest::WriteResult(console, u8"scheduler executes on guarded owned bootstrap stack",
		passed ? u8"PASS" : u8"FAIL");
	if (!passed)
	{
		console.Write(u8"[KTEST detail] scheduler bounds status/ref/guard/permissions/released=");
		WriteDiagnosticHex64(console, static_cast<UINT64>(boundsStatus));
		console.Write(u8"/");
		WriteDiagnosticHex64(console, bounds.StackExecutionContextReferences);
		console.Write(u8"/");
		WriteDiagnosticHex64(console, bounds.LowerGuardUnmapped && bounds.UpperGuardUnmapped);
		console.Write(u8"/");
		WriteDiagnosticHex64(console, bounds.SupervisorWritableNx);
		console.Write(u8"/");
		WriteDiagnosticHex64(console, bounds.ReleasedAfterReturn);
		console.Write(u8" addresses=");
		WriteDiagnosticHex64(console, bounds.StackLowerGuardAddress);
		console.Write(u8"/");
		WriteDiagnosticHex64(console, bounds.StackUsableBaseAddress);
		console.Write(u8"/");
		WriteDiagnosticHex64(console, bounds.StackTopAddress);
		console.Write(u8" observed=");
		WriteDiagnosticHex64(console, bounds.ObservedStackAddress);
		console.Write(u8"\r\n");
	}
	return passed;
}
}
#endif

