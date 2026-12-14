#include "ARM64VirtualMemoryDiagnostics.h"

#if defined(_DEBUG) && defined(KERNEL_ARCH_ARM64)
#include <KTest/KTest.h>
#include <System/Memory/PageAllocator.h>
#include <System/Memory/VirtualMemoryManager.h>
#include "MemoryRangeDiagnostics.h"
#include "SchedulerStackDiagnostics.h"

namespace Kernel::System::Diagnostics
{
using Kernel::System::KTest::WriteResult;

BOOLEAN RunArm64VirtualMemoryDiagnostics(Console& console, UINT64* userAddressBase)
{
	using namespace Kernel::Memory;
	if (userAddressBase == nullptr)
		return FALSE;
	*userAddressBase = 0;
	AddressSpace firstAddressSpace;
	AddressSpace secondAddressSpace;
	const BOOLEAN firstCreated = VirtualMemoryManager::CreateAddressSpace(firstAddressSpace) ==
		VirtualMemoryStatus::Success;
	const BOOLEAN secondCreated = VirtualMemoryManager::CreateAddressSpace(secondAddressSpace) ==
		VirtualMemoryStatus::Success;
	UserPage firstPage;
	UserPage secondPage;
	const BOOLEAN firstPageAllocated = firstCreated && PageAllocator::AllocateUserPage(firstPage) == Status::Success;
	const BOOLEAN secondPageAllocated = secondCreated && PageAllocator::AllocateUserPage(secondPage) == Status::Success;
	const UINT64 firstPhysicalAddress = firstPageAllocated ? firstPage.GetPhysicalAddress() : 0;
	const UINT64 secondPhysicalAddress = secondPageAllocated ? secondPage.GetPhysicalAddress() : 0;
	if (firstPageAllocated) *static_cast<volatile UINT8*>(firstPage.GetAddress()) = 0x5A;
	if (secondPageAllocated) *static_cast<volatile UINT8*>(secondPage.GetAddress()) = 0xA5;
	const UINT64 firstBase = firstCreated ? firstAddressSpace.GetUserAddressBase() : 0;
	const UINT64 secondBase = secondCreated ? secondAddressSpace.GetUserAddressBase() : 0;
	if (firstCreated)
		*userAddressBase = firstBase;
	const VirtualMemoryStatus firstMapStatus = firstPageAllocated
		? VirtualMemoryManager::MapUserPage(firstAddressSpace, firstBase,
			static_cast<UserPage&&>(firstPage), PagePermissions::None) : VirtualMemoryStatus::OutOfMemory;
	const VirtualMemoryStatus secondMapStatus = secondPageAllocated
		? VirtualMemoryManager::MapUserPage(secondAddressSpace, secondBase,
			static_cast<UserPage&&>(secondPage), PagePermissions::None) : VirtualMemoryStatus::OutOfMemory;
	const BOOLEAN firstMapped = firstMapStatus == VirtualMemoryStatus::Success;
	const BOOLEAN secondMapped = secondMapStatus == VirtualMemoryStatus::Success;
	const BOOLEAN firstPageReleased = !firstPageAllocated || firstMapped || firstPage.Release() == Status::Success;
	const BOOLEAN secondPageReleased = !secondPageAllocated || secondMapped || secondPage.Release() == Status::Success;
	UINT64 translatedFirst = 0;
	UINT64 translatedSecond = 0;
	const BOOLEAN translationsIsolated = firstCreated && secondCreated && firstBase == secondBase &&
		firstMapped && secondMapped &&
		VirtualMemoryManager::TranslateUserAddress(firstAddressSpace, firstBase, &translatedFirst) ==
		VirtualMemoryStatus::Success && translatedFirst == firstPhysicalAddress &&
		VirtualMemoryManager::TranslateUserAddress(secondAddressSpace, secondBase, &translatedSecond) ==
		VirtualMemoryStatus::Success && translatedSecond == secondPhysicalAddress && translatedFirst != translatedSecond;
	const BOOLEAN firstSwitched = firstMapped && VirtualMemoryManager::SwitchAddressSpace(firstAddressSpace) ==
		VirtualMemoryStatus::Success;
	const BOOLEAN firstValueVisible = firstSwitched &&
		*reinterpret_cast<volatile const UINT8*>(static_cast<UINTN>(firstBase)) == 0x5A;
	const BOOLEAN secondSwitched = secondMapped && VirtualMemoryManager::SwitchAddressSpace(secondAddressSpace) ==
		VirtualMemoryStatus::Success;
	const BOOLEAN secondValueVisible = secondSwitched &&
		*reinterpret_cast<volatile const UINT8*>(static_cast<UINTN>(secondBase)) == 0xA5;
	const BOOLEAN returnedToKernel = VirtualMemoryManager::SwitchToKernelAddressSpace() == VirtualMemoryStatus::Success;
	const BOOLEAN firstUnmapped = firstMapped && returnedToKernel &&
		VirtualMemoryManager::UnmapUserPage(firstAddressSpace, firstBase) == VirtualMemoryStatus::Success;
	const BOOLEAN secondUnmapped = secondMapped && returnedToKernel &&
		VirtualMemoryManager::UnmapUserPage(secondAddressSpace, secondBase) == VirtualMemoryStatus::Success;
	if (firstPage.IsValid()) firstPage.Release();
	if (secondPage.IsValid()) secondPage.Release();
	const BOOLEAN firstDestroyed = firstCreated && returnedToKernel &&
		VirtualMemoryManager::DestroyAddressSpace(firstAddressSpace) == VirtualMemoryStatus::Success;
	const BOOLEAN secondDestroyed = secondCreated && returnedToKernel &&
		VirtualMemoryManager::DestroyAddressSpace(secondAddressSpace) == VirtualMemoryStatus::Success;
	const BOOLEAN userMappingsPassed = firstCreated && secondCreated && translationsIsolated &&
		firstValueVisible && secondValueVisible && firstPageReleased && secondPageReleased &&
		firstUnmapped && secondUnmapped && firstDestroyed && secondDestroyed;
	WriteResult(console, u8"40-bit user ranges isolate same-VA mappings", userMappingsPassed ? u8"PASS" : u8"FAIL");

	AddressSpace sharedAddressSpace;
	const BOOLEAN sharedCreated = VirtualMemoryManager::CreateAddressSpace(sharedAddressSpace) == VirtualMemoryStatus::Success;
	KernelVirtualRange kernelRange;
	const BOOLEAN rangeReserved = VirtualMemoryManager::ReserveKernelVirtualRange(1, kernelRange) ==
		VirtualMemoryStatus::Success && kernelRange.IsValid();
	VOID_PTR kernelPage = rangeReserved ? PageAllocator::AllocatePagesZeroed(1) : nullptr;
	const UINT64 kernelPhysicalAddress = static_cast<UINT64>(reinterpret_cast<UINTN>(kernelPage));
	const BOOLEAN kernelMapped = kernelPage != nullptr && VirtualMemoryManager::MapKernelPage(
		kernelRange, 0, kernelPhysicalAddress, PagePermissions::Writable) == VirtualMemoryStatus::Success;
	const BOOLEAN outOfRangeMappingRejected = kernelMapped && VirtualMemoryManager::MapKernelPage(
		kernelRange, 1, kernelPhysicalAddress, PagePermissions::Writable) == VirtualMemoryStatus::InvalidParameters;
	if (kernelMapped) *static_cast<volatile UINT8*>(kernelPage) = 0x5A;
	UINT64 translatedKernelAddress = 0;
	const BOOLEAN kernelTranslation = kernelMapped && VirtualMemoryManager::TranslateKernelAddress(
		kernelRange.GetUsableBaseAddress(), &translatedKernelAddress) == VirtualMemoryStatus::Success &&
		translatedKernelAddress == kernelPhysicalAddress;
	const BOOLEAN lowerGuardUnmapped = rangeReserved && VirtualMemoryManager::TranslateKernelAddress(
		kernelRange.GetReservedBaseAddress(), &translatedKernelAddress) == VirtualMemoryStatus::AddressNotMapped;
	const BOOLEAN upperGuardUnmapped = rangeReserved && VirtualMemoryManager::TranslateKernelAddress(
		kernelRange.GetUpperGuardAddress(), &translatedKernelAddress) == VirtualMemoryStatus::AddressNotMapped;
	const VirtualMemoryStatus releaseWhileMappedStatus = kernelMapped
		? VirtualMemoryManager::ReleaseKernelVirtualRange(kernelRange) : VirtualMemoryStatus::InvalidParameters;
	const BOOLEAN mappedRangeProtected = kernelMapped && releaseWhileMappedStatus == VirtualMemoryStatus::KernelRangeStillMapped;
	const BOOLEAN sharedSwitched = sharedCreated && VirtualMemoryManager::SwitchAddressSpace(sharedAddressSpace) == VirtualMemoryStatus::Success;
	const BOOLEAN sharedRead = sharedSwitched &&
		*reinterpret_cast<volatile const UINT8*>(static_cast<UINTN>(kernelRange.GetUsableBaseAddress())) == 0x5A;
	if (sharedRead) *reinterpret_cast<volatile UINT8*>(static_cast<UINTN>(kernelRange.GetUsableBaseAddress())) = 0xA5;
	const BOOLEAN sharedRootRestored = VirtualMemoryManager::SwitchToKernelAddressSpace() == VirtualMemoryStatus::Success;
	const BOOLEAN sharedWrite = sharedRootRestored && kernelMapped && *static_cast<volatile const UINT8*>(kernelPage) == 0xA5;
	const BOOLEAN sharedDestroyed = sharedCreated && sharedRootRestored &&
		VirtualMemoryManager::DestroyAddressSpace(sharedAddressSpace) == VirtualMemoryStatus::Success;
	const BOOLEAN kernelUnmapped = kernelMapped && VirtualMemoryManager::UnmapKernelPage(kernelRange, 0) == VirtualMemoryStatus::Success;
	const BOOLEAN rangeReleased = rangeReserved && (!kernelMapped || kernelUnmapped) &&
		VirtualMemoryManager::ReleaseKernelVirtualRange(kernelRange) == VirtualMemoryStatus::Success;
	const BOOLEAN kernelPageFreed = kernelPage != nullptr && (!kernelMapped || kernelUnmapped) &&
		PageAllocator::FreePages(kernelPage, 1) == Status::Success;
	const BOOLEAN sharedKernelMappingPassed = rangeReserved && kernelMapped && kernelTranslation &&
		outOfRangeMappingRejected && lowerGuardUnmapped && upperGuardUnmapped && mappedRangeProtected &&
		sharedRead && sharedWrite && sharedDestroyed && kernelUnmapped && rangeReleased && kernelPageFreed;
	WriteResult(console, u8"shared kernel mapping, translation, and guard pages",
		sharedKernelMappingPassed ? u8"PASS" : u8"FAIL");

	KernelStack stack;
	const BOOLEAN stackAllocated = stack.Allocate(2 * VirtualMemoryPageSize + 1, 64) == KernelStackStatus::Success && stack.IsAllocated();
	const UINT64 stackBase = stack.GetUsableBaseAddress();
	UINT64 translatedStackAddress = 0;
	const BOOLEAN stackMapping = stackAllocated && VirtualMemoryManager::TranslateKernelAddress(stackBase,
		&translatedStackAddress) == VirtualMemoryStatus::Success;
	const BOOLEAN stackGuards = stackAllocated && VirtualMemoryManager::TranslateKernelAddress(
		stack.GetLowerGuardAddress(), &translatedStackAddress) == VirtualMemoryStatus::AddressNotMapped &&
		VirtualMemoryManager::TranslateKernelAddress(stack.GetUpperGuardAddress(), &translatedStackAddress) == VirtualMemoryStatus::AddressNotMapped;
	const BOOLEAN stackPermissions = stackAllocated && Kernel::System::Diagnostics::HasSupervisorWritableNxKernelStack(
		stack.GetUsableBaseAddress(), stack.GetTopAddress());
	if (stackAllocated)
	{
		*reinterpret_cast<volatile UINT8*>(static_cast<UINTN>(stackBase)) = 0x5A;
		*reinterpret_cast<volatile UINT8*>(static_cast<UINTN>(stack.GetTopAddress() - 1)) = 0xA5;
	}
	const BOOLEAN stackReferenceRetained = stackAllocated && stack.RetainForExecutionContext() == KernelStackStatus::Success;
	const BOOLEAN activeStackReleaseRejected = stackReferenceRetained && stack.Release() == KernelStackStatus::ExecutionContextActive &&
		stack.GetExecutionContextReferenceCount() == 1;
	const BOOLEAN stackReferenceReleased = stackReferenceRetained && stack.ReleaseExecutionContextReference() == KernelStackStatus::Success;
	const BOOLEAN stackReleased = stackAllocated && stackReferenceReleased && stack.Release() == KernelStackStatus::Success;
	const BOOLEAN stackUnmapped = stackReleased && VirtualMemoryManager::TranslateKernelAddress(stackBase,
		&translatedStackAddress) == VirtualMemoryStatus::AddressNotMapped;
	const BOOLEAN stackCleanupComplete = stack.GetExecutionContextReferenceCount() == 0 && !stack.HasResources();
	const BOOLEAN guardedStackPassed = stackMapping && stackGuards && stackPermissions && activeStackReleaseRejected &&
		stackReleased && stackUnmapped && stackCleanupComplete;
	WriteResult(console, u8"guarded ARM64 stack permissions and execution lifetime",
		guardedStackPassed ? u8"PASS" : u8"FAIL");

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
	const BOOLEAN partialFailurePassed = partialFailureRolledBack && partialFailureCleanupStatus == KernelStackStatus::Success &&
		recoveryAllocationStatus == KernelStackStatus::Success && recoveryReleaseStatus == KernelStackStatus::Success &&
		!recoveryStack.HasResources();
	WriteResult(console, u8"partial guarded stack allocation failure reclaims mappings and pages",
		partialFailurePassed ? u8"PASS" : u8"FAIL");

	const BOOLEAN rangeReservationPassed = Kernel::System::Diagnostics::RunKernelRangeReservationDiagnostics(console);
	const BOOLEAN userMemoryRangePassed = Kernel::System::Diagnostics::RunUserMemoryRangeDiagnostics(console);
	return userMappingsPassed && sharedKernelMappingPassed && guardedStackPassed && partialFailurePassed &&
		rangeReservationPassed && userMemoryRangePassed;
}


}
#endif
