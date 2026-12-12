#include "X64AddressSpaceDiagnostics.h"

#if defined(_DEBUG) && defined(KERNEL_ARCH_X64)
#include <LibCommon/CheckedArithmetic.h>
#include <KTest/KTest.h>
#include <System/Memory/VirtualMemoryManager.h>
#include <System/MemoryManagement/Allocator.h>
#include <System/MemoryManagement/GDT/GDT.h>
#include "MemoryRangeDiagnostics.h"
#include "SchedulerStackDiagnostics.h"

namespace Kernel::System::Diagnostics
{
using Kernel::System::KTest::WriteDiagnosticHex64;
using Kernel::System::KTest::WriteDiagnosticText;
using Kernel::System::KTest::WriteResult;

BOOLEAN RunGuardedEntryStackVerificationDiagnostics(Console& console,
	Kernel::Memory::KernelStack* const* stacks, UINTN stackCount, UINT64 expectedStackSize,
	BOOLEAN configured)
{
	constexpr UINTN ExpectedStackCount = 5;
	BOOLEAN passed = configured && stacks != nullptr && stackCount == ExpectedStackCount;
	UINTN stackTops[ExpectedStackCount]{};
	for (UINTN stackIndex = 0; passed && stackIndex < stackCount; ++stackIndex)
	{
		if (stacks[stackIndex] == nullptr)
		{
			passed = FALSE;
			break;
		}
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
			!Kernel::System::Diagnostics::HasSupervisorWritableNxKernelStack(stack.GetUsableBaseAddress(), stack.GetTopAddress()))
		{
			passed = FALSE;
			break;
		}
		stackTops[stackIndex] = static_cast<UINTN>(stack.GetTopAddress());
		UINT64 physicalAddress = 0;
		if (Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(stack.GetLowerGuardAddress(),
			&physicalAddress) != Kernel::Memory::VirtualMemoryStatus::AddressNotMapped ||
			Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(stack.GetUpperGuardAddress(),
				&physicalAddress) != Kernel::Memory::VirtualMemoryStatus::AddressNotMapped)
			passed = FALSE;
	}
	passed = passed && Kernel::System::MemoryManagement::GDT::MatchesStackTopsForTesting(
		stackTops, ExpectedStackCount);
	WriteResult(console, u8"guarded RSP0 and IST exception stacks",
		passed ? u8"PASS" : u8"FAIL");
	return passed;
}

BOOLEAN RunGuardedEntryStackAllocationRollbackDiagnostics(Console& console,
	const GuardedEntryStackRollbackDiagnosticInputs& inputs)
{
	constexpr UINTN ExpectedStackCount = 5;
	BOOLEAN passed = Kernel::System::MemoryManagement::GDT::IsInitialized() &&
		Kernel::System::MemoryManagement::GDT::IsLoaded() &&
		inputs.BootstrapStackTops != nullptr && inputs.Stacks != nullptr &&
		inputs.StackCount == ExpectedStackCount && inputs.Configured != nullptr &&
		inputs.InitializeAndReportAllocationFailure != nullptr &&
		Kernel::System::MemoryManagement::GDT::MatchesStackTopsForTesting(
			inputs.BootstrapStackTops, ExpectedStackCount);
	if (passed)
	{
		const Kernel::Memory::Status injectionStatus =
			Kernel::Memory::PageAllocator::FailPageAllocationAfterForTesting(1);
		passed = injectionStatus == Kernel::Memory::Status::Success;
		if (passed)
		{
			const BOOLEAN allocationFailureReported =
				inputs.InitializeAndReportAllocationFailure(inputs.Context);
			Kernel::Memory::PageAllocator::ClearPageAllocationFailureForTesting();
			BOOLEAN allocationsRolledBack = !*inputs.Configured;
			for (UINTN stackIndex = 0; stackIndex < inputs.StackCount; ++stackIndex)
				allocationsRolledBack = allocationsRolledBack && inputs.Stacks[stackIndex] != nullptr &&
					!inputs.Stacks[stackIndex]->HasResources() &&
					inputs.Stacks[stackIndex]->GetExecutionContextReferenceCount() == 0;
			passed = allocationFailureReported && allocationsRolledBack &&
				Kernel::System::MemoryManagement::GDT::MatchesStackTopsForTesting(
					inputs.BootstrapStackTops, ExpectedStackCount);
		}
		else
			Kernel::Memory::PageAllocator::ClearPageAllocationFailureForTesting();
	}
	WriteResult(console, u8"guarded RSP0/IST allocation rollback preserves bootstrap TSS",
		passed ? u8"PASS" : u8"FAIL");
	return passed;
}

BOOLEAN RunAddressSpaceDiagnostics(Console& console, UINT64 firmwareCr3,
	UINT64* userAddressBase)
{
	using namespace Kernel::Memory;
	if (userAddressBase == nullptr)
		return FALSE;
	AddressSpace addressSpace;
	const VirtualMemoryStatus createStatus = VirtualMemoryManager::CreateAddressSpace(addressSpace);
	const BOOLEAN created = createStatus == VirtualMemoryStatus::Success;
	WriteResult(console, u8"user address-space create", created ? u8"PASS" : u8"FAIL");
	if (!created)
		return FALSE;
	const UINT64 base = addressSpace.GetUserAddressBase();
	*userAddressBase = base;
	BOOLEAN passed = TRUE;

	KernelVirtualRange range;
	const VirtualMemoryStatus reserveStatus = VirtualMemoryManager::ReserveKernelVirtualRange(1, range);
	const BOOLEAN reserved = reserveStatus == VirtualMemoryStatus::Success && range.IsValid();
	const UINT64 reservedRangeBase = reserved ? range.GetReservedBaseAddress() : 0;
	const BOOLEAN guardedLayout = reserved && range.GetUsableBaseAddress() ==
		range.GetReservedBaseAddress() + VirtualMemoryPageSize &&
		range.GetUpperGuardAddress() == range.GetUsableBaseAddress() +
		range.GetUsablePageCount() * VirtualMemoryPageSize;
	WriteResult(console, u8"guarded kernel virtual-range reservation", guardedLayout ? u8"PASS" : u8"FAIL");
	passed = guardedLayout && passed;
	VOID_PTR kernelPage = reserved ? PageAllocator::AllocatePagesZeroed(1) : nullptr;
	const UINT64 physicalAddress = static_cast<UINT64>(reinterpret_cast<UINTN>(kernelPage));
	const VirtualMemoryStatus wxKernelStatus = kernelPage != nullptr
		? VirtualMemoryManager::MapKernelPage(range, 0, physicalAddress,
			PagePermissions::Writable | PagePermissions::Executable) : VirtualMemoryStatus::OutOfMemory;
	const BOOLEAN wxKernelRejected = kernelPage != nullptr && wxKernelStatus == VirtualMemoryStatus::InvalidParameters;
	const VirtualMemoryStatus mapKernelStatus = kernelPage != nullptr && reserved
		? VirtualMemoryManager::MapKernelPage(range, 0, physicalAddress, PagePermissions::Writable)
		: VirtualMemoryStatus::OutOfMemory;
	const BOOLEAN mappedKernelPage = mapKernelStatus == VirtualMemoryStatus::Success;
	const BOOLEAN boundaryRejected = mappedKernelPage && VirtualMemoryManager::MapKernelPage(
		range, 1, physicalAddress, PagePermissions::Writable) == VirtualMemoryStatus::InvalidParameters;
	const BOOLEAN duplicateMapRejected = mappedKernelPage && VirtualMemoryManager::MapKernelPage(
		range, 0, physicalAddress, PagePermissions::Writable) == VirtualMemoryStatus::AddressAlreadyMapped;
	UINT64 translated = 0;
	const BOOLEAN lowerGuardUnmapped = reserved && VirtualMemoryManager::TranslateKernelAddress(
		range.GetReservedBaseAddress(), &translated) == VirtualMemoryStatus::AddressNotMapped;
	const BOOLEAN upperGuardUnmapped = reserved && VirtualMemoryManager::TranslateKernelAddress(
		range.GetUpperGuardAddress(), &translated) == VirtualMemoryStatus::AddressNotMapped;
	const BOOLEAN kernelPageAccessible = mappedKernelPage &&
		VirtualMemoryManager::TranslateKernelAddress(range.GetUsableBaseAddress(), &translated) ==
		VirtualMemoryStatus::Success && translated == physicalAddress;
	if (mappedKernelPage)
		*static_cast<volatile UINT8*>(kernelPage) = 0x5A;
	const BOOLEAN rangeShared = mappedKernelPage &&
		VirtualMemoryManager::SwitchAddressSpace(addressSpace) == VirtualMemoryStatus::Success &&
		*reinterpret_cast<volatile const UINT8*>(static_cast<UINTN>(range.GetUsableBaseAddress())) == 0x5A;
	if (rangeShared)
		*reinterpret_cast<volatile UINT8*>(static_cast<UINTN>(range.GetUsableBaseAddress())) = 0xA5;
	const BOOLEAN kernelRestoredAfterSharedCheck =
		VirtualMemoryManager::SwitchToKernelAddressSpace() == VirtualMemoryStatus::Success;
	const BOOLEAN sharedWriteVisible = kernelRestoredAfterSharedCheck && mappedKernelPage &&
		*static_cast<volatile const UINT8*>(kernelPage) == 0xA5;
	const BOOLEAN mappedRangeProtected = mappedKernelPage &&
		VirtualMemoryManager::ReleaseKernelVirtualRange(range) == VirtualMemoryStatus::KernelRangeStillMapped;
	const VirtualMemoryStatus unmapKernelStatus = mappedKernelPage && kernelRestoredAfterSharedCheck
		? VirtualMemoryManager::UnmapKernelPage(range, 0) : VirtualMemoryStatus::InvalidParameters;
	UINT64 unmappedKernelPhysical = 0;
	const VirtualMemoryStatus unmappedKernelTranslationStatus = unmapKernelStatus ==
		VirtualMemoryStatus::Success
		? VirtualMemoryManager::TranslateKernelAddress(range.GetUsableBaseAddress(), &unmappedKernelPhysical)
		: VirtualMemoryStatus::InvalidParameters;
	const BOOLEAN kernelPageUnmapped = unmapKernelStatus == VirtualMemoryStatus::Success &&
		unmappedKernelTranslationStatus == VirtualMemoryStatus::AddressNotMapped;
	const VirtualMemoryStatus releaseRangeStatus = range.IsValid() &&
		(!mappedKernelPage || kernelPageUnmapped)
		? VirtualMemoryManager::ReleaseKernelVirtualRange(range) : VirtualMemoryStatus::InvalidParameters;
	const BOOLEAN rangeReleased = reserved && (!mappedKernelPage || kernelPageUnmapped) &&
		releaseRangeStatus == VirtualMemoryStatus::Success && !range.IsValid();
	const BOOLEAN kernelPageFreed = kernelPage != nullptr && (!mappedKernelPage ||
		kernelPageUnmapped) && PageAllocator::FreePages(kernelPage, 1) == Status::Success;
	WriteResult(console, u8"kernel range rejects executable stack mappings",
		wxKernelRejected ? u8"PASS" : u8"FAIL");
	WriteResult(console, u8"kernel virtual-range mapping rejects cross-boundary index",
		boundaryRejected ? u8"PASS" : u8"FAIL");
	WriteResult(console, u8"duplicate kernel-page mapping rejected",
		duplicateMapRejected ? u8"PASS" : u8"FAIL");
	WriteResult(console, u8"kernel stack mapping and guard pages",
		kernelPageAccessible && lowerGuardUnmapped && upperGuardUnmapped ? u8"PASS" : u8"FAIL");
	WriteResult(console, u8"mapped kernel range cannot be reclaimed",
		mappedRangeProtected ? u8"PASS" : u8"FAIL");
	WriteResult(console, u8"supervisor kernel mapping shared across address spaces",
		rangeShared && sharedWriteVisible ? u8"PASS" : u8"FAIL");
	WriteResult(console, u8"kernel page unmap and range reclamation",
		kernelPageUnmapped && rangeReleased && kernelPageFreed ? u8"PASS" : u8"FAIL");
	WriteResult(console, u8"kernel mapping, guard pages, shared address-space visibility, and reclamation",
		wxKernelRejected && boundaryRejected && lowerGuardUnmapped && upperGuardUnmapped &&
		duplicateMapRejected && kernelPageAccessible && rangeShared && sharedWriteVisible && mappedRangeProtected &&
		kernelPageUnmapped && rangeReleased && kernelPageFreed ? u8"PASS" : u8"FAIL");
	passed = wxKernelRejected && boundaryRejected && duplicateMapRejected && lowerGuardUnmapped && upperGuardUnmapped &&
		kernelPageAccessible && rangeShared && sharedWriteVisible && mappedRangeProtected &&
		kernelPageUnmapped && rangeReleased && kernelPageFreed && passed;
	KernelVirtualRange reusedRange;
	const VirtualMemoryStatus reuseStatus = rangeReleased
		? VirtualMemoryManager::ReserveKernelVirtualRange(1, reusedRange) : VirtualMemoryStatus::InvalidParameters;
	const BOOLEAN rangeReused = reuseStatus == VirtualMemoryStatus::Success && reusedRange.IsValid() &&
		reusedRange.GetReservedBaseAddress() == reservedRangeBase;
	const VirtualMemoryStatus releaseReusedStatus = reusedRange.IsValid()
		? VirtualMemoryManager::ReleaseKernelVirtualRange(reusedRange) : VirtualMemoryStatus::InvalidParameters;
	WriteResult(console, u8"kernel virtual-range slot reclamation and reuse",
		rangeReused && releaseReusedStatus == VirtualMemoryStatus::Success ? u8"PASS" : u8"FAIL");
	passed = rangeReused && releaseReusedStatus == VirtualMemoryStatus::Success && passed;

	KernelStack stack;
	const BOOLEAN invalidStackParametersRejected =
		stack.Allocate(0) == KernelStackStatus::InvalidParameters &&
		stack.Allocate(VirtualMemoryPageSize, 24) == KernelStackStatus::InvalidParameters &&
		stack.Allocate(1023 * VirtualMemoryPageSize) == KernelStackStatus::InvalidParameters;
	const KernelStackStatus stackStatus = stack.Allocate(2 * VirtualMemoryPageSize + 1, 64);
	const UINT64 stackBase = stack.GetUsableBaseAddress();
	const UINT64 stackTop = stack.GetTopAddress();
	const BOOLEAN stackGeometry = stackStatus == KernelStackStatus::Success && stack.IsAllocated() &&
		invalidStackParametersRejected &&
		stack.GetRequestedSize() == 2 * VirtualMemoryPageSize + 1 &&
		stack.GetMappedSize() == 3 * VirtualMemoryPageSize && stack.GetAlignment() == 64 &&
		(stackTop & 63) == 0 && stackBase - stack.GetLowerGuardAddress() == VirtualMemoryPageSize &&
		stackTop == stack.GetUpperGuardAddress();
	WriteResult(console, u8"kernel stack allocation size, alignment and bounds",
		stackGeometry ? u8"PASS" : u8"FAIL");
	passed = stackGeometry && passed;
	UINT64 stackTranslation = 0;
	const VirtualMemoryStatus stackMapStatus = stackGeometry
		? VirtualMemoryManager::TranslateKernelAddress(stackBase, &stackTranslation)
		: VirtualMemoryStatus::InvalidParameters;
	const VirtualMemoryStatus stackLowerGuardStatus = stackGeometry
		? VirtualMemoryManager::TranslateKernelAddress(stack.GetLowerGuardAddress(), &stackTranslation)
		: VirtualMemoryStatus::InvalidParameters;
	const VirtualMemoryStatus stackUpperGuardStatus = stackGeometry
		? VirtualMemoryManager::TranslateKernelAddress(stackTop, &stackTranslation)
		: VirtualMemoryStatus::InvalidParameters;
	if (stackGeometry)
	{
		*reinterpret_cast<volatile UINT8*>(static_cast<UINTN>(stackBase)) = 0x5A;
		*reinterpret_cast<volatile UINT8*>(static_cast<UINTN>(stackTop - 1)) = 0xA5;
	}
	const BOOLEAN stackMappedAndGuarded = stackGeometry &&
		stackMapStatus == VirtualMemoryStatus::Success &&
		stackLowerGuardStatus == VirtualMemoryStatus::AddressNotMapped &&
		stackUpperGuardStatus == VirtualMemoryStatus::AddressNotMapped;
	WriteResult(console, u8"kernel stack pages mapped with unmapped guard pages",
		stackMappedAndGuarded ? u8"PASS" : u8"FAIL");
	passed = stackMappedAndGuarded && passed;
	const BOOLEAN stackPermissions = stackGeometry &&
		Kernel::System::Diagnostics::HasSupervisorWritableNxKernelStack(stackBase, stackTop);
	WriteResult(console, u8"kernel stack pages are supervisor writable and NX",
		stackPermissions ? u8"PASS" : u8"FAIL");
	passed = stackPermissions && passed;
	const BOOLEAN retained = stackGeometry && stack.RetainForExecutionContext() == KernelStackStatus::Success;
	const BOOLEAN activeReleaseRejected = retained &&
		stack.Release() == KernelStackStatus::ExecutionContextActive &&
		stack.GetExecutionContextReferenceCount() == 1;
	const BOOLEAN referenceReleased = retained &&
		stack.ReleaseExecutionContextReference() == KernelStackStatus::Success;
	const BOOLEAN stackReleased = stackGeometry && referenceReleased &&
		stack.Release() == KernelStackStatus::Success && !stack.HasResources();
	const VirtualMemoryStatus stackUnmappedStatus = stackReleased
		? VirtualMemoryManager::TranslateKernelAddress(stackBase, &stackTranslation)
		: VirtualMemoryStatus::InvalidParameters;
	const KernelStackStatus finalStackCleanupStatus = stack.GetExecutionContextReferenceCount() == 0
		? stack.Release() : KernelStackStatus::ExecutionContextActive;
	const BOOLEAN stackCleanupComplete = finalStackCleanupStatus == KernelStackStatus::Success &&
		!stack.HasResources();
	WriteResult(console, u8"active execution context prevents stack reclamation",
		activeReleaseRejected && stackReleased &&
		stackUnmappedStatus == VirtualMemoryStatus::AddressNotMapped && stackCleanupComplete
		? u8"PASS" : u8"FAIL");
	passed = activeReleaseRejected && stackReleased &&
		stackUnmappedStatus == VirtualMemoryStatus::AddressNotMapped && stackCleanupComplete && passed;
	passed = Kernel::System::Diagnostics::RunKernelRangeReservationDiagnostics(console) && passed;
	passed = Kernel::System::Diagnostics::RunUserMemoryRangeDiagnostics(console) && passed;
	KernelStack partialFailureStack;
	const Status pageFailureInjectionStatus = PageAllocator::FailPageAllocationAfterForTesting(1);
	const KernelStackStatus partialFailureStatus = pageFailureInjectionStatus == Status::Success
		? partialFailureStack.Allocate(2 * VirtualMemoryPageSize) : KernelStackStatus::NotInitialized;
	PageAllocator::ClearPageAllocationFailureForTesting();
	const BOOLEAN partialFailureRolledBack = pageFailureInjectionStatus == Status::Success &&
		partialFailureStatus == KernelStackStatus::OutOfMemory && !partialFailureStack.HasResources();
	const KernelStackStatus partialFailureCleanupStatus = partialFailureStack.HasResources()
		? partialFailureStack.Release() : KernelStackStatus::Success;
	KernelStack recoveryStack;
	const KernelStackStatus recoveryAllocationStatus = recoveryStack.Allocate(2 * VirtualMemoryPageSize);
	const KernelStackStatus recoveryReleaseStatus = recoveryAllocationStatus == KernelStackStatus::Success
		? recoveryStack.Release() : KernelStackStatus::InvalidParameters;
	const BOOLEAN partialFailurePassed = partialFailureRolledBack &&
		partialFailureCleanupStatus == KernelStackStatus::Success &&
		recoveryAllocationStatus == KernelStackStatus::Success &&
		recoveryReleaseStatus == KernelStackStatus::Success && !recoveryStack.HasResources();
	WriteResult(console, u8"partial guarded stack allocation failure reclaims mappings and pages",
		partialFailurePassed ? u8"PASS" : u8"FAIL");
	passed = partialFailurePassed && passed;

	UserPage wxPage;
	const BOOLEAN wxAllocated = PageAllocator::AllocateUserPage(wxPage) == Status::Success;
	const VOID_PTR wxPageAddress = wxAllocated ? wxPage.GetAddress() : nullptr;
	const VirtualMemoryStatus wxStatus = wxAllocated
		? VirtualMemoryManager::MapUserPage(addressSpace, base, static_cast<UserPage&&>(wxPage),
			PagePermissions::Writable | PagePermissions::Executable) : VirtualMemoryStatus::OutOfMemory;
	const BOOLEAN wxRejected = wxAllocated && wxStatus == VirtualMemoryStatus::InvalidParameters;
	const BOOLEAN wxCleanup = wxStatus == VirtualMemoryStatus::Success
		? VirtualMemoryManager::UnmapUserPage(addressSpace, base) == VirtualMemoryStatus::Success
		: !wxAllocated || PageAllocator::FreePages(wxPageAddress, 1) == Status::Success;
	WriteResult(console, u8"W^X mapping rejection", wxRejected ? u8"PASS" : u8"FAIL");
	passed = wxRejected && wxCleanup && passed;

	UserPage userPage;
	const BOOLEAN userPageAllocated = PageAllocator::AllocateUserPage(userPage) == Status::Success;
	const VOID_PTR userPageAddress = userPageAllocated ? userPage.GetAddress() : nullptr;
	const UINT64 expectedPhysical = userPageAllocated ? userPage.GetPhysicalAddress() : 0;
	if (userPageAllocated)
		*static_cast<volatile UINT8*>(userPage.GetAddress()) = 0xA5;
	const VirtualMemoryStatus mapUserStatus = userPageAllocated
		? VirtualMemoryManager::MapUserPage(addressSpace, base, static_cast<UserPage&&>(userPage),
			PagePermissions::None) : VirtualMemoryStatus::OutOfMemory;
	const BOOLEAN userMapped = mapUserStatus == VirtualMemoryStatus::Success;
	if (userPageAllocated && !userMapped)
		passed = PageAllocator::FreePages(userPageAddress, 1) == Status::Success && passed;
	UINT64 translatedAddress = 0;
	const BOOLEAN translationMatches = userMapped && VirtualMemoryManager::TranslateUserAddress(
		addressSpace, base, &translatedAddress) == VirtualMemoryStatus::Success &&
		translatedAddress == expectedPhysical;
	const UINT64 kernelRootBeforeSwitch = VirtualMemoryManager::GetCurrentPageTableRoot();
	const VirtualMemoryStatus switchStatus = userMapped
		? VirtualMemoryManager::SwitchAddressSpace(addressSpace) : VirtualMemoryStatus::InvalidParameters;
	const UINT64 activeRoot = ReadCurrentPageTableRoot() & ~static_cast<UINT64>(0xFFF);
	const BOOLEAN switched = switchStatus == VirtualMemoryStatus::Success && activeRoot != 0 &&
		activeRoot != kernelRootBeforeSwitch && VirtualMemoryManager::GetCurrentPageTableRoot() == activeRoot;
	const BOOLEAN pageVisible = switched &&
		*reinterpret_cast<volatile const UINT8*>(static_cast<UINTN>(base)) == 0xA5;
	const BOOLEAN cr3Matches = switched &&
		activeRoot == VirtualMemoryManager::GetCurrentPageTableRoot();
	WriteResult(console, u8"user-page mapping and physical translation",
		translationMatches ? u8"PASS" : u8"FAIL");
	WriteResult(console, u8"address-space switch and mapped-page access",
		pageVisible && cr3Matches ? u8"PASS" : u8"FAIL");
	const VirtualMemoryStatus unmapUserStatus = userMapped
		? VirtualMemoryManager::UnmapUserPage(addressSpace, base) : VirtualMemoryStatus::InvalidParameters;
	const BOOLEAN staleTranslationRejected = unmapUserStatus == VirtualMemoryStatus::Success &&
		VirtualMemoryManager::TranslateUserAddress(addressSpace, base, &translatedAddress) ==
		VirtualMemoryStatus::AddressNotMapped;
	WriteResult(console, u8"active unmap and stale-translation rejection",
		staleTranslationRejected ? u8"PASS" : u8"FAIL");
	const BOOLEAN returnedToKernel = VirtualMemoryManager::SwitchToKernelAddressSpace() ==
		VirtualMemoryStatus::Success &&
		(ReadCurrentPageTableRoot() & ~static_cast<UINT64>(0xFFF)) ==
		VirtualMemoryManager::GetKernelPageTableRoot();
	const VirtualMemoryStatus destroyStatus = returnedToKernel
		? VirtualMemoryManager::DestroyAddressSpace(addressSpace) : VirtualMemoryStatus::AddressSpaceActive;
	const BOOLEAN addressSpaceDestroyed = destroyStatus == VirtualMemoryStatus::Success &&
		!addressSpace.IsInitialized();
	WriteResult(console, u8"kernel-root restore and address-space destroy",
		returnedToKernel && addressSpaceDestroyed ? u8"PASS" : u8"FAIL");
	WriteResult(console, u8"user mapping, translation, address-space switch, and cleanup",
		translationMatches && pageVisible && staleTranslationRejected && returnedToKernel && addressSpaceDestroyed
		? u8"PASS" : u8"FAIL");
	passed = translationMatches && pageVisible && staleTranslationRejected && returnedToKernel &&
		addressSpaceDestroyed && passed;

	const UINT64 kernelRoot = VirtualMemoryManager::GetKernelPageTableRoot();
	const UINT64 currentRoot = ReadCurrentPageTableRoot() & ~static_cast<UINT64>(0xFFF);
	const BOOLEAN rootHandoff = firmwareCr3 != 0 && firmwareCr3 != kernelRoot &&
		kernelRoot == currentRoot && VirtualMemoryManager::GetCurrentPageTableRoot() == currentRoot;
	WriteDiagnosticText(console, u8"[KTEST] CR3 firmware=");
	WriteDiagnosticHex64(console, firmwareCr3);
	WriteDiagnosticText(console, u8" kernel=");
	WriteDiagnosticHex64(console, kernelRoot);
	WriteDiagnosticText(console, u8"\r\n");
	WriteResult(console, u8"firmware-to-kernel CR3 handoff", rootHandoff ? u8"PASS" : u8"FAIL");
	return rootHandoff && passed;
}
}
#endif
