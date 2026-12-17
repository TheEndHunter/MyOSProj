#include "MemoryRangeDiagnostics.h"

#if defined(_DEBUG)
#include <LibCommon/CheckedArithmetic.h>
#include <KTest/KTest.h>
#include <System/Memory/PageAllocator.h>
#include <System/Memory/VirtualMemoryManager.h>

namespace Kernel::System::Diagnostics
{
using Kernel::System::KTest::WriteResult;

BOOLEAN RunKernelRangeReservationDiagnostics(Console& console)
{
	using namespace Kernel::Memory;
	constexpr UINTN RangeSlotCount = 256;
	constexpr UINTN RangeSlotPageCount = 1024;
	constexpr UINTN MaximumRangePageCount = RangeSlotPageCount - 2;
	constexpr UINT64 RangeSlotSize = static_cast<UINT64>(RangeSlotPageCount) * VirtualMemoryPageSize;

	KernelVirtualRange invalidRange;
	const BOOLEAN invalidSizesRejected =
		VirtualMemoryManager::ReserveKernelVirtualRange(0, invalidRange) ==
		VirtualMemoryStatus::InvalidParameters &&
		VirtualMemoryManager::ReserveKernelVirtualRange(MaximumRangePageCount + 1, invalidRange) ==
		VirtualMemoryStatus::InvalidParameters &&
		VirtualMemoryManager::ReserveKernelVirtualRange(static_cast<UINTN>(-1), invalidRange) ==
		VirtualMemoryStatus::InvalidParameters && !invalidRange.IsValid();
	WriteResult(console, u8"kernel virtual-range size overflow and boundary rejection",
		invalidSizesRejected ? u8"PASS" : u8"FAIL");

	static KernelVirtualRange adjacentRanges[RangeSlotCount]{};
	UINT64 adjacentBases[RangeSlotCount]{};
	UINTN adjacentCount = 0;
	BOOLEAN adjacentRangesDoNotOverlap = TRUE;
	BOOLEAN adjacentRangesFound = FALSE;
	while (adjacentCount < RangeSlotCount && !adjacentRangesFound)
	{
		const VirtualMemoryStatus reserveStatus = VirtualMemoryManager::ReserveKernelVirtualRange(
			MaximumRangePageCount, adjacentRanges[adjacentCount]);
		if (reserveStatus != VirtualMemoryStatus::Success)
			break;

		const UINT64 base = adjacentRanges[adjacentCount].GetReservedBaseAddress();
		UINT64 end = 0;
		if (!MyOS::Common::TryAdd(base, RangeSlotSize, end) ||
			adjacentRanges[adjacentCount].GetUpperGuardAddress() + VirtualMemoryPageSize != end)
			adjacentRangesDoNotOverlap = FALSE;
		for (UINTN index = 0; index < adjacentCount; ++index)
		{
			UINT64 otherEnd = 0;
			if (!MyOS::Common::TryAdd(adjacentBases[index], RangeSlotSize, otherEnd))
				adjacentRangesDoNotOverlap = FALSE;
			if (base < otherEnd && adjacentBases[index] < end)
				adjacentRangesDoNotOverlap = FALSE;
			if (base == otherEnd || adjacentBases[index] == end)
				adjacentRangesFound = TRUE;
		}
		adjacentBases[adjacentCount++] = base;
	}
	BOOLEAN adjacentRangesReleased = TRUE;
	for (UINTN index = 0; index < adjacentCount; ++index)
	{
		const VirtualMemoryStatus releaseStatus =
			VirtualMemoryManager::ReleaseKernelVirtualRange(adjacentRanges[index]);
		adjacentRangesReleased = releaseStatus == VirtualMemoryStatus::Success &&
			!adjacentRanges[index].IsValid() && adjacentRangesReleased;
	}
	const BOOLEAN adjacentRangeTestPassed = adjacentRangesFound && adjacentRangesDoNotOverlap &&
		adjacentRangesReleased;
	WriteResult(console, u8"adjacent full-slot reservations remain disjoint",
		adjacentRangeTestPassed ? u8"PASS" : u8"FAIL");

	static KernelVirtualRange capacityRanges[RangeSlotCount]{};
	UINT64 capacityBases[RangeSlotCount]{};
	UINTN capacityCount = 0;
	while (capacityCount < RangeSlotCount)
	{
		const VirtualMemoryStatus reserveStatus =
			VirtualMemoryManager::ReserveKernelVirtualRange(1, capacityRanges[capacityCount]);
		if (reserveStatus != VirtualMemoryStatus::Success)
			break;
		capacityBases[capacityCount] = capacityRanges[capacityCount].GetReservedBaseAddress();
		++capacityCount;
	}
	KernelVirtualRange capacityProbe;
	const VirtualMemoryStatus capacityStatus = VirtualMemoryManager::ReserveKernelVirtualRange(1, capacityProbe);
	BOOLEAN capacityStateUnchanged = capacityCount != 0 &&
		capacityStatus == VirtualMemoryStatus::KernelRangeUnavailable && !capacityProbe.IsValid();
	for (UINTN index = 0; index < capacityCount; ++index)
		capacityStateUnchanged = capacityRanges[index].IsValid() &&
			capacityRanges[index].GetReservedBaseAddress() == capacityBases[index] && capacityStateUnchanged;
	BOOLEAN capacityRangesReleased = TRUE;
	for (UINTN index = 0; index < capacityCount; ++index)
	{
		const VirtualMemoryStatus releaseStatus =
			VirtualMemoryManager::ReleaseKernelVirtualRange(capacityRanges[index]);
		capacityRangesReleased = releaseStatus == VirtualMemoryStatus::Success &&
			!capacityRanges[index].IsValid() && capacityRangesReleased;
	}
	KernelVirtualRange recoveredRange;
	const VirtualMemoryStatus recoveredReserveStatus = capacityRangesReleased
		? VirtualMemoryManager::ReserveKernelVirtualRange(1, recoveredRange)
		: VirtualMemoryStatus::InvalidParameters;
	const BOOLEAN recoveredReserved = recoveredReserveStatus == VirtualMemoryStatus::Success &&
		recoveredRange.IsValid();
	const VirtualMemoryStatus recoveredReleaseStatus = recoveredRange.IsValid()
		? VirtualMemoryManager::ReleaseKernelVirtualRange(recoveredRange)
		: VirtualMemoryStatus::InvalidParameters;
	const BOOLEAN capacityRecovered = recoveredReserved &&
		recoveredReleaseStatus == VirtualMemoryStatus::Success && !recoveredRange.IsValid();
	const BOOLEAN capacityRollbackPassed = capacityStateUnchanged && capacityRangesReleased && capacityRecovered;
	WriteResult(console, u8"kernel virtual-range capacity failure rolls back cleanly",
		capacityRollbackPassed ? u8"PASS" : u8"FAIL");

	KernelVirtualRange staleRange;
	const BOOLEAN staleReserved = VirtualMemoryManager::ReserveKernelVirtualRange(1, staleRange) ==
		VirtualMemoryStatus::Success && staleRange.IsValid();
	const UINT64 staleBase = staleReserved ? staleRange.GetReservedBaseAddress() : 0;
	const BOOLEAN staleReleased = staleReserved && VirtualMemoryManager::ReleaseKernelVirtualRange(staleRange) ==
		VirtualMemoryStatus::Success;
	KernelVirtualRange replacementRange;
	const BOOLEAN replacementReserved = staleReleased && VirtualMemoryManager::ReserveKernelVirtualRange(
		1, replacementRange) == VirtualMemoryStatus::Success && replacementRange.IsValid() &&
		replacementRange.GetReservedBaseAddress() == staleBase;
	const BOOLEAN staleHandleRejected = replacementReserved &&
		VirtualMemoryManager::UnmapKernelPage(staleRange, 0) == VirtualMemoryStatus::InvalidParameters &&
		VirtualMemoryManager::ReleaseKernelVirtualRange(staleRange) == VirtualMemoryStatus::InvalidParameters &&
		replacementRange.IsValid();
	const BOOLEAN replacementReleased = replacementReserved &&
		VirtualMemoryManager::ReleaseKernelVirtualRange(replacementRange) == VirtualMemoryStatus::Success;
	const BOOLEAN staleReusePassed = replacementReserved && staleHandleRejected && replacementReleased;
	WriteResult(console, u8"stale kernel virtual-range handle rejected after slot reuse",
		staleReusePassed ? u8"PASS" : u8"FAIL");

	return invalidSizesRejected && adjacentRangeTestPassed && capacityRollbackPassed && staleReusePassed;
}

BOOLEAN RunUserMemoryRangeDiagnostics(Console& console)
{
	using namespace Kernel::Memory;
	AddressSpace addressSpace;
	const BOOLEAN addressSpaceCreated = VirtualMemoryManager::CreateAddressSpace(addressSpace) ==
		VirtualMemoryStatus::Success;
	if (!addressSpaceCreated)
	{
		WriteResult(console, u8"user memory range address-space setup", u8"FAIL");
		return FALSE;
	}

	const UINT64 baseAddress = addressSpace.GetUserAddressBase();
	const UINTN logicalSizeBytes = VirtualMemoryPageSize + 1;
	const UINTN roundedSizeBytes = VirtualMemoryPageSize * 2;
	UserMemoryRange range;
	const BOOLEAN failureInjectionArmed = PageAllocator::FailUserPageAllocationAfterForTesting(1) ==
		Status::Success;
	const VirtualMemoryStatus injectedCommitStatus = failureInjectionArmed
		? VirtualMemoryManager::CommitUserRange(addressSpace, baseAddress, logicalSizeBytes,
			PagePermissions::Writable, range)
		: VirtualMemoryStatus::InvalidParameters;
	PageAllocator::ClearUserPageAllocationFailureForTesting();
	UINT64 firstPhysicalAddress = 0;
	UINT64 secondPhysicalAddress = 0;
	const BOOLEAN partialPrefixMapped = range.IsValid() &&
		VirtualMemoryManager::TranslateUserAddress(addressSpace, baseAddress, &firstPhysicalAddress) ==
		VirtualMemoryStatus::Success &&
		VirtualMemoryManager::TranslateUserAddress(addressSpace,
			baseAddress + VirtualMemoryPageSize, &secondPhysicalAddress) ==
		VirtualMemoryStatus::AddressNotMapped;
	const BOOLEAN retryableFailurePassed = failureInjectionArmed &&
		injectedCommitStatus == VirtualMemoryStatus::OutOfMemory && partialPrefixMapped &&
		range.GetLogicalSizeBytes() == logicalSizeBytes && range.GetRoundedSizeBytes() == roundedSizeBytes &&
		range.GetPageCount() == 2 && range.GetCommittedPageCount() == 1;
	WriteResult(console, u8"user memory commit failure retains retryable prefix",
		retryableFailurePassed ? u8"PASS" : u8"FAIL");

	const VirtualMemoryStatus retryCommitStatus = retryableFailurePassed
		? VirtualMemoryManager::CommitUserRange(addressSpace, baseAddress, logicalSizeBytes,
			PagePermissions::Writable, range)
		: VirtualMemoryStatus::InvalidParameters;
	const BOOLEAN committed = retryCommitStatus == VirtualMemoryStatus::Success &&
		range.GetCommittedPageCount() == range.GetPageCount();
	const BOOLEAN writableRangeValidated = committed && VirtualMemoryManager::ValidateUserRange(
		addressSpace, range, PagePermissions::Writable) == VirtualMemoryStatus::Success;
	AddressSpace foreignAddressSpace;
	const VirtualMemoryStatus foreignAddressSpaceStatus = VirtualMemoryManager::CreateAddressSpace(
		foreignAddressSpace);
	const BOOLEAN foreignRangeRejected = foreignAddressSpaceStatus == VirtualMemoryStatus::Success &&
		VirtualMemoryManager::ValidateUserRange(foreignAddressSpace, range,
			PagePermissions::Writable) == VirtualMemoryStatus::InvalidParameters;
	const VirtualMemoryStatus foreignAddressSpaceCleanupStatus = foreignAddressSpace.IsInitialized()
		? VirtualMemoryManager::DestroyAddressSpace(foreignAddressSpace)
		: VirtualMemoryStatus::Success;
	UINT64 committedFirstPhysicalAddress = 0;
	UINT64 committedSecondPhysicalAddress = 0;
	const BOOLEAN bothPagesTranslated = committed &&
		VirtualMemoryManager::TranslateUserAddress(addressSpace, baseAddress, &committedFirstPhysicalAddress) ==
		VirtualMemoryStatus::Success &&
		VirtualMemoryManager::TranslateUserAddress(addressSpace,
			baseAddress + VirtualMemoryPageSize, &committedSecondPhysicalAddress) ==
		VirtualMemoryStatus::Success;
	const BOOLEAN zeroFilled = bothPagesTranslated &&
		*reinterpret_cast<volatile const UINT8*>(static_cast<UINTN>(committedFirstPhysicalAddress)) == 0 &&
		*reinterpret_cast<volatile const UINT8*>(static_cast<UINTN>(committedSecondPhysicalAddress)) == 0;
	PagePermissions firstPermissions = PagePermissions::None;
	PagePermissions secondPermissions = PagePermissions::None;
	const BOOLEAN writablePermissions = bothPagesTranslated &&
		VirtualMemoryManager::GetUserPagePermissions(addressSpace, baseAddress, &firstPermissions) ==
		VirtualMemoryStatus::Success &&
		VirtualMemoryManager::GetUserPagePermissions(addressSpace,
			baseAddress + VirtualMemoryPageSize, &secondPermissions) == VirtualMemoryStatus::Success &&
		firstPermissions == PagePermissions::Writable && secondPermissions == PagePermissions::Writable;
	WriteResult(console, u8"user memory commit zero-fills pages and records logical size",
		committed && writableRangeValidated && zeroFilled && writablePermissions &&
		range.GetLogicalSizeBytes() == logicalSizeBytes &&
		range.GetRoundedSizeBytes() == roundedSizeBytes ? u8"PASS" : u8"FAIL");
	WriteResult(console, u8"user range validation enforces address-space ownership and committed permissions",
		writableRangeValidated && foreignRangeRejected &&
		foreignAddressSpaceCleanupStatus == VirtualMemoryStatus::Success ? u8"PASS" : u8"FAIL");

	UserMemoryRange writeExecuteRange;
	const VirtualMemoryStatus writeExecuteCommitStatus = VirtualMemoryManager::CommitUserRange(addressSpace,
		baseAddress + roundedSizeBytes * 2, 1, PagePermissions::Writable | PagePermissions::Executable,
		writeExecuteRange);
	const VirtualMemoryStatus readOnlyStatus = committed
		? VirtualMemoryManager::ProtectUserRange(addressSpace, range, PagePermissions::None)
		: VirtualMemoryStatus::InvalidParameters;
	const VirtualMemoryStatus writeExecuteProtectStatus = readOnlyStatus == VirtualMemoryStatus::Success
		? VirtualMemoryManager::ProtectUserRange(addressSpace, range,
			PagePermissions::Writable | PagePermissions::Executable)
		: VirtualMemoryStatus::InvalidParameters;
	firstPermissions = PagePermissions::Writable;
	secondPermissions = PagePermissions::Writable;
	const BOOLEAN writeExecuteRejected = writeExecuteCommitStatus == VirtualMemoryStatus::InvalidParameters &&
		!writeExecuteRange.IsValid() && writeExecuteProtectStatus == VirtualMemoryStatus::InvalidParameters &&
		VirtualMemoryManager::GetUserPagePermissions(addressSpace, baseAddress, &firstPermissions) ==
		VirtualMemoryStatus::Success &&
		VirtualMemoryManager::GetUserPagePermissions(addressSpace,
			baseAddress + VirtualMemoryPageSize, &secondPermissions) == VirtualMemoryStatus::Success &&
		firstPermissions == PagePermissions::None && secondPermissions == PagePermissions::None;
	WriteResult(console, u8"user memory commit and protection reject write+execute",
		writeExecuteRejected ? u8"PASS" : u8"FAIL");

	const VirtualMemoryStatus executableStatus = writeExecuteRejected
		? VirtualMemoryManager::ProtectUserRange(addressSpace, range, PagePermissions::Executable)
		: VirtualMemoryStatus::InvalidParameters;
	firstPermissions = PagePermissions::None;
	secondPermissions = PagePermissions::None;
	const BOOLEAN executablePermissions = executableStatus == VirtualMemoryStatus::Success &&
		VirtualMemoryManager::GetUserPagePermissions(addressSpace, baseAddress, &firstPermissions) ==
		VirtualMemoryStatus::Success &&
		VirtualMemoryManager::GetUserPagePermissions(addressSpace,
			baseAddress + VirtualMemoryPageSize, &secondPermissions) == VirtualMemoryStatus::Success &&
		firstPermissions == PagePermissions::Executable && secondPermissions == PagePermissions::Executable;
	const BOOLEAN staleWritablePermissionRejected = executablePermissions &&
		VirtualMemoryManager::ValidateUserRange(addressSpace, range, PagePermissions::Writable) ==
			VirtualMemoryStatus::InvalidParameters;
	if (bothPagesTranslated)
	{
		*reinterpret_cast<volatile UINT8*>(static_cast<UINTN>(committedFirstPhysicalAddress)) = 0xA5;
		*reinterpret_cast<volatile UINT8*>(static_cast<UINTN>(committedSecondPhysicalAddress)) = 0x5A;
	}

	const VirtualMemoryStatus decommitStatus = range.IsValid()
		? VirtualMemoryManager::DecommitUserRange(addressSpace, range)
		: VirtualMemoryStatus::InvalidParameters;
	UINT64 unmappedPhysicalAddress = 0;
	const BOOLEAN decommitted = decommitStatus == VirtualMemoryStatus::Success && !range.IsValid() &&
		VirtualMemoryManager::TranslateUserAddress(addressSpace, baseAddress, &unmappedPhysicalAddress) ==
		VirtualMemoryStatus::AddressNotMapped &&
		VirtualMemoryManager::TranslateUserAddress(addressSpace,
			baseAddress + VirtualMemoryPageSize, &unmappedPhysicalAddress) == VirtualMemoryStatus::AddressNotMapped;
	const VirtualMemoryStatus recommitStatus = decommitted
		? VirtualMemoryManager::CommitUserRange(addressSpace, baseAddress, logicalSizeBytes,
			PagePermissions::Writable, range)
		: VirtualMemoryStatus::InvalidParameters;
	UINT64 recommittedFirstPhysicalAddress = 0;
	UINT64 recommittedSecondPhysicalAddress = 0;
	const BOOLEAN recommittedPagesMapped = recommitStatus == VirtualMemoryStatus::Success &&
		VirtualMemoryManager::TranslateUserAddress(addressSpace, baseAddress, &recommittedFirstPhysicalAddress) ==
		VirtualMemoryStatus::Success &&
		VirtualMemoryManager::TranslateUserAddress(addressSpace,
			baseAddress + VirtualMemoryPageSize, &recommittedSecondPhysicalAddress) == VirtualMemoryStatus::Success;
	const BOOLEAN recommitZeroFilled = recommittedPagesMapped &&
		*reinterpret_cast<volatile const UINT8*>(static_cast<UINTN>(recommittedFirstPhysicalAddress)) == 0 &&
		*reinterpret_cast<volatile const UINT8*>(static_cast<UINTN>(recommittedSecondPhysicalAddress)) == 0;
	WriteResult(console, u8"user memory decommit and recommit returns zeroed pages",
		decommitted && recommittedPagesMapped && recommitZeroFilled ? u8"PASS" : u8"FAIL");

	const VirtualMemoryStatus finalDecommitStatus = range.IsValid()
		? VirtualMemoryManager::DecommitUserRange(addressSpace, range)
		: VirtualMemoryStatus::Success;
	const VirtualMemoryStatus destroyStatus = finalDecommitStatus == VirtualMemoryStatus::Success
		? VirtualMemoryManager::DestroyAddressSpace(addressSpace)
		: finalDecommitStatus;
	const BOOLEAN cleanupPassed = destroyStatus == VirtualMemoryStatus::Success && !addressSpace.IsInitialized();
	WriteResult(console, u8"user memory range test cleanup", cleanupPassed ? u8"PASS" : u8"FAIL");

	return retryableFailurePassed && committed && writableRangeValidated && foreignRangeRejected &&
		foreignAddressSpaceCleanupStatus == VirtualMemoryStatus::Success && zeroFilled && writablePermissions &&
		writeExecuteRejected && staleWritablePermissionRejected &&
		executablePermissions && decommitted && recommittedPagesMapped && recommitZeroFilled && cleanupPassed;
}


}
#endif
