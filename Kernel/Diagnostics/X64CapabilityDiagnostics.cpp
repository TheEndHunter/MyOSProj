#include "X64CapabilityDiagnostics.h"

#if defined(_DEBUG) && (defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64))
#include <System/Architecture/CpuArchitecture.h>
#include <System/MemoryManagement/Allocator.h>
#include <System/Processes/ProcessManager.h>
#include <System/Processes/SecurityManager.h>
#include <System/Time/KernelClock.h>
#include <KTest/KTest.h>
#include <System/Memory/VirtualMemoryManager.h>

namespace Kernel::System::Diagnostics
{
using Kernel::System::KTest::WriteResult;

namespace
{
	Kernel::System::Processes::ProcessId g_capabilityDiagnosticProcessId = 0;
	UINT64 g_capabilityDiagnosticAddressA = 0;
	UINT64 g_capabilityDiagnosticAddressC = 0;
	UINT64 g_preparedContextSecondStackAddress = 0;

	BOOLEAN DiagnosticCapabilityPolicy(Kernel::System::Processes::ProcessId processId,
		const Kernel::System::Processes::CapabilityRequest& request, VOID_PTR)
	{
		using Kernel::System::Processes::CapabilityType;
		using Kernel::System::Processes::MemoryMapAccess;
		const UINT32 readAccess = static_cast<UINT32>(MemoryMapAccess::Read);
		return request.Type == CapabilityType::MemoryMap &&
			((processId == g_capabilityDiagnosticProcessId && request.AccessMask == readAccess &&
				(request.ResourceId == g_capabilityDiagnosticAddressA ||
					request.ResourceId == g_capabilityDiagnosticAddressC)) ||
			(request.ResourceId == g_capabilityDiagnosticAddressA &&
				request.AccessMask == (readAccess | static_cast<UINT32>(MemoryMapAccess::Execute))) ||
			(request.ResourceId == g_capabilityDiagnosticAddressC &&
				request.AccessMask == (readAccess | static_cast<UINT32>(MemoryMapAccess::Write))) ||
			(request.ResourceId == g_preparedContextSecondStackAddress &&
				request.AccessMask == (readAccess | static_cast<UINT32>(MemoryMapAccess::Write))));
	}
}

BOOLEAN RunCapabilityDiagnostics(Console& console, UINT64 userAddressBase)
{
	using namespace Kernel::System::Processes;
	using Kernel::System::Time::KernelClock;
	using Kernel::System::Time::MonotonicClockReading;
	using Kernel::System::Time::MonotonicClockStatus;
	constexpr UINT32 ReadAccess = static_cast<UINT32>(MemoryMapAccess::Read);
	MonotonicClockReading initialClock{};
	if (KernelClock::ReadMonotonicClock(&initialClock) != MonotonicClockStatus::Success ||
		initialClock.FrequencyHz == 0 || initialClock.FrequencyHz > ~static_cast<UINT64>(0) / 60 ||
		initialClock.Ticks > ~static_cast<UINT64>(0) - initialClock.FrequencyHz * 60)
	{
		WriteResult(console, u8"capability expiry clock available", u8"FAIL");
		return FALSE;
	}
	WriteResult(console, u8"capability expiry clock available", u8"PASS");
	const UINT64 longExpiryTicks = initialClock.Ticks + initialClock.FrequencyHz * 60;
	const CapabilityRequest requests[] = {
		{ CapabilityType::MemoryMap, userAddressBase + 0x1000, ReadAccess },
		{ CapabilityType::MemoryMap, userAddressBase + 0x2000, ReadAccess },
		{ CapabilityType::MemoryMap, userAddressBase + 0x3000, ReadAccess }
	};
	const ProcessCreateRequest createRequest = {
		ProcessEnvironment::UserMode, SyscallAbi::NativeMyOS, 0,
		0x4D4F534149414701ULL, requests, sizeof(requests) / sizeof(requests[0])
	};
	ProcessId processId = 0;
	const BOOLEAN processCreated = ProcessManager::Create(createRequest, &processId) == ProcessStatus::Success;
	WriteResult(console, u8"capability diagnostic process create", processCreated ? u8"PASS" : u8"FAIL");
	if (!processCreated)
		return FALSE;
	ProcessId otherProcessId = 0;
	const BOOLEAN otherProcessCreated = ProcessManager::Create(createRequest, &otherProcessId) ==
		ProcessStatus::Success;
	WriteResult(console, u8"second capability test process create",
		otherProcessCreated ? u8"PASS" : u8"FAIL");
	if (!otherProcessCreated)
	{
		ProcessManager::Destroy(processId);
		return FALSE;
	}

	g_capabilityDiagnosticProcessId = processId;
	g_capabilityDiagnosticAddressA = requests[0].ResourceId;
	g_capabilityDiagnosticAddressC = requests[2].ResourceId;
	g_preparedContextSecondStackAddress = userAddressBase + 0x4000;
	const BOOLEAN policyInstalled = SecurityManager::InstallCapabilityPolicy(
		DiagnosticCapabilityPolicy, nullptr) == SecurityStatus::Success;
	WriteResult(console, u8"scoped diagnostic authorization policy",
		policyInstalled ? u8"PASS" : u8"FAIL");
	Kernel::Memory::VirtualMemoryStatus memoryStatus =
		Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
	auto expectDeniedMap = [&](UINT64 address, Kernel::Memory::PagePermissions permissions) -> BOOLEAN
	{
		Kernel::Memory::UserPage page;
		if (Kernel::Memory::PageAllocator::AllocateUserPage(page) != Kernel::Memory::Status::Success)
			return FALSE;
		const VOID_PTR pageAddress = page.GetAddress();
		const ProcessStatus status = ProcessManager::MapUserPage(processId, address,
			static_cast<Kernel::Memory::UserPage&&>(page), permissions, &memoryStatus);
		const ProcessStatus cleanupStatus = status == ProcessStatus::Success
			? ProcessManager::UnmapUserPage(processId, address, &memoryStatus) : ProcessStatus::Success;
		const BOOLEAN pageClean = status == ProcessStatus::Success
			? cleanupStatus == ProcessStatus::Success
			: Kernel::Memory::PageAllocator::FreePages(pageAddress, 1) == Kernel::Memory::Status::Success;
		return status == ProcessStatus::CapabilityDenied && pageClean;
	};

	const BOOLEAN automaticGrantDenied = expectDeniedMap(requests[0].ResourceId,
		Kernel::Memory::PagePermissions::None);
	WriteResult(console, u8"requested capability is not auto-granted",
		automaticGrantDenied ? u8"PASS" : u8"FAIL");
	const SecurityStatus installStatus = policyInstalled ? SecurityStatus::Success : SecurityStatus::PolicyDenied;
	CapabilityGrantId exactGrantId = 0, expiredGrantId = 0;
	SecurityStatus accessGrantStatus = SecurityStatus::NotInitialized;
	SecurityStatus scopeGrantStatus = SecurityStatus::NotInitialized;
	BOOLEAN accessAndScopeDenied = FALSE;
	if (policyInstalled)
	{
		const CapabilityRequest excessiveAccess = { CapabilityType::MemoryMap, requests[0].ResourceId,
			ReadAccess | static_cast<UINT32>(MemoryMapAccess::Write) };
		accessGrantStatus = SecurityManager::GrantCapability(processId, excessiveAccess,
			longExpiryTicks, &exactGrantId);
		scopeGrantStatus = SecurityManager::GrantCapability(processId, requests[1],
			longExpiryTicks, &exactGrantId);
		accessAndScopeDenied = accessGrantStatus == SecurityStatus::CapabilityNotRequested &&
			scopeGrantStatus == SecurityStatus::PolicyDenied;
	}
	WriteResult(console, u8"unrequested access and other resource scope denied",
		accessAndScopeDenied ? u8"PASS" : u8"FAIL");
	const SecurityStatus grantStatus = policyInstalled
		? SecurityManager::GrantCapability(processId, requests[0], longExpiryTicks, &exactGrantId)
		: installStatus;
	Kernel::Memory::UserPage writePage;
	const BOOLEAN writePageAllocated = Kernel::Memory::PageAllocator::AllocateUserPage(writePage) ==
		Kernel::Memory::Status::Success;
	const ProcessStatus writeMapStatus = writePageAllocated
		? ProcessManager::MapUserPage(processId, requests[0].ResourceId,
			static_cast<Kernel::Memory::UserPage&&>(writePage), Kernel::Memory::PagePermissions::Writable,
			&memoryStatus) : ProcessStatus::AddressSpaceFailure;
	if (writeMapStatus == ProcessStatus::Success)
		ProcessManager::UnmapUserPage(processId, requests[0].ResourceId, &memoryStatus);
	const BOOLEAN writeDenied = grantStatus == SecurityStatus::Success && writePageAllocated &&
		writeMapStatus == ProcessStatus::CapabilityDenied;
	const BOOLEAN writePageReleased = !writePage.IsValid() ||
		writePage.Release() == Kernel::Memory::Status::Success;
	WriteResult(console, u8"read-only grant rejects writable mapping",
		writeDenied && writePageReleased ? u8"PASS" : u8"FAIL");
	const BOOLEAN otherScopeDenied = grantStatus == SecurityStatus::Success &&
		expectDeniedMap(requests[1].ResourceId, Kernel::Memory::PagePermissions::None);
	WriteResult(console, u8"grant does not authorize another requested address",
		otherScopeDenied ? u8"PASS" : u8"FAIL");

	Kernel::Memory::UserPage otherProcessPage;
	const BOOLEAN otherPageAllocated = Kernel::Memory::PageAllocator::AllocateUserPage(otherProcessPage) ==
		Kernel::Memory::Status::Success;
	const ProcessStatus otherProcessMapStatus = otherPageAllocated
		? ProcessManager::MapUserPage(otherProcessId, requests[0].ResourceId,
			static_cast<Kernel::Memory::UserPage&&>(otherProcessPage), Kernel::Memory::PagePermissions::None,
			&memoryStatus) : ProcessStatus::AddressSpaceFailure;
	const BOOLEAN otherProcessDenied = otherProcessMapStatus == ProcessStatus::CapabilityDenied;
	const BOOLEAN otherProcessPageReleased = !otherProcessPage.IsValid() ||
		otherProcessPage.Release() == Kernel::Memory::Status::Success;
	WriteResult(console, u8"grant does not authorize another process",
		otherProcessDenied && otherProcessPageReleased ? u8"PASS" : u8"FAIL");

	Kernel::Memory::UserPage mappedPage;
	const BOOLEAN mappedPageAllocated = Kernel::Memory::PageAllocator::AllocateUserPage(mappedPage) ==
		Kernel::Memory::Status::Success;
	const UINT64 expectedPhysical = mappedPageAllocated ? mappedPage.GetPhysicalAddress() : 0;
	const ProcessStatus mappedStatus = grantStatus == SecurityStatus::Success && mappedPageAllocated
		? ProcessManager::MapUserPage(processId, requests[0].ResourceId,
			static_cast<Kernel::Memory::UserPage&&>(mappedPage), Kernel::Memory::PagePermissions::None,
			&memoryStatus) : ProcessStatus::CapabilityDenied;
	if (mappedStatus == ProcessStatus::Success && mappedPage.IsValid())
		mappedPage.Release();
	UINT64 translatedPhysical = 0;
	const ProcessStatus translatedStatus = mappedStatus == ProcessStatus::Success
		? ProcessManager::TranslateUserAddress(processId, requests[0].ResourceId,
			&translatedPhysical, &memoryStatus) : ProcessStatus::AddressSpaceFailure;
	const BOOLEAN mappedAndTranslated = mappedStatus == ProcessStatus::Success &&
		translatedStatus == ProcessStatus::Success && translatedPhysical == expectedPhysical;
	if (mappedPage.IsValid())
		mappedPage.Release();
	const ProcessStatus unmapStatus = mappedAndTranslated
		? ProcessManager::UnmapUserPage(processId, requests[0].ResourceId, &memoryStatus)
		: ProcessStatus::AddressSpaceFailure;
	WriteResult(console, u8"authorized read-only mapping and unmapping",
		mappedAndTranslated && unmapStatus == ProcessStatus::Success ? u8"PASS" : u8"FAIL");

	const BOOLEAN revoked = grantStatus == SecurityStatus::Success &&
		SecurityManager::RevokeCapability(processId, exactGrantId) == SecurityStatus::Success;
	const BOOLEAN revokedGrantDenied = revoked && expectDeniedMap(requests[0].ResourceId,
		Kernel::Memory::PagePermissions::None);
	WriteResult(console, u8"revocation immediately denies subsequent mapping",
		revokedGrantDenied ? u8"PASS" : u8"FAIL");

	MonotonicClockReading expiryClock{};
	const BOOLEAN expiryClockReadable = KernelClock::ReadMonotonicClock(&expiryClock) ==
		MonotonicClockStatus::Success && expiryClock.FrequencyHz != 0;
	const UINT64 expiryDurationTicks = expiryClock.FrequencyHz / 10 == 0 ? 1 : expiryClock.FrequencyHz / 10;
	const BOOLEAN expiryClockAvailable = expiryClockReadable &&
		expiryClock.Ticks <= ~static_cast<UINT64>(0) - expiryDurationTicks;
	const UINT64 shortExpiryTicks = expiryClockAvailable ? expiryClock.Ticks + expiryDurationTicks : 0;
	const SecurityStatus expiredGrantStatus = policyInstalled && expiryClockAvailable
		? SecurityManager::GrantCapability(processId, requests[2], shortExpiryTicks, &expiredGrantId)
		: installStatus;
	BOOLEAN expiryReached = FALSE;
	Kernel::System::Architecture::CpuInterruptState expiryInterruptState{};
	const BOOLEAN interruptsMasked = expiredGrantStatus == SecurityStatus::Success &&
		Kernel::System::Architecture::CpuArchitecture::SaveAndDisableInterrupts(&expiryInterruptState) ==
		Kernel::System::Architecture::CpuArchitectureStatus::Success;
	if (interruptsMasked)
	{
		for (UINTN spin = 0; spin < 100000000 && !expiryReached; ++spin)
		{
			MonotonicClockReading currentClock{};
			if (KernelClock::ReadMonotonicClock(&currentClock) != MonotonicClockStatus::Success)
				break;
			expiryReached = currentClock.Ticks >= shortExpiryTicks;
		}
		if (Kernel::System::Architecture::CpuArchitecture::RestoreInterrupts(expiryInterruptState) !=
			Kernel::System::Architecture::CpuArchitectureStatus::Success)
			expiryReached = FALSE;
	}
	const BOOLEAN expiredDenied = interruptsMasked && expiryReached &&
		expectDeniedMap(requests[2].ResourceId, Kernel::Memory::PagePermissions::None);
	WriteResult(console, u8"capability expiry remains enforced after prolonged interrupt masking",
		expiredDenied ? u8"PASS" : u8"FAIL");

	g_capabilityDiagnosticProcessId = 0;
	const BOOLEAN destroyed = ProcessManager::Destroy(processId) == ProcessStatus::Success;
	WriteResult(console, u8"capability diagnostic process cleanup", destroyed ? u8"PASS" : u8"FAIL");
	const BOOLEAN otherProcessDestroyed = ProcessManager::Destroy(otherProcessId) == ProcessStatus::Success;
	WriteResult(console, u8"second capability test process cleanup",
		otherProcessDestroyed ? u8"PASS" : u8"FAIL");
	return automaticGrantDenied && policyInstalled && accessAndScopeDenied && writeDenied &&
		writePageReleased && otherScopeDenied && otherProcessDenied && otherProcessPageReleased &&
		mappedAndTranslated && unmapStatus == ProcessStatus::Success && revokedGrantDenied &&
		expiredDenied && destroyed && otherProcessDestroyed;
}
}
#endif
