#include "X64GuardedEntryStackDiagnostics.h"

#if defined(_DEBUG) && defined(KERNEL_ARCH_X64)
#include <LibCommon/CheckedArithmetic.h>
#include <System/Memory/VirtualMemoryManager.h>
#include <System/MemoryManagement/Allocator.h>
#include <System/MemoryManagement/GDT/GDT.h>
#include "SchedulerStackDiagnostics.h"

namespace Kernel::System::Diagnostics
{
BOOLEAN VerifyGuardedEntryStackConfigurationDiagnostics(
	const Kernel::Memory::KernelStack* const* stacks, UINTN stackCount,
	UINT64 expectedStackSize, BOOLEAN configured)
{
	constexpr UINTN ExpectedStackCount = 5;
	if (!configured || stacks == nullptr || stackCount != ExpectedStackCount)
		return FALSE;

	UINTN stackTops[ExpectedStackCount]{};
	for (UINTN stackIndex = 0; stackIndex < ExpectedStackCount; ++stackIndex)
	{
		if (stacks[stackIndex] == nullptr)
			return FALSE;
		const Kernel::Memory::KernelStack& stack = *stacks[stackIndex];
		UINT64 expectedUsableBase = 0;
		if (!stack.IsAllocated() || stack.GetMappedSize() != expectedStackSize ||
			stack.GetExecutionContextReferenceCount() != 1 || (stack.GetTopAddress() & 15) != 0 ||
			!MyOS::Common::TryAdd(stack.GetLowerGuardAddress(),
				Kernel::Memory::VirtualMemoryPageSize, expectedUsableBase) ||
			stack.GetUsableBaseAddress() != expectedUsableBase ||
			stack.GetTopAddress() <= stack.GetUsableBaseAddress() ||
			stack.GetTopAddress() - stack.GetUsableBaseAddress() != expectedStackSize ||
			stack.GetTopAddress() != stack.GetUpperGuardAddress() ||
			!HasSupervisorWritableNxKernelStack(stack.GetUsableBaseAddress(), stack.GetTopAddress()))
			return FALSE;
		stackTops[stackIndex] = static_cast<UINTN>(stack.GetTopAddress());

		UINT64 physicalAddress = 0;
		if (Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(stack.GetLowerGuardAddress(),
			&physicalAddress) != Kernel::Memory::VirtualMemoryStatus::AddressNotMapped ||
			Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(stack.GetUpperGuardAddress(),
				&physicalAddress) != Kernel::Memory::VirtualMemoryStatus::AddressNotMapped)
			return FALSE;
	}
	return Kernel::System::MemoryManagement::GDT::MatchesStackTopsForTesting(
		stackTops, ExpectedStackCount);
}

BOOLEAN RunGuardedEntryStackAllocationRollbackDiagnostics(
	const GuardedEntryStackRollbackDiagnosticInputs& inputs)
{
	constexpr UINTN ExpectedStackCount = 5;
	if (inputs.BootstrapStackTops == nullptr || inputs.Stacks == nullptr ||
		inputs.StackCount != ExpectedStackCount || inputs.Configured == nullptr ||
		inputs.AttemptAllocationFailure == nullptr ||
		!Kernel::System::MemoryManagement::GDT::IsInitialized() ||
		!Kernel::System::MemoryManagement::GDT::IsLoaded())
		return FALSE;
	for (UINTN stackIndex = 0; stackIndex < ExpectedStackCount; ++stackIndex)
		if (inputs.Stacks[stackIndex] == nullptr)
			return FALSE;
	if (!Kernel::System::MemoryManagement::GDT::MatchesStackTopsForTesting(
		inputs.BootstrapStackTops, ExpectedStackCount))
		return FALSE;

	const Kernel::Memory::Status injectionStatus =
		Kernel::Memory::PageAllocator::FailPageAllocationAfterForTesting(1);
	if (injectionStatus != Kernel::Memory::Status::Success)
	{
		Kernel::Memory::PageAllocator::ClearPageAllocationFailureForTesting();
		return FALSE;
	}

	const BOOLEAN allocationFailureObserved = inputs.AttemptAllocationFailure();
	Kernel::Memory::PageAllocator::ClearPageAllocationFailureForTesting();

	BOOLEAN allocationsRolledBack = !*inputs.Configured;
	for (UINTN stackIndex = 0; stackIndex < ExpectedStackCount; ++stackIndex)
		allocationsRolledBack = allocationsRolledBack && !inputs.Stacks[stackIndex]->HasResources() &&
			inputs.Stacks[stackIndex]->GetExecutionContextReferenceCount() == 0;

	return allocationFailureObserved && allocationsRolledBack &&
		Kernel::System::MemoryManagement::GDT::MatchesStackTopsForTesting(
			inputs.BootstrapStackTops, ExpectedStackCount);
}
}
#endif
