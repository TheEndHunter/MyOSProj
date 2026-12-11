// Kernel.cpp : This file contains the 'KrnlMain' function. Program execution begins and ends there.

#include "TypeDefs.h"
#include "Kernel.h"
#include "KTest/KTest.h"
#include<CRT/CRT_Stubs.h>
#include <LibCommon/CheckedArithmetic.h>
#include <System/Boot/BootInformation.h>
#include <System/Interrupts/InterruptDispatcher.h>
#include <System/Interrupts/InterruptArchitecture.h>
#include <System/Interrupts/ExceptionDispatcher.h>
#include <Graphics/RenderContext.h>
#include <System/KernelConsole.h>
#include <System/IO/KernelSerial.h>
#include <System/MemoryManagement/Allocator.h>
#include <System/MemoryManagement/MemFuncs.h>
#include <System/Memory/VirtualMemoryManager.h>
#include <System/MemoryManagement/GDT/GDT.h>
#include <System/Processes/ProcessManager.h>
#include <System/Processes/ThreadManager.h>
#include <System/Processes/SyscallDispatcher.h>
#include <System/Processes/SecurityManager.h>
#include <System/Architecture/CpuArchitecture.h>
#include <System/Architecture/CpuManager.h>
#include <System/Synchronization/Preemption.h>
#include <System/Time/KernelClock.h>
#include <System/IO/PciEcam.h>
#include <System/IO/Drivers/Ahci.h>
#include <System/IO/Drivers/AtaPio.h>
#include <System/IO/Partitions/Partitioning.h>	
#include <System/IO/FileSystems/FAT.h>
#include <System/IO/FileSystems/Ext.h>
#include <FileSystem/VirtualFileSystem.h>
#include "Diagnostics/StorageDiagnostics.h"

#if defined(_MSC_VER) && defined(CRT_FORMAT_PE)
#pragma section(".CRT$XIB", long, read)
#endif

#if defined(KERNEL_ARCH_X64) && (defined(MYOS_TEST_KERNEL_BREAKPOINT) || defined(_DEBUG))
extern "C" void CDECL TriggerKernelBreakpoint();
#endif
#if defined(KERNEL_ARCH_X64) && defined(MYOS_TEST_KERNEL_PAGE_FAULT)
extern "C" void CDECL TriggerKernelPageFault();
#endif
#if defined(KERNEL_ARCH_X64) && defined(MYOS_TEST_KERNEL_NMI_VECTOR)
extern "C" void CDECL TriggerKernelNmiVector();
#endif
#if defined(KERNEL_ARCH_X64) && defined(_DEBUG)

extern "C" UINT32 CDECL YieldForExtendedStateDiagnostic()
{
	return static_cast<UINT32>(Kernel::System::Processes::ThreadManager::Yield());
}
extern "C" UINT32 CDECL ClobberKernelExtendedStateDiagnosticCallback()
{
	ClobberKernelExtendedState();
	return 0;
}
#endif
#if defined(KERNEL_ARCH_ARM64)
extern "C" UINT64 VmmArm64ReadTcr();
extern "C" UINT32 CDECL Arm64RunExceptionFrameDiagnostic();
#if defined(_DEBUG)
extern "C" UINT32 CDECL Arm64RunKnownBreakpointDiagnostic();
#endif
#endif

#if defined(_DEBUG)
static UINT32 g_crtInitializationProbeCount = 0;
static UINT32 g_crtInitializationPhase = 0;
static BOOLEAN g_freestandingRuntimeDiagnosticsPassed = FALSE;
static BOOLEAN g_timedWaitDiagnosticsPassed = FALSE;

extern "C" int CDECL KernelCrtRecordPreinitializer()
{
	if (g_crtInitializationPhase != 0)
	{
		g_crtInitializationPhase = 3;
		return 1;
	}
	g_crtInitializationPhase = 1;
	return 0;
}

extern "C"
{
	CRT_ALLOCATE(".CRT$XIB") CRT_PIFV KernelCrtPreinitializerProbe = &KernelCrtRecordPreinitializer;
}

#if defined(_M_IX86)
#pragma comment(linker, "/include:_KernelCrtPreinitializerProbe")
#else
#pragma comment(linker, "/include:KernelCrtPreinitializerProbe")
#endif

struct CrtInitializationProbe
{
	CrtInitializationProbe()
	{
		++g_crtInitializationProbeCount;
		g_crtInitializationPhase = g_crtInitializationPhase == 1 ? 2 : 3;
	}
};

static CrtInitializationProbe g_crtInitializationProbe;
#endif

namespace
{
#if defined(KERNEL_ARCH_ARM64)
	Kernel::System::Interrupts::InterruptArchitectureStatus g_arm64InterruptBackendStatus =
		Kernel::System::Interrupts::InterruptArchitectureStatus::UnsupportedArchitecture;
	Kernel::System::Interrupts::InterruptArchitectureStatus g_arm64TimerBackendStatus =
		Kernel::System::Interrupts::InterruptArchitectureStatus::UnsupportedArchitecture;
#if defined(_DEBUG)
	BOOLEAN g_arm64ExceptionFrameDiagnosticPassed = FALSE;
	BOOLEAN g_arm64ExceptionStackDiagnosticPassed = FALSE;
	BOOLEAN g_arm64TimerInterruptDiagnosticPassed = FALSE;
#endif
#endif
#if defined(KERNEL_ARCH_X64)
	alignas(16) UINT8 g_ringTransitionStack[16 * 1024]{};
	alignas(16) UINT8 g_doubleFaultStack[16 * 1024]{};
	alignas(16) UINT8 g_nmiStack[16 * 1024]{};
	alignas(16) UINT8 g_machineCheckStack[16 * 1024]{};
	alignas(16) UINT8 g_pageFaultStack[16 * 1024]{};
	Kernel::Memory::KernelStack g_guardedRingTransitionStack;
	Kernel::Memory::KernelStack g_guardedDoubleFaultStack;
	Kernel::Memory::KernelStack g_guardedNmiStack;
	Kernel::Memory::KernelStack g_guardedMachineCheckStack;
	Kernel::Memory::KernelStack g_guardedPageFaultStack;
	BOOLEAN g_guardedEntryStacksConfigured = FALSE;
	constexpr UINTN GuardedEntryStackSize = 16 * 1024;
	constexpr UINTN GuardedEntryStackCount = 5;

	enum class GuardedEntryStackStatus : UINT8
	{
		Success,
		StackAllocationFailure,
		ContextReferenceFailure,
		CleanupFailure,
		InterruptStateFailure,
		DescriptorConfigurationFailure
	};

	Kernel::Memory::KernelStack** GetGuardedEntryStacks()
	{
		static Kernel::Memory::KernelStack* stacks[GuardedEntryStackCount] =
		{
			&g_guardedRingTransitionStack,
			&g_guardedDoubleFaultStack,
			&g_guardedNmiStack,
			&g_guardedMachineCheckStack,
			&g_guardedPageFaultStack
		};
		return stacks;
	}

	BOOLEAN ReleaseGuardedEntryStacks(UINTN stackCount)
	{
		Kernel::Memory::KernelStack** stacks = GetGuardedEntryStacks();
		BOOLEAN cleanupSucceeded = TRUE;
		while (stackCount != 0)
		{
			Kernel::Memory::KernelStack& stack = *stacks[--stackCount];
			if (stack.GetExecutionContextReferenceCount() != 0 &&
				stack.ReleaseExecutionContextReference() != Kernel::Memory::KernelStackStatus::Success)
			{
				cleanupSucceeded = FALSE;
				continue;
			}
			if (stack.Release() != Kernel::Memory::KernelStackStatus::Success)
				cleanupSucceeded = FALSE;
		}
		return cleanupSucceeded;
	}

	BOOLEAN RestoreBootstrapEntryStacks()
	{
		using Kernel::System::MemoryManagement::GDT::GDTStatus;
		BOOLEAN restored = Kernel::System::MemoryManagement::GDT::SetKernelStack(
			reinterpret_cast<UINTN>(g_ringTransitionStack + sizeof(g_ringTransitionStack))) == GDTStatus::Success;
		restored = Kernel::System::MemoryManagement::GDT::SetInterruptStack(1,
			reinterpret_cast<UINTN>(g_doubleFaultStack + sizeof(g_doubleFaultStack))) == GDTStatus::Success && restored;
		restored = Kernel::System::MemoryManagement::GDT::SetInterruptStack(2,
			reinterpret_cast<UINTN>(g_nmiStack + sizeof(g_nmiStack))) == GDTStatus::Success && restored;
		restored = Kernel::System::MemoryManagement::GDT::SetInterruptStack(3,
			reinterpret_cast<UINTN>(g_machineCheckStack + sizeof(g_machineCheckStack))) == GDTStatus::Success && restored;
		restored = Kernel::System::MemoryManagement::GDT::SetInterruptStack(4,
			reinterpret_cast<UINTN>(g_pageFaultStack + sizeof(g_pageFaultStack))) == GDTStatus::Success && restored;
		return restored;
	}

	GuardedEntryStackStatus InitializeGuardedEntryStacks()
	{
		if (g_guardedEntryStacksConfigured)
			return GuardedEntryStackStatus::Success;

		Kernel::Memory::KernelStack** stacks = GetGuardedEntryStacks();
		UINTN allocatedCount = 0;
		for (; allocatedCount < GuardedEntryStackCount; ++allocatedCount)
		{
			if (stacks[allocatedCount]->Allocate(GuardedEntryStackSize, 16) !=
				Kernel::Memory::KernelStackStatus::Success)
				return ReleaseGuardedEntryStacks(allocatedCount +
					(stacks[allocatedCount]->HasResources() ? 1 : 0))
				? GuardedEntryStackStatus::StackAllocationFailure
				: GuardedEntryStackStatus::CleanupFailure;
		}

		for (UINTN stackIndex = 0; stackIndex < GuardedEntryStackCount; ++stackIndex)
		{
			if (stacks[stackIndex]->RetainForExecutionContext() != Kernel::Memory::KernelStackStatus::Success)
				return ReleaseGuardedEntryStacks(allocatedCount)
				? GuardedEntryStackStatus::ContextReferenceFailure
				: GuardedEntryStackStatus::CleanupFailure;
		}

		Kernel::System::Architecture::CpuInterruptState savedInterruptState{};
		if (Kernel::System::Architecture::CpuArchitecture::SaveAndDisableInterrupts(&savedInterruptState) !=
			Kernel::System::Architecture::CpuArchitectureStatus::Success)
			return ReleaseGuardedEntryStacks(allocatedCount)
			? GuardedEntryStackStatus::InterruptStateFailure
			: GuardedEntryStackStatus::CleanupFailure;

		using Kernel::System::MemoryManagement::GDT::GDTStatus;
		BOOLEAN descriptorsConfigured = Kernel::System::MemoryManagement::GDT::SetKernelStack(
			static_cast<UINTN>(stacks[0]->GetTopAddress())) == GDTStatus::Success;
		for (UINTN stackIndex = 1; stackIndex < GuardedEntryStackCount; ++stackIndex)
			descriptorsConfigured = Kernel::System::MemoryManagement::GDT::SetInterruptStack(
				static_cast<UINT8>(stackIndex), static_cast<UINTN>(stacks[stackIndex]->GetTopAddress())) ==
			GDTStatus::Success && descriptorsConfigured;

		const BOOLEAN descriptorsRestored = descriptorsConfigured || RestoreBootstrapEntryStacks();
		const BOOLEAN interruptsRestored = Kernel::System::Architecture::CpuArchitecture::RestoreInterrupts(
			savedInterruptState) == Kernel::System::Architecture::CpuArchitectureStatus::Success;
		if (!descriptorsConfigured || !interruptsRestored)
		{
			if (!descriptorsRestored || !interruptsRestored)
				return GuardedEntryStackStatus::DescriptorConfigurationFailure;
			return ReleaseGuardedEntryStacks(allocatedCount)
				? GuardedEntryStackStatus::DescriptorConfigurationFailure
				: GuardedEntryStackStatus::CleanupFailure;
		}

		g_guardedEntryStacksConfigured = TRUE;
		return GuardedEntryStackStatus::Success;
	}

	BOOLEAN HasSupervisorWritableNxKernelStack(UINT64 baseAddress, UINT64 topAddress);

	BOOLEAN VerifyGuardedEntryStacks()
	{
		if (!g_guardedEntryStacksConfigured)
			return FALSE;
		Kernel::Memory::KernelStack** stacks = GetGuardedEntryStacks();
		UINTN stackTops[GuardedEntryStackCount]{};
		for (UINTN stackIndex = 0; stackIndex < GuardedEntryStackCount; ++stackIndex)
		{
			const Kernel::Memory::KernelStack& stack = *stacks[stackIndex];
			UINT64 expectedUsableBase = 0;
			if (!stack.IsAllocated() || stack.GetMappedSize() != GuardedEntryStackSize ||
				stack.GetExecutionContextReferenceCount() != 1 ||
				(stack.GetTopAddress() & 15) != 0 ||
				!MyOS::Common::TryAdd(stack.GetLowerGuardAddress(),
					Kernel::Memory::VirtualMemoryPageSize, expectedUsableBase) ||
				stack.GetUsableBaseAddress() != expectedUsableBase ||
				stack.GetTopAddress() <= stack.GetUsableBaseAddress() ||
				stack.GetTopAddress() - stack.GetUsableBaseAddress() != GuardedEntryStackSize ||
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
#if defined(_DEBUG)
		if (!Kernel::System::MemoryManagement::GDT::MatchesStackTopsForTesting(
			stackTops, GuardedEntryStackCount))
			return FALSE;
#endif
		return TRUE;
	}

#if defined(_DEBUG)
	BOOLEAN VerifyGuardedEntryStackAllocationRollback()
	{
		if (!Kernel::System::MemoryManagement::GDT::IsInitialized() ||
			!Kernel::System::MemoryManagement::GDT::IsLoaded())
			return FALSE;

		const UINTN bootstrapStackTops[GuardedEntryStackCount] =
		{
			reinterpret_cast<UINTN>(g_ringTransitionStack + sizeof(g_ringTransitionStack)),
			reinterpret_cast<UINTN>(g_doubleFaultStack + sizeof(g_doubleFaultStack)),
			reinterpret_cast<UINTN>(g_nmiStack + sizeof(g_nmiStack)),
			reinterpret_cast<UINTN>(g_machineCheckStack + sizeof(g_machineCheckStack)),
			reinterpret_cast<UINTN>(g_pageFaultStack + sizeof(g_pageFaultStack))
		};
		if (!Kernel::System::MemoryManagement::GDT::MatchesStackTopsForTesting(
			bootstrapStackTops, GuardedEntryStackCount))
			return FALSE;

		const Kernel::Memory::Status injectionStatus =
			Kernel::Memory::PageAllocator::FailPageAllocationAfterForTesting(1);
		if (injectionStatus != Kernel::Memory::Status::Success)
		{
			Kernel::Memory::PageAllocator::ClearPageAllocationFailureForTesting();
			return FALSE;
		}

		const GuardedEntryStackStatus initializationStatus = InitializeGuardedEntryStacks();
		Kernel::Memory::PageAllocator::ClearPageAllocationFailureForTesting();
		BOOLEAN allocationsRolledBack = !g_guardedEntryStacksConfigured;
		Kernel::Memory::KernelStack** stacks = GetGuardedEntryStacks();
		for (UINTN stackIndex = 0; stackIndex < GuardedEntryStackCount; ++stackIndex)
			allocationsRolledBack = allocationsRolledBack && !stacks[stackIndex]->HasResources() &&
				stacks[stackIndex]->GetExecutionContextReferenceCount() == 0;

		return initializationStatus == GuardedEntryStackStatus::StackAllocationFailure &&
			allocationsRolledBack && Kernel::System::MemoryManagement::GDT::MatchesStackTopsForTesting(
				bootstrapStackTops, GuardedEntryStackCount);
	}
#endif

#endif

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

#if defined(_DEBUG) && (defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64))
	void WriteDiagnosticText(Kernel::System::Console& console, const CHAR8* text);
	void WriteDiagnosticHex64(Kernel::System::Console& console, UINT64 value);
	void WriteDiagnosticResult(Kernel::System::Console& console, const CHAR8* name, const CHAR8* result);

	BOOLEAN RunSerialReceiveDiagnostics(Kernel::System::Console& console,
		Kernel::System::KernelSerialStatus serialInitializationStatus)
	{
		const CHAR8* unavailableResult = nullptr;
#if defined(KERNEL_ARCH_X64)
		unavailableResult = u8"SKIP (COM1 unavailable)";
#elif defined(KERNEL_ARCH_ARM64)
		unavailableResult = u8"SKIP (PL011 unavailable)";
#endif
		if (!Kernel::System::KernelSerial::IsInitialized() &&
			serialInitializationStatus == Kernel::System::KernelSerialStatus::UnsupportedDevice)
		{
			WriteDiagnosticResult(console,
				u8"serial polling receive capability, empty state, and input validation",
				unavailableResult);
			return TRUE;
		}

		BOOLEAN receiveSupported = FALSE;
		const auto receiveSupportStatus = Kernel::System::KernelSerial::IsReceiveSupported(&receiveSupported);
		if (receiveSupportStatus == Kernel::System::KernelSerialStatus::UnsupportedDevice && !receiveSupported)
		{
			WriteDiagnosticResult(console,
				u8"serial polling receive capability, empty state, and input validation",
				unavailableResult);
			return TRUE;
		}
		const auto receiveInitializeStatus = receiveSupportStatus ==
			Kernel::System::KernelSerialStatus::Success && receiveSupported
			? Kernel::System::KernelSerial::InitializeReceive() : receiveSupportStatus;
		UINT8 receivedByte = 0xA5;
		UINT8 receiveErrors = 0xFF;
		const auto emptyReadStatus = receiveInitializeStatus == Kernel::System::KernelSerialStatus::Success
			? Kernel::System::KernelSerial::TryReadByte(&receivedByte, &receiveErrors)
			: receiveInitializeStatus;
		UINTN zeroLengthRead = 1;
		UINTN invalidRead = 0;
		const auto zeroLengthStatus = Kernel::System::KernelSerial::Read(nullptr, 0, &zeroLengthRead);
		const auto invalidReadStatus = Kernel::System::KernelSerial::Read(nullptr, 1, &invalidRead);
		const auto invalidByteStatus = Kernel::System::KernelSerial::TryReadByte(nullptr);
		Kernel::System::KernelSerialCapabilities receiveCapabilities{};
		const auto capabilityStatus = Kernel::System::KernelSerial::GetCapabilities(&receiveCapabilities);
		const BOOLEAN passed = receiveInitializeStatus == Kernel::System::KernelSerialStatus::Success &&
			emptyReadStatus == Kernel::System::KernelSerialStatus::ReceiveBufferEmpty &&
			receivedByte == 0 && receiveErrors == 0 &&
			zeroLengthStatus == Kernel::System::KernelSerialStatus::Success && zeroLengthRead == 0 &&
			invalidReadStatus == Kernel::System::KernelSerialStatus::InvalidParameters &&
			invalidByteStatus == Kernel::System::KernelSerialStatus::InvalidParameters &&
			capabilityStatus == Kernel::System::KernelSerialStatus::Success &&
			receiveCapabilities.ReceiveSupported && receiveCapabilities.ReceiveEnabled &&
			receiveCapabilities.PollingSupported;
		WriteDiagnosticResult(console,
			u8"serial polling receive capability, empty state, and input validation",
			passed ? u8"PASS" : u8"FAIL");
		return passed;
	}

	BOOLEAN RunSchedulerStackAllocationRollbackDiagnostic(Kernel::System::Console& console)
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
		WriteDiagnosticResult(console, u8"scheduler stack allocation failure rolls back before retry",
			passed ? u8"PASS" : u8"FAIL");
		return passed;
	}

	BOOLEAN RunSchedulerStackOwnershipDiagnostic(Kernel::System::Console& console)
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
		WriteDiagnosticResult(console, u8"scheduler executes on guarded owned bootstrap stack",
			passed ? u8"PASS" : u8"FAIL");
		if (!passed)
		{
			WriteDiagnosticText(console, u8"[KTEST detail] scheduler bounds status/ref/guard/permissions/released=");
			WriteDiagnosticHex64(console, static_cast<UINT64>(boundsStatus));
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, bounds.StackExecutionContextReferences);
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, bounds.LowerGuardUnmapped && bounds.UpperGuardUnmapped);
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, bounds.SupervisorWritableNx);
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, bounds.ReleasedAfterReturn);
			WriteDiagnosticText(console, u8" addresses=");
			WriteDiagnosticHex64(console, bounds.StackLowerGuardAddress);
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, bounds.StackUsableBaseAddress);
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, bounds.StackTopAddress);
			WriteDiagnosticText(console, u8" observed=");
			WriteDiagnosticHex64(console, bounds.ObservedStackAddress);
			WriteDiagnosticText(console, u8"\r\n");
		}
		return passed;
	}
#endif

#if defined(_DEBUG)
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

	Kernel::IO::Pci::PciEcamRegion g_ecamRegions[32]{};
	Kernel::IO::Pci::PciDeviceIdentity g_pciDevices[128]{};
	constexpr UINTN MaximumPartitionAdapters = 32;
	constexpr UINTN MaximumMountedVolumes = 32;
	Kernel::IO::Partitions::PartitionBlockDevice g_partitionAdapters[MaximumPartitionAdapters]{};
	UINTN g_partitionAdapterCount = 0;
	UINT8 g_sectorZero[4096]{};
	UINTN g_nextMountIndex = 0;
	UINTN g_mountedVolumeIndices[MaximumMountedVolumes]{};
	UINTN g_mountedVolumeCount = 0;
	void WriteDecimal(Kernel::System::Console& console, UINTN value);

#if defined(KERNEL_ARCH_X64) && defined(_DEBUG)
	constexpr UINTN ExtendedStateDiagnosticVector = 0xF1;
	constexpr UINTN VfsDiagnosticEntryCapacity = 64;
	Kernel::FileSystem::VfsDirectoryEntry g_vfsDiagnosticEntries[VfsDiagnosticEntryCapacity]{};
	Kernel::FileSystem::VfsDirectoryEntry g_vfsDiagnosticNestedEntries[VfsDiagnosticEntryCapacity]{};
	volatile UINTN g_extendedStateInterruptCount = 0;
	BOOLEAN g_extendedStateDiagnosticsPassed = FALSE;
	BOOLEAN g_addressSpaceDiagnosticsPassed = FALSE;
	BOOLEAN g_capabilityDiagnosticsPassed = FALSE;
	BOOLEAN g_kernelClockDiagnosticsPassed = FALSE;
	BOOLEAN g_threadManagerDiagnosticsPassed = FALSE;
	BOOLEAN g_asyncPreemptionDiagnosticsPassed = FALSE;
	BOOLEAN g_ahciInterruptDiagnosticPassed = FALSE;
	BOOLEAN g_ahciInterruptDiagnosticExecuted = FALSE;
	BOOLEAN g_timerDiagnosticsPassed = FALSE;
	BOOLEAN g_interruptWaitDiagnosticsPassed = FALSE;
	BOOLEAN g_vfsDiagnosticsPassed = FALSE;
	BOOLEAN g_contextSwitchDiagnosticsPassed = FALSE;
	BOOLEAN g_irqSpinLockDiagnosticsPassed = FALSE;
	BOOLEAN g_syscallDiagnosticsPassed = FALSE;
	BOOLEAN g_exceptionDispatchDiagnosticsPassed = FALSE;
	BOOLEAN g_cpuTopologyDiagnosticsPassed = FALSE;
	BOOLEAN g_guardedEntryStackDiagnosticsPassed = FALSE;
	alignas(16) UINT8 g_contextSwitchStack[16 * 1024]{};
	alignas(64) Kernel::System::Architecture::CpuContextX64 g_contextSwitchContext{};
	alignas(64) Kernel::System::Architecture::CpuContextX64 g_contextSwitchReturnContext{};
	volatile UINTN g_contextSwitchDiagnosticPhase = 0;
	volatile BOOLEAN g_contextSwitchDiagnosticStackValid = FALSE;
	Kernel::System::Processes::ProcessId g_capabilityDiagnosticProcessId = 0;
	UINT64 g_capabilityDiagnosticAddressA = 0;
	UINT64 g_capabilityDiagnosticAddressC = 0;

	BOOLEAN DiagnosticCapabilityPolicy(Kernel::System::Processes::ProcessId processId,
		const Kernel::System::Processes::CapabilityRequest& request, VOID_PTR)
	{
		return processId == g_capabilityDiagnosticProcessId &&
			request.Type == Kernel::System::Processes::CapabilityType::MemoryMap &&
			request.AccessMask == static_cast<UINT32>(Kernel::System::Processes::MemoryMapAccess::Read) &&
			(request.ResourceId == g_capabilityDiagnosticAddressA ||
				request.ResourceId == g_capabilityDiagnosticAddressC);
	}

	void ExtendedStateDiagnosticHandler(UINTN, VOID_PTR, VOID_PTR)
{
		g_extendedStateInterruptCount = g_extendedStateInterruptCount + 1;
		ClobberKernelExtendedState();
	}

	struct ThreadExtendedStateDiagnosticState
	{
		UINT32 Results[2]{};
	};

	struct ThreadExtendedStateDiagnosticThreadArgument
	{
		ThreadExtendedStateDiagnosticState* State = nullptr;
		UINT32 Pattern = 0;
	};

	struct AsyncRegisterDiagnosticState
	{
		volatile UINT64 Counts[2]{};
		UINT64 RegisterResults[2]{};
		UINT64 SavedFlags[2]{};
		UINT64 PeerProgressAtFinish[2]{};
		UINT64 StackResults[2]{};
		UINT64 InitialFlags[2]{};
		volatile UINT64 Ready[2]{};
		UINT64 BarrierResults[2]{};
	};

	static_assert(__builtin_offsetof(AsyncRegisterDiagnosticState, RegisterResults) == 16);
	static_assert(__builtin_offsetof(AsyncRegisterDiagnosticState, SavedFlags) == 32);
	static_assert(__builtin_offsetof(AsyncRegisterDiagnosticState, PeerProgressAtFinish) == 48);
	static_assert(__builtin_offsetof(AsyncRegisterDiagnosticState, StackResults) == 64);
	static_assert(__builtin_offsetof(AsyncRegisterDiagnosticState, InitialFlags) == 80);
	static_assert(__builtin_offsetof(AsyncRegisterDiagnosticState, Ready) == 96);
	static_assert(__builtin_offsetof(AsyncRegisterDiagnosticState, BarrierResults) == 112);

	struct AsyncRegisterDiagnosticThreadArgument
	{
		AsyncRegisterDiagnosticState* State = nullptr;
		UINTN ThreadIndex = 0;
	};

	struct AsyncExtendedStateDiagnosticState
	{
		volatile UINT64 Progress[2]{};
		UINT64 PeerProgressAtFinish[2]{};
		volatile UINT64 Ready[2]{};
		volatile UINT64 Finished[2]{};
		UINT32 Results[2]{};
	};
	static_assert(__builtin_offsetof(AsyncExtendedStateDiagnosticState, Progress) == 0);
	static_assert(__builtin_offsetof(AsyncExtendedStateDiagnosticState, PeerProgressAtFinish) == 16);
	static_assert(__builtin_offsetof(AsyncExtendedStateDiagnosticState, Ready) == 32);
	static_assert(__builtin_offsetof(AsyncExtendedStateDiagnosticState, Finished) == 48);
	static_assert(__builtin_offsetof(AsyncExtendedStateDiagnosticState, Results) == 64);

	struct AsyncExtendedStateDiagnosticThreadArgument
	{
		AsyncExtendedStateDiagnosticState* State = nullptr;
		UINTN ThreadIndex = 0;
	};

	struct DeferredPreemptionDiagnosticState
	{
		volatile BOOLEAN PeerReady = FALSE;
		volatile BOOLEAN LockHeld = FALSE;
		volatile BOOLEAN LockEverHeld = FALSE;
		volatile BOOLEAN HolderDone = FALSE;
		volatile BOOLEAN HolderTimingPassed = FALSE;
		volatile BOOLEAN PeerTimedOut = FALSE;
		volatile UINT64 PeerProgress = 0;
		volatile UINT64 ProgressWhileHeld = 0;
		volatile UINT64 ProgressAfterRelease = 0;
	};

#if defined(KERNEL_ARCH_X64) && defined(_DEBUG)
	void ThreadExtendedStateDiagnosticEntry(VOID_PTR argument)
	{
		auto* threadArgument = static_cast<ThreadExtendedStateDiagnosticThreadArgument*>(argument);
		if (threadArgument == nullptr || threadArgument->State == nullptr ||
			threadArgument->Pattern == 0 || threadArgument->Pattern > 2)
			return;
		threadArgument->State->Results[threadArgument->Pattern - 1] =
			RunX64NonvolatileStatePattern(&YieldForExtendedStateDiagnostic);
	}

	BOOLEAN WaitForAsyncDiagnosticTimerTicks(UINT64 durationTicks)
	{
		UINT64 startTicks = 0;
		if (Kernel::System::Interrupts::InterruptArchitecture::ReadLocalTimerTicks(&startTicks) !=
			Kernel::System::Interrupts::InterruptArchitectureStatus::Success)
			return FALSE;

		UINT64 currentTicks = startTicks;
		for (UINTN spin = 0; spin < 100000000; ++spin)
		{
			if (Kernel::System::Interrupts::InterruptArchitecture::ReadLocalTimerTicks(&currentTicks) !=
				Kernel::System::Interrupts::InterruptArchitectureStatus::Success)
				return FALSE;
			if (currentTicks >= startTicks && currentTicks - startTicks >= durationTicks)
				return TRUE;
		}
		return FALSE;
	}

	void AsyncExtendedStateDiagnosticEntry(VOID_PTR argument)
	{
		auto* threadArgument = static_cast<AsyncExtendedStateDiagnosticThreadArgument*>(argument);
		if (threadArgument == nullptr || threadArgument->State == nullptr || threadArgument->ThreadIndex > 1)
			return;
		threadArgument->State->Results[threadArgument->ThreadIndex] =
			RunAsyncExtendedStateDiagnostic(threadArgument->State, threadArgument->ThreadIndex);
	}

	void AsyncRegisterDiagnosticEntry(VOID_PTR argument)
	{
		auto* threadArgument = static_cast<AsyncRegisterDiagnosticThreadArgument*>(argument);
		if (threadArgument == nullptr || threadArgument->State == nullptr || threadArgument->ThreadIndex > 1)
			return;
		threadArgument->State->InitialFlags[threadArgument->ThreadIndex] = ReadCpuFlagsX64();
		RunAsyncRegisterDiagnostic(threadArgument->State, threadArgument->ThreadIndex);
	}

	void DeferredPreemptionLockWait(VOID_PTR argument)
	{
		auto* state = static_cast<DeferredPreemptionDiagnosticState*>(argument);
		if (state == nullptr)
			return;
		state->LockHeld = TRUE;
		state->LockEverHeld = TRUE;
		state->HolderTimingPassed = WaitForAsyncDiagnosticTimerTicks(3);
		state->ProgressWhileHeld = state->PeerProgress;
		state->LockHeld = FALSE;
	}

	void DeferredPreemptionHolderDiagnosticEntry(VOID_PTR argument)
	{
		auto* state = static_cast<DeferredPreemptionDiagnosticState*>(argument);
		if (state == nullptr)
			return;
		for (UINTN spin = 0; spin < 100000000 && !state->PeerReady; ++spin)
			;
		if (!state->PeerReady)
		{
			state->HolderDone = TRUE;
			return;
		}

		const auto lockStatus = Kernel::System::Processes::ThreadManager::RunWithSpinLockForTesting(
			&DeferredPreemptionLockWait, state);
		if (lockStatus != Kernel::System::Processes::ThreadManagerStatus::Success)
		{
			state->HolderDone = TRUE;
			return;
		}

		UINT64 startTicks = 0;
		UINT64 currentTicks = 0;
		if (Kernel::System::Interrupts::InterruptArchitecture::ReadLocalTimerTicks(&startTicks) ==
			Kernel::System::Interrupts::InterruptArchitectureStatus::Success)
		{
			for (UINTN spin = 0; spin < 100000000 && state->PeerProgress == 0; ++spin)
			{
				if (Kernel::System::Interrupts::InterruptArchitecture::ReadLocalTimerTicks(&currentTicks) !=
					Kernel::System::Interrupts::InterruptArchitectureStatus::Success ||
					(currentTicks >= startTicks && currentTicks - startTicks >= 5))
					break;
			}
		}
		state->ProgressAfterRelease = state->PeerProgress;
		state->HolderDone = TRUE;
	}

	void DeferredPreemptionPeerDiagnosticEntry(VOID_PTR argument)
	{
		auto* state = static_cast<DeferredPreemptionDiagnosticState*>(argument);
		if (state == nullptr)
			return;
		state->PeerReady = TRUE;
		for (UINTN spin = 0; spin < 100000000 && !state->HolderDone; ++spin)
		{
			if (state->LockEverHeld && !state->LockHeld)
				++state->PeerProgress;
		}
		if (!state->HolderDone)
			state->PeerTimedOut = TRUE;
	}
#endif

	void CpuContextDiagnosticEntry(VOID_PTR)
	{
		UINT8 stackMarker = 0;
		const UINTN stackAddress = reinterpret_cast<UINTN>(&stackMarker);
		const UINTN stackStart = reinterpret_cast<UINTN>(g_contextSwitchStack);
		g_contextSwitchDiagnosticStackValid = stackAddress >= stackStart &&
			stackAddress - stackStart < sizeof(g_contextSwitchStack);
		g_contextSwitchDiagnosticPhase = 1;
		if (Kernel::System::Architecture::CpuArchitecture::SwitchContext(
			&g_contextSwitchContext, &g_contextSwitchReturnContext) !=
			Kernel::System::Architecture::CpuArchitectureStatus::Success)
		{
			g_contextSwitchDiagnosticPhase = 3;
			return;
		}
		g_contextSwitchDiagnosticPhase = 2;
	}

	void IrqLockDiagnosticHandler(UINTN, VOID_PTR, VOID_PTR)
	{}

	struct ThreadManagerDiagnosticState
	{
		UINTN EntryCount = 0;
		UINTN ResumeCount = 0;
		Kernel::System::Processes::ThreadManagerStatus YieldStatus =
			Kernel::System::Processes::ThreadManagerStatus::InvalidState;
	};

	void CooperativeThreadDiagnosticEntry(VOID_PTR argument)
	{
		auto* state = static_cast<ThreadManagerDiagnosticState*>(argument);
		if (state == nullptr)
			return;
		++state->EntryCount;
		state->YieldStatus = Kernel::System::Processes::ThreadManager::Yield();
		++state->ResumeCount;
	}

	struct ThreadEventDiagnosticState
	{
		Kernel::System::Processes::KernelEvent* Event = nullptr;
		Kernel::System::Processes::KernelThreadId WaiterIds[2]{};
		UINTN WaiterCount = 0;
		Kernel::System::Processes::ThreadManagerStatus WaitStatus =
			Kernel::System::Processes::ThreadManagerStatus::InvalidState;
		Kernel::System::Processes::ThreadManagerStatus SignalStatus =
			Kernel::System::Processes::ThreadManagerStatus::InvalidState;
		Kernel::System::Processes::ThreadManagerStatus QueryStatus =
			Kernel::System::Processes::ThreadManagerStatus::InvalidState;
		UINTN CompletedWaits = 0;
	};

	void ThreadEventWaitDiagnosticEntry(VOID_PTR argument)
	{
		auto* state = static_cast<ThreadEventDiagnosticState*>(argument);
		if (state == nullptr || state->Event == nullptr)
			return;
		state->WaitStatus = Kernel::System::Processes::ThreadManager::WaitForEvent(*state->Event);
		if (state->WaitStatus == Kernel::System::Processes::ThreadManagerStatus::Success)
			++state->CompletedWaits;
	}

	void ThreadEventSignalDiagnosticEntry(VOID_PTR argument)
	{
		auto* state = static_cast<ThreadEventDiagnosticState*>(argument);
		if (state == nullptr || state->Event == nullptr || state->WaiterCount == 0)
			return;
		for (UINTN waiterIndex = 0; waiterIndex < state->WaiterCount; ++waiterIndex)
		{
			for (;;)
			{
				Kernel::System::Processes::KernelThreadInformation information{};
				state->QueryStatus = Kernel::System::Processes::ThreadManager::GetInformation(
					state->WaiterIds[waiterIndex], &information);
				if (state->QueryStatus != Kernel::System::Processes::ThreadManagerStatus::Success)
					return;
				if (information.State == Kernel::System::Processes::KernelThreadState::Blocked)
					break;
				state->QueryStatus = Kernel::System::Processes::ThreadManager::Yield();
				if (state->QueryStatus != Kernel::System::Processes::ThreadManagerStatus::Success)
					return;
			}
		}
		state->SignalStatus = Kernel::System::Processes::ThreadManager::SignalEvent(*state->Event);
	}

	struct DurationWaitDiagnosticState
	{
		Kernel::System::Processes::KernelEvent* Event = nullptr;
		UINT64 DurationMilliseconds = 0;
		UINT64 StartTicks = 0;
		UINT64 EndTicks = 0;
		UINT64 FrequencyHz = 0;
		Kernel::System::Processes::ThreadManagerStatus WaitStatus =
			Kernel::System::Processes::ThreadManagerStatus::InvalidState;
		BOOLEAN StartClockAvailable = FALSE;
		BOOLEAN EndClockAvailable = FALSE;
	};

	void DurationWaitDiagnosticEntry(VOID_PTR argument)
	{
		auto* state = static_cast<DurationWaitDiagnosticState*>(argument);
		if (state == nullptr)
			return;
		Kernel::System::Time::MonotonicClockReading start{};
		state->StartClockAvailable = Kernel::System::Time::KernelClock::ReadMonotonicClock(&start) ==
			Kernel::System::Time::MonotonicClockStatus::Success;
		if (!state->StartClockAvailable)
			return;
		state->StartTicks = start.Ticks;
		state->FrequencyHz = start.FrequencyHz;
		state->WaitStatus = state->Event == nullptr
			? Kernel::System::Processes::ThreadManager::SleepForMilliseconds(state->DurationMilliseconds)
			: Kernel::System::Processes::ThreadManager::WaitForEventFor(
				*state->Event, state->DurationMilliseconds);
		Kernel::System::Time::MonotonicClockReading end{};
		state->EndClockAvailable = Kernel::System::Time::KernelClock::ReadMonotonicClock(&end) ==
			Kernel::System::Time::MonotonicClockStatus::Success;
		if (state->EndClockAvailable)
			state->EndTicks = end.Ticks;
	}

#endif
#if defined(_DEBUG) && (defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64))
	struct TimedEventSignalDiagnosticState
	{
		Kernel::System::Processes::KernelEvent* Event = nullptr;
		UINT64 DelayMilliseconds = 0;
		Kernel::System::Processes::ThreadManagerStatus SleepStatus =
			Kernel::System::Processes::ThreadManagerStatus::InvalidState;
		Kernel::System::Processes::ThreadManagerStatus SignalStatus =
			Kernel::System::Processes::ThreadManagerStatus::InvalidState;
	};

	void TimedEventSignalDiagnosticEntry(VOID_PTR argument)
	{
		auto* state = static_cast<TimedEventSignalDiagnosticState*>(argument);
		if (state == nullptr || state->Event == nullptr)
			return;
		state->SleepStatus = Kernel::System::Processes::ThreadManager::SleepForMilliseconds(
			state->DelayMilliseconds);
		if (state->SleepStatus == Kernel::System::Processes::ThreadManagerStatus::Success)
			state->SignalStatus = Kernel::System::Processes::ThreadManager::SignalEvent(*state->Event);
	}

	struct TimedWaitWorkerDiagnosticState
	{
		Kernel::System::Processes::KernelEvent* Event = nullptr;
		Kernel::System::Processes::KernelThreadId ThreadId = 0;
		UINT64 DurationMilliseconds = 0;
		Kernel::System::Processes::ThreadManagerStatus WaitStatus =
			Kernel::System::Processes::ThreadManagerStatus::InvalidState;
		Kernel::System::Processes::ThreadManagerStatus SleepStatus =
			Kernel::System::Processes::ThreadManagerStatus::InvalidState;
		Kernel::System::Processes::ThreadManagerStatus WakeStatus =
			Kernel::System::Processes::ThreadManagerStatus::InvalidState;
		Kernel::System::Processes::ThreadManagerStatus QueryStatus =
			Kernel::System::Processes::ThreadManagerStatus::InvalidState;
		volatile UINTN CompletionCount = 0;
		volatile UINTN CallbackCount = 0;
	};

	void TimedEventWaitDiagnosticEntry(VOID_PTR argument)
	{
		auto* state = static_cast<TimedWaitWorkerDiagnosticState*>(argument);
		if (state == nullptr || state->Event == nullptr)
			return;
		state->WaitStatus = Kernel::System::Processes::ThreadManager::WaitForEventFor(
			*state->Event, state->DurationMilliseconds);
		++state->CompletionCount;
	}

	void TimedSleepDiagnosticEntry(VOID_PTR argument)
	{
		auto* state = static_cast<TimedWaitWorkerDiagnosticState*>(argument);
		if (state == nullptr)
			return;
		state->SleepStatus = Kernel::System::Processes::ThreadManager::SleepForMilliseconds(
			state->DurationMilliseconds);
		++state->CompletionCount;
	}

	void TimedWaitWakeByIdDiagnosticEntry(VOID_PTR argument)
	{
		auto* state = static_cast<TimedWaitWorkerDiagnosticState*>(argument);
		if (state == nullptr || state->ThreadId == 0)
			return;
		for (;;)
		{
			Kernel::System::Processes::KernelThreadInformation information{};
			state->QueryStatus = Kernel::System::Processes::ThreadManager::GetInformation(
				state->ThreadId, &information);
			if (state->QueryStatus != Kernel::System::Processes::ThreadManagerStatus::Success)
				return;
			if (information.State == Kernel::System::Processes::KernelThreadState::Blocked)
				break;
			state->QueryStatus = Kernel::System::Processes::ThreadManager::Yield();
			if (state->QueryStatus != Kernel::System::Processes::ThreadManagerStatus::Success)
				return;
		}
		state->WakeStatus = Kernel::System::Processes::ThreadManager::Wake(state->ThreadId);
	}

	void TimedWaitContextSwitchSignalDiagnostic(VOID_PTR argument)
	{
		auto* state = static_cast<TimedWaitWorkerDiagnosticState*>(argument);
		if (state == nullptr || state->Event == nullptr)
			return;
		state->WakeStatus = Kernel::System::Processes::ThreadManager::SignalEvent(*state->Event);
	}

	void TimedWaitTimeoutSignalDiagnosticCallback(VOID_PTR context)
	{
		auto* state = static_cast<TimedWaitWorkerDiagnosticState*>(context);
		if (state == nullptr || state->Event == nullptr || state->ThreadId == 0 ||
			state->CallbackCount != 0)
			return;
		Kernel::System::Processes::KernelThreadInformation information{};
		state->QueryStatus = Kernel::System::Processes::ThreadManager::GetInformation(
			state->ThreadId, &information);
		if (state->QueryStatus == Kernel::System::Processes::ThreadManagerStatus::Success &&
			information.State == Kernel::System::Processes::KernelThreadState::Ready)
		{
			state->WakeStatus = Kernel::System::Processes::ThreadManager::SignalEvent(*state->Event);
			state->CallbackCount = 1;
		}
	}

	void TimedWaitClockFailureArmerDiagnosticEntry(VOID_PTR argument)
	{
		auto* state = static_cast<TimedWaitWorkerDiagnosticState*>(argument);
		if (state == nullptr || state->ThreadId == 0)
			return;
		for (;;)
		{
			Kernel::System::Processes::KernelThreadInformation information{};
			state->QueryStatus = Kernel::System::Processes::ThreadManager::GetInformation(
				state->ThreadId, &information);
			if (state->QueryStatus != Kernel::System::Processes::ThreadManagerStatus::Success)
				return;
			if (information.State == Kernel::System::Processes::KernelThreadState::Blocked)
				break;
			state->QueryStatus = Kernel::System::Processes::ThreadManager::Yield();
			if (state->QueryStatus != Kernel::System::Processes::ThreadManagerStatus::Success)
				return;
		}
		state->WakeStatus = Kernel::System::Processes::ThreadManager::FailNextTimedWakeClockReadForTesting();
	}

	void TimedWaitMaskedExpiryDiagnosticEntry(VOID_PTR argument)
	{
		auto* state = static_cast<TimedWaitWorkerDiagnosticState*>(argument);
		if (state == nullptr || state->ThreadId == 0)
			return;
		for (;;)
		{
			Kernel::System::Processes::KernelThreadInformation information{};
			state->QueryStatus = Kernel::System::Processes::ThreadManager::GetInformation(
				state->ThreadId, &information);
			if (state->QueryStatus != Kernel::System::Processes::ThreadManagerStatus::Success)
				return;
			if (information.State == Kernel::System::Processes::KernelThreadState::Blocked)
				break;
			state->QueryStatus = Kernel::System::Processes::ThreadManager::Yield();
			if (state->QueryStatus != Kernel::System::Processes::ThreadManagerStatus::Success)
				return;
		}

		using Kernel::System::Architecture::CpuArchitecture;
		using Kernel::System::Architecture::CpuArchitectureStatus;
		using Kernel::System::Architecture::CpuInterruptState;
		CpuInterruptState savedState{};
		if (CpuArchitecture::SaveAndDisableInterrupts(&savedState) != CpuArchitectureStatus::Success)
		{
			state->SleepStatus = Kernel::System::Processes::ThreadManagerStatus::UnsupportedArchitecture;
			return;
		}
		Kernel::System::Time::MonotonicClockReading reading{};
		UINT64 deadlineTicks = 0;
		if (Kernel::System::Time::KernelClock::ReadMonotonicClock(&reading) !=
			Kernel::System::Time::MonotonicClockStatus::Success ||
			Kernel::System::Time::KernelClock::ComputeDeadlineTicks(reading, 300, &deadlineTicks) !=
			Kernel::System::Time::MonotonicClockStatus::Success)
		{
			CpuArchitecture::RestoreInterrupts(savedState);
			state->SleepStatus = Kernel::System::Processes::ThreadManagerStatus::ClockUnavailable;
			return;
		}
		UINT64 currentTicks = reading.Ticks;
		BOOLEAN expiryObserved = currentTicks >= deadlineTicks;
		while (!expiryObserved && Kernel::System::Time::KernelClock::ReadMonotonicTicks(&currentTicks) ==
			Kernel::System::Time::MonotonicClockStatus::Success)
		{
			expiryObserved = currentTicks >= deadlineTicks;
		}
		const CpuArchitectureStatus restoreStatus = CpuArchitecture::RestoreInterrupts(savedState);
		state->SleepStatus = restoreStatus == CpuArchitectureStatus::Success && expiryObserved
			? Kernel::System::Processes::ThreadManagerStatus::Success
			: restoreStatus == CpuArchitectureStatus::Success
				? Kernel::System::Processes::ThreadManagerStatus::ClockUnavailable
				: Kernel::System::Processes::ThreadManagerStatus::UnsupportedArchitecture;
	}

#endif
#if defined(KERNEL_ARCH_X64) && defined(_DEBUG)
	struct LocalTimerEventDiagnosticState
	{
		Kernel::System::Processes::KernelEvent* Event = nullptr;
		volatile Kernel::System::Processes::ThreadManagerStatus SignalStatus =
			Kernel::System::Processes::ThreadManagerStatus::InvalidState;
		volatile UINTN SignalCount = 0;
		Kernel::System::Processes::ThreadManagerStatus WaitStatus =
			Kernel::System::Processes::ThreadManagerStatus::InvalidState;
	};

	void LocalTimerEventDiagnosticCallback(VOID_PTR context)
	{
		auto* state = static_cast<LocalTimerEventDiagnosticState*>(context);
		if (state == nullptr || state->Event == nullptr || state->SignalCount != 0)
			return;
		state->SignalStatus = Kernel::System::Processes::ThreadManager::SignalEvent(*state->Event);
		state->SignalCount = 1;
	}

	void LocalTimerEventWaitDiagnosticEntry(VOID_PTR argument)
	{
		auto* state = static_cast<LocalTimerEventDiagnosticState*>(argument);
		if (state != nullptr && state->Event != nullptr)
			state->WaitStatus = Kernel::System::Processes::ThreadManager::WaitForEvent(*state->Event);
	}

	void NoopThreadDiagnosticEntry(VOID_PTR)
	{}

	struct JoinValidationDiagnosticState
	{
		Kernel::System::Processes::KernelThreadId ThreadId = 0;
		Kernel::System::Processes::ThreadManagerStatus SelfJoinStatus =
			Kernel::System::Processes::ThreadManagerStatus::InvalidState;
		Kernel::System::Processes::ThreadManagerStatus InvalidJoinStatus =
			Kernel::System::Processes::ThreadManagerStatus::InvalidState;
	};

	void JoinValidationDiagnosticEntry(VOID_PTR argument)
	{
		auto* state = static_cast<JoinValidationDiagnosticState*>(argument);
		if (state == nullptr)
			return;
		state->SelfJoinStatus = Kernel::System::Processes::ThreadManager::Join(state->ThreadId);
		state->InvalidJoinStatus = Kernel::System::Processes::ThreadManager::Join(~static_cast<UINT64>(0));
	}

	struct CyclicJoinDiagnosticState
	{
		Kernel::System::Processes::KernelThreadId FirstId = 0;
		Kernel::System::Processes::KernelThreadId SecondId = 0;
		Kernel::System::Processes::ThreadManagerStatus FirstStatus =
			Kernel::System::Processes::ThreadManagerStatus::InvalidState;
		Kernel::System::Processes::ThreadManagerStatus SecondStatus =
			Kernel::System::Processes::ThreadManagerStatus::InvalidState;
	};

	void FirstCyclicJoinDiagnosticEntry(VOID_PTR argument)
	{
		auto* state = static_cast<CyclicJoinDiagnosticState*>(argument);
		if (state != nullptr)
			state->FirstStatus = Kernel::System::Processes::ThreadManager::Join(state->SecondId);
	}

	void SecondCyclicJoinDiagnosticEntry(VOID_PTR argument)
	{
		auto* state = static_cast<CyclicJoinDiagnosticState*>(argument);
		if (state != nullptr)
			state->SecondStatus = Kernel::System::Processes::ThreadManager::Join(state->FirstId);
	}

	struct ProcessThreadDiagnosticState
	{
		Kernel::System::Processes::ProcessId ExpectedProcessId = 0;
		Kernel::System::Processes::ProcessId ActualProcessId = 0;
		Kernel::System::Processes::ThreadManagerStatus QueryStatus =
			Kernel::System::Processes::ThreadManagerStatus::InvalidState;
		UINT64 KernelRoot = 0;
		UINT64 ActiveRoot = 0;
	};

	void ProcessThreadDiagnosticEntry(VOID_PTR argument)
	{
		auto* state = static_cast<ProcessThreadDiagnosticState*>(argument);
		if (state == nullptr)
			return;
		state->QueryStatus = Kernel::System::Processes::ThreadManager::GetCurrentProcessId(
			&state->ActualProcessId);
		state->ActiveRoot = Kernel::Memory::VirtualMemoryManager::GetCurrentPageTableRoot();
	}

	struct ThreadJoinDiagnosticState
	{
		Kernel::System::Processes::KernelThreadId TargetId = 0;
		Kernel::System::Processes::ThreadManagerStatus JoinStatus =
			Kernel::System::Processes::ThreadManagerStatus::InvalidState;
		UINTN TargetCompletions = 0;
		UINTN JoinCompletions = 0;
	};

	void ThreadJoinTargetDiagnosticEntry(VOID_PTR argument)
	{
		auto* state = static_cast<ThreadJoinDiagnosticState*>(argument);
		if (state != nullptr)
			++state->TargetCompletions;
	}

	void ThreadJoinerDiagnosticEntry(VOID_PTR argument)
	{
		auto* state = static_cast<ThreadJoinDiagnosticState*>(argument);
		if (state == nullptr || state->TargetId == 0)
			return;
		state->JoinStatus = Kernel::System::Processes::ThreadManager::Join(state->TargetId);
		if (state->JoinStatus == Kernel::System::Processes::ThreadManagerStatus::Success)
			++state->JoinCompletions;
	}

	BOOLEAN CaptureInterruptEnableState(BOOLEAN* enabled)
	{
		if (enabled == nullptr)
			return FALSE;
		Kernel::System::Architecture::CpuInterruptState state{};
		if (Kernel::System::Architecture::CpuArchitecture::SaveAndDisableInterrupts(&state) !=
			Kernel::System::Architecture::CpuArchitectureStatus::Success)
			return FALSE;
		*enabled = (state.Value & (1U << 9)) != 0;
		return Kernel::System::Architecture::CpuArchitecture::RestoreInterrupts(state) ==
			Kernel::System::Architecture::CpuArchitectureStatus::Success;
	}
#endif

#if defined(_DEBUG)
	BOOLEAN g_partitionDiagnosticsPassed = FALSE;
	BOOLEAN g_fat12DiagnosticsPassed = FALSE;
	BOOLEAN g_extDiagnosticsPassed = FALSE;
	BOOLEAN g_exFatDiagnosticsPassed = FALSE;
#endif

	void BuildVolumeMountPath(UINTN mountIndex, CHAR16 mountPath[16])
	{
		mountPath[0] = u'\\';
		mountPath[1] = u'v';
		mountPath[2] = u'o';
		mountPath[3] = u'l';
		CHAR16 digits[10]{};
		UINTN digitCount = 0;
		do
		{
			digits[digitCount++] = static_cast<CHAR16>(u'0' + mountIndex % 10);
			mountIndex /= 10;
		} while (mountIndex != 0);
		for (UINTN index = 0; index < digitCount; ++index)
			mountPath[4 + index] = digits[digitCount - index - 1];
		mountPath[4 + digitCount] = 0;
	}

	BOOLEAN MountVolume(Kernel::System::Console& console, const Kernel::FileSystem::VolumeHandle& volume)
	{
		if (g_nextMountIndex >= MaximumMountedVolumes)
		{
			constexpr CHAR8 capacityMessage[] = u8"\r\nVFS mount table capacity reached.\r\n";
			console.Write(capacityMessage, sizeof(capacityMessage) - 1);
			return FALSE;
		}
		const UINTN mountIndex = g_nextMountIndex++;
		CHAR16 mountPath[16]{};
		BuildVolumeMountPath(mountIndex, mountPath);

		const CHAR8* driverName = nullptr;
		const Kernel::FileSystem::FileStatus status = Kernel::FileSystem::VirtualFileSystem::MountVolume(
			volume, mountPath, &driverName);
		if (status != Kernel::FileSystem::FileStatus::Success)
		{
			constexpr CHAR8 mountFailure[] = u8"\r\nFilesystem mount failed for volume ";
			console.Write(mountFailure, sizeof(mountFailure) - 1);
			WriteDecimal(console, g_nextMountIndex - 1);
			constexpr CHAR8 statusLabel[] = u8" (status ";
			console.Write(statusLabel, sizeof(statusLabel) - 1);
			WriteDecimal(console, static_cast<UINTN>(status));
			console.Write(")\r\n", 3);
			return FALSE;
		}

		constexpr CHAR8 mountMessage[] = u8"\r\nMounted ";
		console.Write(mountMessage, sizeof(mountMessage) - 1);
		UINTN driverNameLength = 0;
		while (driverName != nullptr && driverName[driverNameLength] != 0)
			++driverNameLength;
		console.Write(driverName, driverNameLength);
		constexpr CHAR8 atMessage[] = u8" at volume ";
		console.Write(atMessage, sizeof(atMessage) - 1);
		WriteDecimal(console, mountIndex);
		console.Write("\r\n", 2);
		g_mountedVolumeIndices[g_mountedVolumeCount++] = mountIndex;
		return TRUE;
	}

	void WriteDecimal(Kernel::System::Console& console, UINTN value)
	{
		CHAR8 digits[20]{};
		UINTN length = 0;
		do
		{
			digits[length++] = static_cast<CHAR8>('0' + value % 10);
			value /= 10;
		} while (value != 0);
		while (length != 0)
			console.Write(&digits[--length], 1);
	}

	void WriteDecimal64(Kernel::System::Console& console, UINT64 value)
	{
		CHAR8 digits[20]{};
		UINTN length = 0;
		do
		{
			digits[length++] = static_cast<CHAR8>('0' + value % 10);
			value /= 10;
		} while (value != 0);
		while (length != 0)
			console.Write(&digits[--length], 1);
	}

#if defined(_DEBUG)
	void WriteDiagnosticText(Kernel::System::Console& console, const CHAR8* text, UINTN length)
	{
		console.Write(text, length);
	}

	void WriteDiagnosticText(Kernel::System::Console& console, const CHAR8* text)
	{
		UINTN length = 0;
		while (text[length] != 0)
			++length;
		WriteDiagnosticText(console, text, length);
	}

	void WriteDiagnosticResult(Kernel::System::Console& console, const CHAR8* name, const CHAR8* result)
	{
		Kernel::System::KTest::WriteResult(console, name, result);
	}

#if defined(_DEBUG) && (defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64))
	void ExceptionDispatchDiagnosticHandler(UINTN, VOID_PTR, VOID_PTR)
	{}

	struct FakeInterruptControllerState
	{
		UINT8 Operations[4]{};
		UINTN OperationCount = 0;
		Kernel::System::Interrupts::InterruptArchitectureStatus MaskStatus =
			Kernel::System::Interrupts::InterruptArchitectureStatus::Success;
		Kernel::System::Interrupts::InterruptArchitectureStatus CompleteStatus =
			Kernel::System::Interrupts::InterruptArchitectureStatus::Success;
		UINT32 ReadPendingCount = 0;
		UINT32 MaskCount = 0;
		UINT32 CompleteCount = 0;
		UINT32 ExpectedHardwareId = 0;
		UINT32 ExpectedAcknowledgeToken = 0;
		BOOLEAN CallsValid = TRUE;
	};

	enum class FakeInterruptOperation : UINT8
	{
		ReadPending = 1,
		Mask = 2,
		Complete = 3
	};

	void RecordFakeInterruptOperation(FakeInterruptControllerState& state,
		FakeInterruptOperation operation)
	{
		if (state.OperationCount < sizeof(state.Operations))
			state.Operations[state.OperationCount++] = static_cast<UINT8>(operation);
		else
			state.CallsValid = FALSE;
	}

	Kernel::System::Interrupts::InterruptArchitectureStatus FakeReadPendingInterrupt(
		UINT32* hardwareId, UINT32* acknowledgeToken, VOID_PTR context)
	{
		auto& state = *static_cast<FakeInterruptControllerState*>(context);
		RecordFakeInterruptOperation(state, FakeInterruptOperation::ReadPending);
		++state.ReadPendingCount;
		*hardwareId = state.ExpectedHardwareId;
		*acknowledgeToken = state.ExpectedAcknowledgeToken;
		return Kernel::System::Interrupts::InterruptArchitectureStatus::Success;
	}

	Kernel::System::Interrupts::InterruptArchitectureStatus FakeMaskInterruptSource(
		UINT32 hardwareId, VOID_PTR context)
	{
		auto& state = *static_cast<FakeInterruptControllerState*>(context);
		RecordFakeInterruptOperation(state, FakeInterruptOperation::Mask);
		++state.MaskCount;
		state.CallsValid = state.CallsValid && hardwareId == state.ExpectedHardwareId;
		return state.MaskStatus;
	}

	Kernel::System::Interrupts::InterruptArchitectureStatus FakeCompleteInterrupt(
		UINT32 hardwareId, UINT32 acknowledgeToken, VOID_PTR context)
	{
		auto& state = *static_cast<FakeInterruptControllerState*>(context);
		RecordFakeInterruptOperation(state, FakeInterruptOperation::Complete);
		++state.CompleteCount;
		state.CallsValid = state.CallsValid && hardwareId == state.ExpectedHardwareId &&
			acknowledgeToken == state.ExpectedAcknowledgeToken;
		return state.CompleteStatus;
	}

	BOOLEAN VerifyFakeCompletionCase(
		const Kernel::System::Interrupts::InterruptSourceDescriptor* source,
		BOOLEAN sourceKnown, BOOLEAN handlerSucceeded, BOOLEAN sourceCleared, BOOLEAN spurious,
		BOOLEAN readPending, Kernel::System::Interrupts::InterruptArchitectureStatus maskStatus,
		Kernel::System::Interrupts::InterruptArchitectureStatus expectedStatus,
		const UINT8* expectedOperations, UINTN expectedOperationCount,
		UINT32 expectedReads, UINT32 expectedMasks, UINT32 expectedCompletions)
	{
		using namespace Kernel::System::Interrupts;
		FakeInterruptControllerState state{};
		state.ExpectedHardwareId = sourceKnown && source != nullptr ? source->HardwareId : 0xA5700001;
		state.ExpectedAcknowledgeToken = 0x51A7;
		state.MaskStatus = maskStatus;
		InterruptControllerOperations operations{};
		operations.Mask = &FakeMaskInterruptSource;
		operations.Acknowledge = &FakeReadPendingInterrupt;
		operations.Complete = &FakeCompleteInterrupt;
		operations.Context = &state;
		UINT32 hardwareId = state.ExpectedHardwareId;
		UINT32 acknowledgeToken = state.ExpectedAcknowledgeToken;
		if (readPending && operations.Acknowledge(&hardwareId, &acknowledgeToken,
			operations.Context) != InterruptArchitectureStatus::Success)
			return FALSE;
		const InterruptCompletionPlan plan = BuildInterruptCompletionPlan(
			source, sourceKnown, handlerSucceeded, sourceCleared, spurious);
		const auto status = ApplyInterruptCompletionPlan(plan, hardwareId,
			acknowledgeToken, operations);
		if (status != expectedStatus)
			return FALSE;
		if (state.OperationCount != expectedOperationCount)
			return FALSE;
		for (UINTN index = 0; index < expectedOperationCount; ++index)
			if (state.Operations[index] != expectedOperations[index])
				return FALSE;
		return state.CallsValid && state.ReadPendingCount == expectedReads &&
			state.MaskCount == expectedMasks && state.CompleteCount == expectedCompletions;
	}

	BOOLEAN RunInterruptSourceDiagnostics()
	{
		using namespace Kernel::System::Interrupts;
		const InterruptControllerType controller = InterruptArchitecture::GetControllerType();
		if (controller == InterruptControllerType::Unknown)
			return FALSE;

		InterruptSourceDescriptor edgeSource{};
		edgeSource.Controller = controller;
		edgeSource.HardwareId = 0xA5700001;
		edgeSource.Trigger = InterruptTriggerMode::Edge;
		edgeSource.Polarity = InterruptPolarity::ActiveHigh;
		edgeSource.Maskable = TRUE;
		edgeSource.AffinityMask = 1;
		edgeSource.DeviceOwner = 0xA57;
		edgeSource.Delivery = controller == InterruptControllerType::Apic
			? InterruptDeliveryType::Msi : InterruptDeliveryType::GicSpi;

		const InterruptStatus firstRegistration = InterruptDispatcher::RegisterSourceHandler(
			&edgeSource, &ExceptionDispatchDiagnosticHandler, nullptr);
		BOOLEAN sourceRegistryPassed = firstRegistration == InterruptStatus::Success &&
			edgeSource.Vector >= 32 && edgeSource.Vector < 48 &&
			edgeSource.Vector != edgeSource.HardwareId;
#if defined(KERNEL_ARCH_X64)
		constexpr UINTN reservedVectors[] = { 14, LocalTimerInterruptVector, 0x80, 0xFF };
		for (const UINTN vector : reservedVectors)
			sourceRegistryPassed = sourceRegistryPassed &&
				InterruptDispatcher::RegisterHandler(vector, &ExceptionDispatchDiagnosticHandler,
					nullptr) == InterruptStatus::ReservedVector;
#elif defined(KERNEL_ARCH_ARM64)
		for (UINTN vector = 0; vector < InterruptDispatcher::VectorCount; ++vector)
			if (InterruptArchitecture::IsLocalTimerInterrupt(static_cast<UINT32>(vector)))
				sourceRegistryPassed = sourceRegistryPassed &&
					InterruptDispatcher::RegisterHandler(vector, &ExceptionDispatchDiagnosticHandler,
						nullptr) == InterruptStatus::ReservedVector;
#endif
		UINTN resolvedVector = 0;
		InterruptSourceDescriptor storedSource{};
		sourceRegistryPassed = sourceRegistryPassed &&
			InterruptDispatcher::FindVectorForHardwareSource(edgeSource.HardwareId, &resolvedVector) &&
			resolvedVector == edgeSource.Vector &&
			InterruptDispatcher::GetSourceDescriptor(edgeSource.Vector, &storedSource) &&
			storedSource.DeviceOwner == edgeSource.DeviceOwner &&
			storedSource.HardwareId == edgeSource.HardwareId;
		InterruptSourceDescriptor duplicateSource = edgeSource;
		sourceRegistryPassed = sourceRegistryPassed &&
			InterruptDispatcher::RegisterSourceHandler(&duplicateSource,
				&ExceptionDispatchDiagnosticHandler, nullptr) == InterruptStatus::SourceAlreadyRegistered;

		InterruptSourceDescriptor invalidLevelSource = edgeSource;
		invalidLevelSource.HardwareId = 0xA5700002;
		invalidLevelSource.Trigger = InterruptTriggerMode::Level;
		sourceRegistryPassed = sourceRegistryPassed &&
			InterruptDispatcher::RegisterSourceHandler(&invalidLevelSource,
				&ExceptionDispatchDiagnosticHandler, nullptr) == InterruptStatus::InvalidParameters;
		if (firstRegistration == InterruptStatus::Success)
			sourceRegistryPassed = InterruptDispatcher::UnregisterHandler(edgeSource.Vector) ==
				InterruptStatus::Success && sourceRegistryPassed;

		InterruptSourceDescriptor allocatedSources[16]{};
		UINTN allocatedCount = 0;
		for (UINTN index = 0; index < 16; ++index)
		{
			auto& source = allocatedSources[index];
			source.Controller = controller;
			source.HardwareId = 0xA5710000 + static_cast<UINT32>(index);
			source.Maskable = TRUE;
			source.AffinityMask = 1;
			source.DeviceOwner = 0xA580 + index;
			source.Delivery = controller == InterruptControllerType::Apic
				? InterruptDeliveryType::Msi : InterruptDeliveryType::GicSpi;
			const auto status = InterruptDispatcher::RegisterSourceHandler(&source,
				&ExceptionDispatchDiagnosticHandler, nullptr);
			if (status == InterruptStatus::NoVectorAvailable)
				break;
			if (status != InterruptStatus::Success)
			{
				sourceRegistryPassed = FALSE;
				break;
			}
			for (UINTN previous = 0; previous < allocatedCount; ++previous)
				if (allocatedSources[previous].Vector == source.Vector)
					sourceRegistryPassed = FALSE;
			++allocatedCount;
		}
		InterruptSourceDescriptor exhaustedSource = edgeSource;
		exhaustedSource.HardwareId = 0xA5720001;
		sourceRegistryPassed = sourceRegistryPassed && allocatedCount != 0 &&
			InterruptDispatcher::RegisterSourceHandler(&exhaustedSource,
				&ExceptionDispatchDiagnosticHandler, nullptr) == InterruptStatus::NoVectorAvailable;
		for (UINTN index = 0; index < allocatedCount; ++index)
			sourceRegistryPassed = InterruptDispatcher::UnregisterHandler(allocatedSources[index].Vector) ==
				InterruptStatus::Success && sourceRegistryPassed;
		InterruptSourceDescriptor reusedSource = edgeSource;
		reusedSource.HardwareId = 0xA5720002;
		const auto reuseStatus = InterruptDispatcher::RegisterSourceHandler(&reusedSource,
			&ExceptionDispatchDiagnosticHandler, nullptr);
		sourceRegistryPassed = sourceRegistryPassed && reuseStatus == InterruptStatus::Success &&
			reusedSource.Vector >= 32 && reusedSource.Vector < 48;
		if (reuseStatus == InterruptStatus::Success)
			sourceRegistryPassed = InterruptDispatcher::UnregisterHandler(reusedSource.Vector) ==
				InterruptStatus::Success && sourceRegistryPassed;

		InterruptSourceDescriptor edgePolicySource{};
		edgePolicySource.HardwareId = 0xA5700001;
		edgePolicySource.Trigger = InterruptTriggerMode::Edge;
		InterruptSourceDescriptor levelPolicySource = edgePolicySource;
		levelPolicySource.HardwareId = 0xA5700002;
		levelPolicySource.Trigger = InterruptTriggerMode::Level;
		constexpr UINT8 edgeOperations[] = {
			static_cast<UINT8>(FakeInterruptOperation::ReadPending),
			static_cast<UINT8>(FakeInterruptOperation::Complete)
		};
		constexpr UINT8 levelFailureOperations[] = {
			static_cast<UINT8>(FakeInterruptOperation::ReadPending),
			static_cast<UINT8>(FakeInterruptOperation::Mask),
			static_cast<UINT8>(FakeInterruptOperation::Complete)
		};
		constexpr UINT8 maskFailureOperations[] = {
			static_cast<UINT8>(FakeInterruptOperation::ReadPending),
			static_cast<UINT8>(FakeInterruptOperation::Mask)
		};
		constexpr UINT8 spuriousOperations[] = {
			static_cast<UINT8>(FakeInterruptOperation::ReadPending)
		};
		const BOOLEAN completionPolicyPassed =
			VerifyFakeCompletionCase(&edgePolicySource, TRUE, TRUE, TRUE, FALSE, TRUE,
				InterruptArchitectureStatus::Success, InterruptArchitectureStatus::Success,
				edgeOperations, 2, 1, 0, 1) &&
			VerifyFakeCompletionCase(&levelPolicySource, TRUE, TRUE, TRUE, FALSE, TRUE,
				InterruptArchitectureStatus::Success, InterruptArchitectureStatus::Success,
				edgeOperations, 2, 1, 0, 1) &&
			VerifyFakeCompletionCase(&levelPolicySource, TRUE, TRUE, FALSE, FALSE, TRUE,
				InterruptArchitectureStatus::Success, InterruptArchitectureStatus::Success,
				levelFailureOperations, 3, 1, 1, 1) &&
			VerifyFakeCompletionCase(nullptr, FALSE, FALSE, FALSE, FALSE, TRUE,
				InterruptArchitectureStatus::Success, InterruptArchitectureStatus::Success,
				levelFailureOperations, 3, 1, 1, 1) &&
			VerifyFakeCompletionCase(&levelPolicySource, TRUE, FALSE, FALSE, FALSE, TRUE,
				InterruptArchitectureStatus::UnsupportedArchitecture,
				InterruptArchitectureStatus::UnsupportedArchitecture,
				maskFailureOperations, 2, 1, 1, 0) &&
			VerifyFakeCompletionCase(nullptr, FALSE, FALSE, FALSE, TRUE, TRUE,
				InterruptArchitectureStatus::Success, InterruptArchitectureStatus::Success,
				spuriousOperations, 1, 1, 0, 0) &&
			VerifyFakeCompletionCase(nullptr, FALSE, FALSE, FALSE, TRUE, FALSE,
				InterruptArchitectureStatus::Success, InterruptArchitectureStatus::Success,
				nullptr, 0, 0, 0, 0);
		return sourceRegistryPassed && completionPolicyPassed;
	}

	BOOLEAN RunExceptionDispatchDiagnostics(Kernel::System::Console& console)
	{
		using Kernel::System::Interrupts::ExceptionDispatcher;
		using Kernel::System::Interrupts::InterruptDispatcher;
		using Kernel::System::Interrupts::InterruptStatus;
		const BOOLEAN classifierPassed = ExceptionDispatcher::VerifyClassifierDiagnostics();
		WriteDiagnosticResult(console, u8"synthetic native trap classifier boundaries",
			classifierPassed ? u8"PASS" : u8"FAIL");

		BOOLEAN registryPassed = FALSE;
#if defined(KERNEL_ARCH_X64)
		constexpr UINTN ReservedVectors[] = { 0, 2, 3, 8, 14, 31,
			Kernel::System::Interrupts::LocalTimerInterruptVector,
			Kernel::System::Processes::SyscallInterruptVector, 0xFF };
		registryPassed = TRUE;
		for (const UINTN vector : ReservedVectors)
			registryPassed = registryPassed &&
				InterruptDispatcher::RegisterHandler(vector, &ExceptionDispatchDiagnosticHandler, nullptr) ==
					InterruptStatus::ReservedVector &&
				InterruptDispatcher::UnregisterHandler(vector) == InterruptStatus::ReservedVector;
		WriteDiagnosticResult(console, u8"x64 exceptions, syscall, scheduler and spurious vectors stay out of the IRQ registry",
			registryPassed ? u8"PASS" : u8"FAIL");
#elif defined(KERNEL_ARCH_ARM64)
		UINTN localTimerId = InterruptDispatcher::VectorCount;
		for (UINTN interruptId = 0; interruptId < InterruptDispatcher::VectorCount; ++interruptId)
			if (Kernel::System::Interrupts::InterruptArchitecture::IsLocalTimerInterrupt(
				static_cast<UINT32>(interruptId)))
			{
				localTimerId = interruptId;
				break;
			}
		const InterruptStatus timerRegisterStatus = localTimerId < InterruptDispatcher::VectorCount
			? InterruptDispatcher::RegisterHandler(localTimerId, &ExceptionDispatchDiagnosticHandler, nullptr)
			: InterruptStatus::HandlerNotRegistered;
		const InterruptStatus timerRemoveStatus = localTimerId < InterruptDispatcher::VectorCount &&
			(timerRegisterStatus == InterruptStatus::Success ||
				timerRegisterStatus == InterruptStatus::ReservedVector)
			? InterruptDispatcher::UnregisterHandler(localTimerId)
			: InterruptStatus::HandlerNotRegistered;
		const InterruptStatus registerStatus = InterruptDispatcher::RegisterHandler(
			48, &ExceptionDispatchDiagnosticHandler, nullptr);
		const InterruptStatus removeStatus = registerStatus == InterruptStatus::Success
			? InterruptDispatcher::UnregisterHandler(48) : InterruptStatus::HandlerNotRegistered;
		registryPassed = localTimerId < InterruptDispatcher::VectorCount &&
			timerRegisterStatus == InterruptStatus::ReservedVector &&
			timerRemoveStatus == InterruptStatus::ReservedVector &&
			registerStatus == InterruptStatus::Success &&
			removeStatus == InterruptStatus::Success;
		WriteDiagnosticResult(console, u8"ARM64 local timer PPI is core-owned and GIC SPI 48 remains registerable",
			registryPassed ? u8"PASS" : u8"FAIL");
#endif
		const BOOLEAN sourcePolicyPassed = RunInterruptSourceDiagnostics();
		WriteDiagnosticResult(console, u8"source-aware interrupt allocation and completion policy",
			sourcePolicyPassed ? u8"PASS" : u8"FAIL");

		BOOLEAN breakpointPassed = FALSE;
#if defined(KERNEL_ARCH_X64)
		const UINT64 expectedProgramCounter = static_cast<UINT64>(
			reinterpret_cast<UINTN>(&TriggerKernelBreakpoint)) + 1;
		const BOOLEAN armed = ExceptionDispatcher::ArmBreakpointRecoveryForTesting(
			expectedProgramCounter, 0, 0);
		if (armed)
			TriggerKernelBreakpoint();
		breakpointPassed = armed && ExceptionDispatcher::WasBreakpointRecoverySuccessfulForTesting();
#elif defined(KERNEL_ARCH_ARM64)
		const UINT64 expectedProgramCounter = static_cast<UINT64>(
			reinterpret_cast<UINTN>(&Arm64RunKnownBreakpointDiagnostic));
		const BOOLEAN armed = ExceptionDispatcher::ArmBreakpointRecoveryForTesting(
			expectedProgramCounter, 0x51, 4);
		const UINT32 diagnosticResult = armed ? Arm64RunKnownBreakpointDiagnostic() : 0;
		breakpointPassed = armed && diagnosticResult == 1 &&
			ExceptionDispatcher::WasBreakpointRecoverySuccessfulForTesting();
#endif
		ExceptionDispatcher::ClearBreakpointRecoveryForTesting();
		WriteDiagnosticResult(console, u8"controlled breakpoint resumes only at the allowlisted instruction",
			breakpointPassed ? u8"PASS" : u8"FAIL");

		const BOOLEAN passed = classifierPassed && registryPassed && sourcePolicyPassed && breakpointPassed;
		WriteDiagnosticResult(console, u8"exception/interrupt dispatch separation",
			passed ? u8"PASS" : u8"FAIL");
		return passed;
	}
#endif

	BOOLEAN RunKernelRangeReservationDiagnostics(Kernel::System::Console& console)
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
		WriteDiagnosticResult(console, u8"kernel virtual-range size overflow and boundary rejection",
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
		WriteDiagnosticResult(console, u8"adjacent full-slot reservations remain disjoint",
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
		WriteDiagnosticResult(console, u8"kernel virtual-range capacity failure rolls back cleanly",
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
		WriteDiagnosticResult(console, u8"stale kernel virtual-range handle rejected after slot reuse",
			staleReusePassed ? u8"PASS" : u8"FAIL");

		return invalidSizesRejected && adjacentRangeTestPassed && capacityRollbackPassed && staleReusePassed;
	}

#if defined(_DEBUG)
	BOOLEAN RunUserMemoryRangeDiagnostics(Kernel::System::Console& console)
	{
		using namespace Kernel::Memory;
		AddressSpace addressSpace;
		const BOOLEAN addressSpaceCreated = VirtualMemoryManager::CreateAddressSpace(addressSpace) ==
			VirtualMemoryStatus::Success;
		if (!addressSpaceCreated)
		{
			WriteDiagnosticResult(console, u8"user memory range address-space setup", u8"FAIL");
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
		WriteDiagnosticResult(console, u8"user memory commit failure retains retryable prefix",
			retryableFailurePassed ? u8"PASS" : u8"FAIL");

		const VirtualMemoryStatus retryCommitStatus = retryableFailurePassed
			? VirtualMemoryManager::CommitUserRange(addressSpace, baseAddress, logicalSizeBytes,
				PagePermissions::Writable, range)
			: VirtualMemoryStatus::InvalidParameters;
		const BOOLEAN committed = retryCommitStatus == VirtualMemoryStatus::Success &&
			range.GetCommittedPageCount() == range.GetPageCount();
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
		WriteDiagnosticResult(console, u8"user memory commit zero-fills pages and records logical size",
			committed && zeroFilled && writablePermissions && range.GetLogicalSizeBytes() == logicalSizeBytes &&
			range.GetRoundedSizeBytes() == roundedSizeBytes ? u8"PASS" : u8"FAIL");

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
		WriteDiagnosticResult(console, u8"user memory commit and protection reject write+execute",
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
				baseAddress + VirtualMemoryPageSize, &unmappedPhysicalAddress) ==
			VirtualMemoryStatus::AddressNotMapped;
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
				baseAddress + VirtualMemoryPageSize, &recommittedSecondPhysicalAddress) ==
			VirtualMemoryStatus::Success;
		const BOOLEAN recommitZeroFilled = recommittedPagesMapped &&
			*reinterpret_cast<volatile const UINT8*>(static_cast<UINTN>(recommittedFirstPhysicalAddress)) == 0 &&
			*reinterpret_cast<volatile const UINT8*>(static_cast<UINTN>(recommittedSecondPhysicalAddress)) == 0;
		WriteDiagnosticResult(console, u8"user memory decommit and recommit returns zeroed pages",
			decommitted && recommittedPagesMapped && recommitZeroFilled ? u8"PASS" : u8"FAIL");

		const VirtualMemoryStatus finalDecommitStatus = range.IsValid()
			? VirtualMemoryManager::DecommitUserRange(addressSpace, range)
			: VirtualMemoryStatus::Success;
		const VirtualMemoryStatus destroyStatus = finalDecommitStatus == VirtualMemoryStatus::Success
			? VirtualMemoryManager::DestroyAddressSpace(addressSpace)
			: finalDecommitStatus;
		const BOOLEAN cleanupPassed = destroyStatus == VirtualMemoryStatus::Success && !addressSpace.IsInitialized();
		WriteDiagnosticResult(console, u8"user memory range test cleanup",
			cleanupPassed ? u8"PASS" : u8"FAIL");

		return retryableFailurePassed && committed && zeroFilled && writablePermissions && writeExecuteRejected &&
			executablePermissions && decommitted && recommittedPagesMapped && recommitZeroFilled && cleanupPassed;
	}

	BOOLEAN RunFreestandingRuntimeDiagnostics(Kernel::System::Console& console)
	{
		const int repeatedInitializationStatus = CRT_Initialize();
		const BOOLEAN crtInitializationPassed = repeatedInitializationStatus == 0 &&
			g_crtInitializationProbeCount == 1 && g_crtInitializationPhase == 2;
		WriteDiagnosticResult(console, u8"CRT initializer order and exactly-once lifecycle",
			crtInitializationPassed ? u8"PASS" : u8"FAIL");
		if (!crtInitializationPassed)
		{
			WriteDiagnosticText(console, u8"[KTEST] CRT probe status/count/phase: ");
			WriteDecimal(console, static_cast<UINTN>(repeatedInitializationStatus));
			WriteDiagnosticText(console, u8"/");
			WriteDecimal(console, g_crtInitializationProbeCount);
			WriteDiagnosticText(console, u8"/");
			WriteDecimal(console, g_crtInitializationPhase);
			WriteDiagnosticText(console, u8"\r\n");
		}

		const UINT64 uint32Maximum = static_cast<UINT32>(-1);
		const UINT64 uint64Maximum = static_cast<UINT64>(-1);
		UINT64 result = 0;
		const BOOLEAN uint32AdditionPassed = MyOS::Common::TryAdd(uint32Maximum, 1, result) &&
			result == uint32Maximum + 1;
		result = 0xA5;
		const BOOLEAN uint64AdditionOverflowPassed = !MyOS::Common::TryAdd(uint64Maximum, 1, result) &&
			result == 0xA5;
		const BOOLEAN uint32MultiplicationPassed = MyOS::Common::TryMultiply(uint32Maximum,
			uint32Maximum, result) && result == uint32Maximum * uint32Maximum;
		result = 0x5A;
		const BOOLEAN uint64MultiplicationOverflowPassed =
			!MyOS::Common::TryMultiply(uint64Maximum, 2, result) && result == 0x5A;
		const BOOLEAN boundsPassed = MyOS::Common::IsRangeWithinBounds(8, 0, 8) &&
			MyOS::Common::IsRangeWithinBounds(4, 4, 8) &&
			!MyOS::Common::IsRangeWithinBounds(8, 1, 8);
		const BOOLEAN arithmeticPassed = uint32AdditionPassed && uint64AdditionOverflowPassed &&
			uint32MultiplicationPassed && uint64MultiplicationOverflowPassed && boundsPassed;
		WriteDiagnosticResult(console, u8"fixed-width arithmetic boundary cases",
			arithmeticPassed ? u8"PASS" : u8"FAIL");

		UINT8 overlap[8] = { 0, 1, 2, 3, 4, 5, 6, 7 };
		const UINT8 expectedRightOverlap[8] = { 0, 0, 1, 2, 3, 4, 5, 6 };
		Kernel::System::MemMove(static_cast<VOID*>(overlap + 1), static_cast<const VOID*>(overlap), 7);
		const BOOLEAN rightOverlapPassed = Kernel::System::MemCmp(
			static_cast<const VOID*>(overlap), static_cast<const VOID*>(expectedRightOverlap), sizeof(overlap));
		Kernel::System::MemMove(static_cast<VOID*>(overlap), static_cast<const VOID*>(overlap + 1), 7);
		const UINT8 expectedLeftOverlap[8] = { 0, 1, 2, 3, 4, 5, 6, 6 };
		const BOOLEAN leftOverlapPassed = Kernel::System::MemCmp(
			static_cast<const VOID*>(overlap), static_cast<const VOID*>(expectedLeftOverlap), sizeof(overlap));

		const UINT8 source[4] = { 0x12, 0x34, 0x56, 0x78 };
		UINT8 destination[4]{};
		Kernel::System::MemCpy(static_cast<VOID*>(destination), static_cast<const VOID*>(source), sizeof(source));
		const BOOLEAN copyPassed = Kernel::System::MemCmp(
			static_cast<const VOID*>(destination), static_cast<const VOID*>(source), sizeof(source));
		Kernel::System::MemSet(static_cast<VOID*>(destination), 0xA5, sizeof(destination));
		const BOOLEAN setPassed = destination[0] == 0xA5 && destination[3] == 0xA5;
		Kernel::System::MemZero(static_cast<VOID*>(destination), sizeof(destination));
		const BOOLEAN zeroPassed = destination[0] == 0 && destination[3] == 0;
		UINT8 reversed[4] = { 1, 2, 3, 4 };
		Kernel::System::MemReverse(static_cast<VOID*>(reversed), sizeof(reversed));
		const BOOLEAN reversePassed = reversed[0] == 4 && reversed[3] == 1;
		const BOOLEAN memoryPassed = rightOverlapPassed && leftOverlapPassed && copyPassed &&
			setPassed && zeroPassed && reversePassed;
		WriteDiagnosticResult(console, u8"freestanding memory routines and overlapping moves",
			memoryPassed ? u8"PASS" : u8"FAIL");

		g_freestandingRuntimeDiagnosticsPassed = crtInitializationPassed && arithmeticPassed && memoryPassed;
		return g_freestandingRuntimeDiagnosticsPassed;
	}
#endif
	void WriteDiagnosticHex64(Kernel::System::Console& console, UINT64 value)
	{
		static constexpr CHAR8 digits[] = u8"0123456789ABCDEF";
		WriteDiagnosticText(console, u8"0x");
		for (INT32 shift = 60; shift >= 0; shift -= 4)
			WriteDiagnosticText(console, &digits[(value >> shift) & 0xF], 1);
	}

	BOOLEAN BuildVfsEntryPath(const CHAR16* mountPath, const CHAR16* entryName, CHAR16* path,
		UINTN pathCapacity)
	{
		if (mountPath == nullptr || entryName == nullptr || path == nullptr || pathCapacity < 2)
			return FALSE;
		UINTN mountLength = 0;
		while (mountLength < pathCapacity && mountPath[mountLength] != 0)
			++mountLength;
		UINTN entryLength = 0;
		while (entryLength < pathCapacity && entryName[entryLength] != 0)
			++entryLength;
		if (mountLength == 0 || mountLength >= pathCapacity || entryLength == 0 ||
			entryLength >= pathCapacity - mountLength - 1)
			return FALSE;
		for (UINTN index = 0; index < mountLength; ++index)
			path[index] = mountPath[index];
		path[mountLength] = u'\\';
		for (UINTN index = 0; index < entryLength; ++index)
			path[mountLength + 1 + index] = entryName[index];
		path[mountLength + 1 + entryLength] = 0;
		return TRUE;
	}

	struct YieldState
	{
		Kernel::System::Processes::ThreadManagerStatus Status;
	};

	BOOLEAN YieldForTest()
	{
		YieldState state{};
		state.Status = Kernel::System::Processes::ThreadManager::Yield();
		return state.Status == Kernel::System::Processes::ThreadManagerStatus::Success;
	}

	BOOLEAN SpinForTest(UINT64 durationTicks)
	{
		UINT64 startTicks = 0;
		if (Kernel::System::Interrupts::InterruptArchitecture::ReadLocalTimerTicks(&startTicks) !=
			Kernel::System::Interrupts::InterruptArchitectureStatus::Success)
			return FALSE;

		UINT64 currentTicks = startTicks;
		for (UINTN spin = 0; spin < 100000000; ++spin)
		{
			if (Kernel::System::Interrupts::InterruptArchitecture::ReadLocalTimerTicks(&currentTicks) !=
				Kernel::System::Interrupts::InterruptArchitectureStatus::Success)
				return FALSE;
			if (currentTicks >= startTicks && currentTicks - startTicks >= durationTicks)
				return TRUE;
		}
		return FALSE;
	}

	BOOLEAN TestFinished = FALSE;

	void ContextSwitchTestThreadEntry(VOID_PTR)
	{
		const UINT64 spinDurationTicks = 10000000;
		const UINT64 spinDelayTicks = 30000000;
		BOOLEAN yielded = YieldForTest();
		BOOLEAN spinSucceeded = SpinForTest(spinDurationTicks);
		BOOLEAN delaySucceeded = SpinForTest(spinDelayTicks);
		BOOLEAN result = yielded && spinSucceeded && delaySucceeded;
		TestFinished = TRUE;
	}

	BOOLEAN RunContextSwitchTest(Kernel::System::Console& console)
	{
		using namespace Kernel::System::Processes;
		using Kernel::System::Processes::ThreadManager;
		const ThreadManagerStatus createStatus = ThreadManager::CreateKernelThread(
			&ContextSwitchTestThreadEntry, nullptr, nullptr);
		if (createStatus != ThreadManagerStatus::Success)
			return FALSE;
		const ThreadManagerStatus runStatus = ThreadManager::Run();
		return runStatus == ThreadManagerStatus::Success && TestFinished;
	}

	struct PartitionDiagnosticDisk
	{
		UINT8 Bytes[8 * 512]{};
		UINTN ReadCount = 0;
	};

	PartitionDiagnosticDisk g_partitionDiagnosticDisk{};

	Kernel::IO::BlockIoStatus ReadPartitionDiagnosticDisk(void* context, UINT64 firstBlock,
		UINTN blockCount, void* buffer)
	{
		auto* disk = static_cast<PartitionDiagnosticDisk*>(context);
		if (disk == nullptr || buffer == nullptr || firstBlock >= 8 || blockCount > 8 - firstBlock)
			return Kernel::IO::BlockIoStatus::OutOfRange;
		const UINTN offset = static_cast<UINTN>(firstBlock) * 512;
		const UINTN byteCount = blockCount * 512;
		auto* destination = static_cast<UINT8*>(buffer);
		for (UINTN index = 0; index < byteCount; ++index)
			destination[index] = disk->Bytes[offset + index];
		++disk->ReadCount;
		return Kernel::IO::BlockIoStatus::Success;
	}

	const Kernel::IO::BlockDeviceOperations PartitionDiagnosticOperations = {
		&ReadPartitionDiagnosticDisk, nullptr, nullptr
	};

	struct Fat12DiagnosticDisk
	{
		UINT8 Bytes[16 * 512]{};
	};

	Fat12DiagnosticDisk g_fat12DiagnosticDisk{};

	Kernel::IO::BlockIoStatus ReadFat12DiagnosticDisk(void* context, UINT64 firstBlock,
		UINTN blockCount, void* buffer)
	{
		auto* disk = static_cast<Fat12DiagnosticDisk*>(context);
		if (disk == nullptr || buffer == nullptr || firstBlock >= 16 || blockCount > 16 - firstBlock)
			return Kernel::IO::BlockIoStatus::OutOfRange;
		const UINTN offset = static_cast<UINTN>(firstBlock) * 512;
		const UINTN byteCount = blockCount * 512;
		auto* destination = static_cast<UINT8*>(buffer);
		for (UINTN index = 0; index < byteCount; ++index)
			destination[index] = disk->Bytes[offset + index];
		return Kernel::IO::BlockIoStatus::Success;
	}

	const Kernel::IO::BlockDeviceOperations Fat12DiagnosticOperations = {
		&ReadFat12DiagnosticDisk, nullptr, nullptr
	};

	struct ExtDiagnosticDisk
	{
		UINT8 Bytes[32 * 512]{};
	};

	ExtDiagnosticDisk g_extDiagnosticDisk{};

	Kernel::IO::BlockIoStatus ReadExtDiagnosticDisk(void* context, UINT64 firstBlock,
		UINTN blockCount, void* buffer)
	{
		auto* disk = static_cast<ExtDiagnosticDisk*>(context);
		if (disk == nullptr || buffer == nullptr || firstBlock >= 32 || blockCount > 32 - firstBlock)
			return Kernel::IO::BlockIoStatus::OutOfRange;
		const UINTN offset = static_cast<UINTN>(firstBlock) * 512;
		const UINTN byteCount = blockCount * 512;
		auto* destination = static_cast<UINT8*>(buffer);
		for (UINTN index = 0; index < byteCount; ++index)
			destination[index] = disk->Bytes[offset + index];
		return Kernel::IO::BlockIoStatus::Success;
	}

	const Kernel::IO::BlockDeviceOperations ExtDiagnosticOperations = {
		&ReadExtDiagnosticDisk, nullptr, nullptr
	};

	struct ExFatDiagnosticDisk
	{
		UINT8 Bytes[32 * 512]{};
	};

	ExFatDiagnosticDisk g_exFatDiagnosticDisk{};

	Kernel::IO::BlockIoStatus ReadExFatDiagnosticDisk(void* context, UINT64 firstBlock,
		UINTN blockCount, void* buffer)
	{
		auto* disk = static_cast<ExFatDiagnosticDisk*>(context);
		if (disk == nullptr || buffer == nullptr || firstBlock >= 32 || blockCount > 32 - firstBlock)
			return Kernel::IO::BlockIoStatus::OutOfRange;
		const UINTN offset = static_cast<UINTN>(firstBlock) * 512;
		const UINTN byteCount = blockCount * 512;
		auto* destination = static_cast<UINT8*>(buffer);
		for (UINTN index = 0; index < byteCount; ++index)
			destination[index] = disk->Bytes[offset + index];
		return Kernel::IO::BlockIoStatus::Success;
	}

	const Kernel::IO::BlockDeviceOperations ExFatDiagnosticOperations = {
		&ReadExFatDiagnosticDisk, nullptr, nullptr
	};

	void WriteDiagnosticUInt32LE(UINT8* bytes, UINT32 value)
	{
		bytes[0] = static_cast<UINT8>(value);
		bytes[1] = static_cast<UINT8>(value >> 8);
		bytes[2] = static_cast<UINT8>(value >> 16);
		bytes[3] = static_cast<UINT8>(value >> 24);
	}

	void WriteDiagnosticUInt16LE(UINT8* bytes, UINT16 value)
	{
		bytes[0] = static_cast<UINT8>(value);
		bytes[1] = static_cast<UINT8>(value >> 8);
	}

	BOOLEAN RunPartitionDiagnostics(Kernel::System::Console& console)
	{
		using Kernel::IO::BlockIoStatus;
		using Kernel::IO::BlockDevice;
		using Kernel::IO::Partitions::PartitionBlockDevice;
		using Kernel::IO::Partitions::PartitionInfo;
		using Kernel::IO::Partitions::PartitionParser;
		using Kernel::IO::Partitions::PartitionScheme;

		for (UINTN index = 0; index < sizeof(g_partitionDiagnosticDisk.Bytes); ++index)
			g_partitionDiagnosticDisk.Bytes[index] = 0;
		g_partitionDiagnosticDisk.ReadCount = 0;
		UINT8* const mbr = g_partitionDiagnosticDisk.Bytes;
		mbr[446 + 4] = 0x0C;
		WriteDiagnosticUInt32LE(mbr + 446 + 8, 1);
		WriteDiagnosticUInt32LE(mbr + 446 + 12, 3);
		mbr[462 + 4] = 0x83;
		WriteDiagnosticUInt32LE(mbr + 462 + 8, 4);
		WriteDiagnosticUInt32LE(mbr + 462 + 12, 2);
		mbr[510] = 0x55;
		mbr[511] = 0xAA;
		g_partitionDiagnosticDisk.Bytes[2 * 512] = 0xA5;

		const BlockDevice parent = {
			&g_partitionDiagnosticDisk, &PartitionDiagnosticOperations, 8, 512, TRUE
		};
		PartitionInfo partitions[2]{};
		UINTN partitionCount = 0;
		const BlockIoStatus parseStatus = PartitionParser::QueryMap(parent, partitions, 2, &partitionCount);
		const BOOLEAN parsed = parseStatus == BlockIoStatus::Success && partitionCount == 2 &&
			partitions[0].Scheme == PartitionScheme::MBR && partitions[0].StartingLba == 1 &&
			partitions[0].SectorCount == 3 && partitions[0].MbrType == 0x0C &&
			partitions[1].StartingLba == 4 && partitions[1].SectorCount == 2;

		PartitionInfo unchanged{};
		unchanged.Scheme = PartitionScheme::GPT;
		unchanged.StartingLba = 0x1234;
		UINTN requiredCount = 0;
		const BlockIoStatus capacityStatus = PartitionParser::QueryMap(parent, &unchanged, 1, &requiredCount);
		const BOOLEAN capacityReported = capacityStatus == BlockIoStatus::BufferTooSmall &&
			requiredCount == 2 && unchanged.Scheme == PartitionScheme::GPT && unchanged.StartingLba == 0x1234;

		PartitionBlockDevice partitionDevice;
		const BlockIoStatus createStatus = PartitionBlockDevice::Create(parent, partitions[0], &partitionDevice);
		UINT8 readBuffer[512]{};
		const UINTN readsBefore = g_partitionDiagnosticDisk.ReadCount;
		const BlockIoStatus inRangeStatus = createStatus == BlockIoStatus::Success
			? partitionDevice.Device.ReadBlocks(1, 1, readBuffer) : BlockIoStatus::NotReady;
		const BOOLEAN translated = inRangeStatus == BlockIoStatus::Success && readBuffer[0] == 0xA5;
		const UINTN readsAfterTranslated = g_partitionDiagnosticDisk.ReadCount;
		const BlockIoStatus outOfRangeStatus = createStatus == BlockIoStatus::Success
			? partitionDevice.Device.ReadBlocks(3, 1, readBuffer) : BlockIoStatus::NotReady;
		const BOOLEAN bounded = outOfRangeStatus == BlockIoStatus::OutOfRange &&
			readsAfterTranslated == readsBefore + 1 && g_partitionDiagnosticDisk.ReadCount == readsAfterTranslated;

		WriteDiagnosticResult(console, u8"partition parser validates MBR entries and capacity",
			parsed && capacityReported ? u8"PASS" : u8"FAIL");
		WriteDiagnosticResult(console, u8"partition block device translates and bounds reads",
			translated && bounded ? u8"PASS" : u8"FAIL");

		WriteDiagnosticUInt32LE(mbr + 446 + 8, 7);
		WriteDiagnosticUInt32LE(mbr + 446 + 12, 3);
		partitionCount = 0;
		const BlockIoStatus invalidRangeStatus = PartitionParser::QueryMap(parent, partitions, 2, &partitionCount);
		const BOOLEAN invalidRangeRejected = invalidRangeStatus == BlockIoStatus::IoError && partitionCount == 0;
		WriteDiagnosticResult(console, u8"partition parser rejects out-of-device extents",
			invalidRangeRejected ? u8"PASS" : u8"FAIL");

		g_partitionDiagnosticsPassed = parsed && capacityReported && translated && bounded && invalidRangeRejected;
		return g_partitionDiagnosticsPassed;
	}

	BOOLEAN RunFat12Diagnostics(Kernel::System::Console& console)
	{
		using Kernel::IO::BlockIoStatus;
		using Kernel::IO::BlockDevice;
		using Kernel::System::IO::FileSystems::FAT::FATDirectoryEntry;
		using Kernel::System::IO::FileSystems::FAT::FAT16BootSector;
		using Kernel::System::IO::FileSystems::FAT::FATFileReference;
		using Kernel::System::IO::FileSystems::FAT::FATType;
		using Kernel::System::IO::FileSystems::FAT::FATVolume;

		for (UINTN index = 0; index < sizeof(g_fat12DiagnosticDisk.Bytes); ++index)
			g_fat12DiagnosticDisk.Bytes[index] = 0;
		FAT16BootSector boot{};
		boot.bytes_per_sector = 512;
		boot.sectors_per_cluster = 1;
		boot.reserved_sectors = 1;
		boot.fat_count = 1;
		boot.root_entry_count = 16;
		boot.total_sectors_16 = 16;
		boot.media_type = 0xF8;
		boot.sectors_per_fat = 1;
		boot.boot_signature_word = 0xAA55;
		auto* bootBytes = reinterpret_cast<UINT8*>(&boot);
		for (UINTN index = 0; index < sizeof(boot); ++index)
			g_fat12DiagnosticDisk.Bytes[index] = bootBytes[index];

		g_fat12DiagnosticDisk.Bytes[512 + 3] = 0xFF;
		g_fat12DiagnosticDisk.Bytes[512 + 4] = 0x0F;
		FATDirectoryEntry file{};
		file.filename[0] = 'H';
		file.filename[1] = 'E';
		file.filename[2] = 'L';
		file.filename[3] = 'L';
		file.filename[4] = 'O';
		for (UINTN index = 5; index < sizeof(file.filename); ++index)
			file.filename[index] = ' ';
		file.extension[0] = 'T';
		file.extension[1] = 'X';
		file.extension[2] = 'T';
		file.attributes = Kernel::System::IO::FileSystems::FAT::FAT_ATTR_ARCHIVE;
		file.cluster_low = 2;
		file.file_size = 5;
		auto* rootBytes = g_fat12DiagnosticDisk.Bytes + 2 * 512;
		auto* fileBytes = reinterpret_cast<const UINT8*>(&file);
		for (UINTN index = 0; index < sizeof(file); ++index)
			rootBytes[index] = fileBytes[index];
		const UINT8 fileContents[] = { 'H', 'E', 'L', 'L', 'O' };
		for (UINTN index = 0; index < sizeof(fileContents); ++index)
			g_fat12DiagnosticDisk.Bytes[3 * 512 + index] = fileContents[index];

		const BlockDevice device = {
			&g_fat12DiagnosticDisk, &Fat12DiagnosticOperations, 16, 512, TRUE
		};
		FATVolume volume{};
		const BlockIoStatus mountStatus = FATVolume::Mount(device, 0, 16, &volume);
		FATFileReference fileReference{};
		const BlockIoStatus lookupStatus = mountStatus == BlockIoStatus::Success
			? volume.LookupPath(u"HELLO.TXT", &fileReference) : mountStatus;
		UINT8 data[4]{};
		UINTN bytesRead = 0;
		const BlockIoStatus readStatus = lookupStatus == BlockIoStatus::Success
			? volume.ReadFileAt(fileReference.FatEntry, 1, 3, data, &bytesRead) : lookupStatus;
		const BOOLEAN offsetReadPassed = readStatus == BlockIoStatus::Success && bytesRead == 3 &&
			data[0] == 'E' && data[1] == 'L' && data[2] == 'L';
		bytesRead = 0;
		const BlockIoStatus partialStatus = lookupStatus == BlockIoStatus::Success
			? volume.ReadFileAt(fileReference.FatEntry, 4, sizeof(data), data, &bytesRead) : lookupStatus;
		const BOOLEAN partialReadPassed = partialStatus == BlockIoStatus::Success && bytesRead == 1 && data[0] == 'O';
		const BOOLEAN mountedAndRead = mountStatus == BlockIoStatus::Success && volume.IsMounted() &&
			volume.GetType() == FATType::FAT12 && lookupStatus == BlockIoStatus::Success &&
			fileReference.Type == FATType::FAT12 && offsetReadPassed && partialReadPassed;
		WriteDiagnosticResult(console, u8"FAT12 mount, root lookup, and offset reads",
			mountedAndRead ? u8"PASS" : u8"FAIL");

		g_fat12DiagnosticDisk.Bytes[13] = 0;
		FATVolume invalidVolume{};
		const BlockIoStatus invalidBpbStatus = FATVolume::Mount(device, 0, 16, &invalidVolume);
		const BOOLEAN invalidBpbRejected = invalidBpbStatus == BlockIoStatus::InvalidParameters &&
			!invalidVolume.IsMounted();
		WriteDiagnosticResult(console, u8"FAT12 mount rejects invalid cluster geometry",
			invalidBpbRejected ? u8"PASS" : u8"FAIL");

		g_fat12DiagnosticsPassed = mountedAndRead && invalidBpbRejected;
		return g_fat12DiagnosticsPassed;
	}

	BOOLEAN RunExtDiagnostics(Kernel::System::Console& console)
	{
		using Kernel::IO::BlockIoStatus;
		using Kernel::IO::BlockDevice;
		using Kernel::FileSystem::VolumeHandle;
		using Kernel::System::IO::FileSystems::Ext::ExtFileInformation;
		using Kernel::System::IO::FileSystems::Ext::ExtVolume;

		for (UINTN index = 0; index < sizeof(g_extDiagnosticDisk.Bytes); ++index)
			g_extDiagnosticDisk.Bytes[index] = 0;
		UINT8* superBlock = g_extDiagnosticDisk.Bytes + 1024;
		WriteDiagnosticUInt32LE(superBlock, 16);
		WriteDiagnosticUInt32LE(superBlock + 4, 16);
		WriteDiagnosticUInt32LE(superBlock + 20, 1);
		WriteDiagnosticUInt32LE(superBlock + 24, 0);
		WriteDiagnosticUInt32LE(superBlock + 32, 16);
		WriteDiagnosticUInt32LE(superBlock + 40, 16);
		WriteDiagnosticUInt16LE(superBlock + 56, 0xEF53);
		WriteDiagnosticUInt16LE(superBlock + 58, 1);
		WriteDiagnosticUInt32LE(superBlock + 76, 1);
		WriteDiagnosticUInt16LE(superBlock + 88, 128);
		WriteDiagnosticUInt32LE(superBlock + 96, 0x0002);
		WriteDiagnosticUInt32LE(g_extDiagnosticDisk.Bytes + 2 * 1024 + 8, 5);

		UINT8* rootInode = g_extDiagnosticDisk.Bytes + 5 * 1024 + 128;
		WriteDiagnosticUInt16LE(rootInode, 0x41ED);
		WriteDiagnosticUInt32LE(rootInode + 4, 1024);
		WriteDiagnosticUInt32LE(rootInode + 40, 9);
		UINT8* fileInode = g_extDiagnosticDisk.Bytes + 5 * 1024 + 2 * 128;
		WriteDiagnosticUInt16LE(fileInode, 0x81A4);
		WriteDiagnosticUInt32LE(fileInode + 4, 5);
		WriteDiagnosticUInt32LE(fileInode + 40, 10);

		UINT8* directory = g_extDiagnosticDisk.Bytes + 9 * 1024;
		WriteDiagnosticUInt32LE(directory, 2);
		WriteDiagnosticUInt16LE(directory + 4, 12);
		directory[6] = 1;
		directory[7] = 2;
		directory[8] = '.';
		WriteDiagnosticUInt32LE(directory + 12, 2);
		WriteDiagnosticUInt16LE(directory + 16, 12);
		directory[18] = 2;
		directory[19] = 2;
		directory[20] = '.';
		directory[21] = '.';
		WriteDiagnosticUInt32LE(directory + 24, 3);
		WriteDiagnosticUInt16LE(directory + 28, 1000);
		directory[30] = 9;
		directory[31] = 1;
		const UINT8 fileName[] = { 'h', 'e', 'l', 'l', 'o', '.', 't', 'x', 't' };
		for (UINTN index = 0; index < sizeof(fileName); ++index)
			directory[32 + index] = fileName[index];
		const UINT8 fileContents[] = { 'H', 'E', 'L', 'L', 'O' };
		for (UINTN index = 0; index < sizeof(fileContents); ++index)
			g_extDiagnosticDisk.Bytes[10 * 1024 + index] = fileContents[index];

		BlockDevice device = {
			&g_extDiagnosticDisk, &ExtDiagnosticOperations, 32, 512, TRUE
		};
		VolumeHandle volumeHandle = VolumeHandle::Create(&device, 0, 32);
		ExtVolume volume{};
		const BlockIoStatus mountStatus = ExtVolume::Mount(volumeHandle, &volume);
		ExtFileInformation fileInformation{};
		const BlockIoStatus lookupStatus = mountStatus == BlockIoStatus::Success
			? volume.Lookup(u"hello.txt", &fileInformation) : mountStatus;
		UINT8 data[4]{};
		UINTN bytesRead = 0;
		const BlockIoStatus readStatus = lookupStatus == BlockIoStatus::Success
			? volume.ReadFileAt(fileInformation, 1, 3, data, &bytesRead) : lookupStatus;
		const BOOLEAN offsetReadPassed = readStatus == BlockIoStatus::Success && bytesRead == 3 &&
			data[0] == 'E' && data[1] == 'L' && data[2] == 'L';
		bytesRead = 0;
		const BlockIoStatus endStatus = lookupStatus == BlockIoStatus::Success
			? volume.ReadFileAt(fileInformation, 5, sizeof(data), data, &bytesRead) : lookupStatus;
		const BOOLEAN endOfFilePassed = endStatus == BlockIoStatus::Success && bytesRead == 0;
		const BlockIoStatus outOfRangeStatus = lookupStatus == BlockIoStatus::Success
			? volume.ReadFileAt(fileInformation, 6, 1, data, &bytesRead) : lookupStatus;
		g_extDiagnosticsPassed = mountStatus == BlockIoStatus::Success && volume.IsMounted() &&
			lookupStatus == BlockIoStatus::Success && fileInformation.InodeNumber == 3 &&
			fileInformation.Size == 5 && offsetReadPassed && endOfFilePassed &&
			outOfRangeStatus == BlockIoStatus::OutOfRange;
		WriteDiagnosticResult(console, u8"Ext2 mount, path lookup, range read, and EOF bounds",
			g_extDiagnosticsPassed ? u8"PASS" : u8"FAIL");
		return g_extDiagnosticsPassed;
	}

	BOOLEAN RunExFatDiagnostics(Kernel::System::Console& console)
	{
		using Kernel::IO::BlockIoStatus;
		using Kernel::IO::BlockDevice;
		using Kernel::System::IO::FileSystems::FAT::ExFATBootSector;
		using Kernel::System::IO::FileSystems::FAT::FATType;
		using Kernel::System::IO::FileSystems::FAT::FATVolume;

		for (UINTN index = 0; index < sizeof(g_exFatDiagnosticDisk.Bytes); ++index)
			g_exFatDiagnosticDisk.Bytes[index] = 0;
		ExFATBootSector boot{};
		const CHAR exFatName[8] = { 'E', 'X', 'F', 'A', 'T', ' ', ' ', ' ' };
		for (UINTN index = 0; index < sizeof(exFatName); ++index)
			boot.fs_name[index] = exFatName[index];
		boot.volume_length = 30;
		boot.fat_offset = 24;
		boot.fat_length = 1;
		boot.cluster_heap_offset = 25;
		boot.cluster_count = 5;
		boot.root_dir_cluster = 2;
		boot.bytes_per_sector_shift = 9;
		boot.sectors_per_cluster_shift = 0;
		boot.number_of_fats = 1;
		boot.boot_signature_word = 0xAA55;
		auto* bootBytes = reinterpret_cast<const UINT8*>(&boot);
		for (UINTN index = 0; index < sizeof(boot); ++index)
			g_exFatDiagnosticDisk.Bytes[index] = bootBytes[index];

		UINT32 checksum = 0;
		for (UINTN sectorIndex = 0; sectorIndex < 11; ++sectorIndex)
		{
			for (UINTN byteIndex = 0; byteIndex < 512; ++byteIndex)
			{
				if (sectorIndex == 0 && (byteIndex == 106 || byteIndex == 107 || byteIndex == 112))
					continue;
				checksum = (checksum >> 1) | (checksum << 31);
				checksum += g_exFatDiagnosticDisk.Bytes[sectorIndex * 512 + byteIndex];
			}
		}
		for (UINTN offset = 0; offset < 512; offset += sizeof(UINT32))
			WriteDiagnosticUInt32LE(g_exFatDiagnosticDisk.Bytes + 11 * 512 + offset, checksum);

		const BlockDevice device = {
			&g_exFatDiagnosticDisk, &ExFatDiagnosticOperations, 32, 512, TRUE
		};
		FATVolume volume{};
		const BlockIoStatus mountStatus = FATVolume::Mount(device, 0, 32, &volume);
		const BOOLEAN mounted = mountStatus == BlockIoStatus::Success && volume.IsMounted() &&
			volume.GetType() == FATType::ExFAT;
		g_exFatDiagnosticDisk.Bytes[11 * 512] ^= 1;
		FATVolume invalidVolume{};
		const BlockIoStatus invalidChecksumStatus = FATVolume::Mount(device, 0, 32, &invalidVolume);
		const BOOLEAN checksumRejected = invalidChecksumStatus == BlockIoStatus::IoError &&
			!invalidVolume.IsMounted();
		g_exFatDiagnosticsPassed = mounted && checksumRejected;
		WriteDiagnosticResult(console, u8"exFAT boot-region mount and checksum rejection",
			g_exFatDiagnosticsPassed ? u8"PASS" : u8"FAIL");
		return g_exFatDiagnosticsPassed;
	}
#endif //_DEBUG

#if defined(KERNEL_ARCH_ARM64) && defined(_DEBUG)
	BOOLEAN RunArm64VirtualMemoryDiagnostics(Kernel::System::Console& console)
	{
		using namespace Kernel::Memory;
		AddressSpace firstAddressSpace;
		AddressSpace secondAddressSpace;
		const BOOLEAN firstCreated = VirtualMemoryManager::CreateAddressSpace(firstAddressSpace) ==
			VirtualMemoryStatus::Success;
		const BOOLEAN secondCreated = VirtualMemoryManager::CreateAddressSpace(secondAddressSpace) ==
			VirtualMemoryStatus::Success;
		UserPage firstPage;
		UserPage secondPage;
		const BOOLEAN firstPageAllocated = firstCreated &&
			PageAllocator::AllocateUserPage(firstPage) == Status::Success;
		const BOOLEAN secondPageAllocated = secondCreated &&
			PageAllocator::AllocateUserPage(secondPage) == Status::Success;
		const UINT64 firstPhysicalAddress = firstPageAllocated ? firstPage.GetPhysicalAddress() : 0;
		const UINT64 secondPhysicalAddress = secondPageAllocated ? secondPage.GetPhysicalAddress() : 0;
		if (firstPageAllocated)
			*static_cast<volatile UINT8*>(firstPage.GetAddress()) = 0x5A;
		if (secondPageAllocated)
			*static_cast<volatile UINT8*>(secondPage.GetAddress()) = 0xA5;
		const UINT64 firstBase = firstCreated ? firstAddressSpace.GetUserAddressBase() : 0;
		const UINT64 secondBase = secondCreated ? secondAddressSpace.GetUserAddressBase() : 0;
		const VirtualMemoryStatus firstMapStatus = firstPageAllocated
			? VirtualMemoryManager::MapUserPage(firstAddressSpace, firstBase,
				static_cast<UserPage&&>(firstPage), PagePermissions::None)
			: VirtualMemoryStatus::OutOfMemory;
		const VirtualMemoryStatus secondMapStatus = secondPageAllocated
			? VirtualMemoryManager::MapUserPage(secondAddressSpace, secondBase,
				static_cast<UserPage&&>(secondPage), PagePermissions::None)
			: VirtualMemoryStatus::OutOfMemory;
		const BOOLEAN firstMapped = firstMapStatus == VirtualMemoryStatus::Success;
		const BOOLEAN secondMapped = secondMapStatus == VirtualMemoryStatus::Success;
		const BOOLEAN firstPageReleased = !firstPageAllocated || firstMapped ||
			firstPage.Release() == Status::Success;
		const BOOLEAN secondPageReleased = !secondPageAllocated || secondMapped ||
			secondPage.Release() == Status::Success;
		UINT64 translatedFirst = 0;
		UINT64 translatedSecond = 0;
		const BOOLEAN translationsIsolated = firstCreated && secondCreated && firstBase == secondBase &&
			firstMapped && secondMapped &&
			VirtualMemoryManager::TranslateUserAddress(firstAddressSpace, firstBase, &translatedFirst) ==
			VirtualMemoryStatus::Success && translatedFirst == firstPhysicalAddress &&
			VirtualMemoryManager::TranslateUserAddress(secondAddressSpace, secondBase, &translatedSecond) ==
			VirtualMemoryStatus::Success && translatedSecond == secondPhysicalAddress &&
			translatedFirst != translatedSecond;
		const BOOLEAN firstSwitched = firstMapped && VirtualMemoryManager::SwitchAddressSpace(firstAddressSpace) ==
			VirtualMemoryStatus::Success;
		const BOOLEAN firstValueVisible = firstSwitched &&
			*reinterpret_cast<volatile const UINT8*>(static_cast<UINTN>(firstBase)) == 0x5A;
		const BOOLEAN secondSwitched = secondMapped && VirtualMemoryManager::SwitchAddressSpace(secondAddressSpace) ==
			VirtualMemoryStatus::Success;
		const BOOLEAN secondValueVisible = secondSwitched &&
			*reinterpret_cast<volatile const UINT8*>(static_cast<UINTN>(secondBase)) == 0xA5;
		const BOOLEAN returnedToKernel = VirtualMemoryManager::SwitchToKernelAddressSpace() ==
			VirtualMemoryStatus::Success;
		const BOOLEAN firstUnmapped = firstMapped && returnedToKernel &&
			VirtualMemoryManager::UnmapUserPage(firstAddressSpace, firstBase) == VirtualMemoryStatus::Success;
		const BOOLEAN secondUnmapped = secondMapped && returnedToKernel &&
			VirtualMemoryManager::UnmapUserPage(secondAddressSpace, secondBase) == VirtualMemoryStatus::Success;
		if (firstPage.IsValid())
			firstPage.Release();
		if (secondPage.IsValid())
			secondPage.Release();
		const BOOLEAN firstDestroyed = firstCreated && returnedToKernel &&
			VirtualMemoryManager::DestroyAddressSpace(firstAddressSpace) == VirtualMemoryStatus::Success;
		const BOOLEAN secondDestroyed = secondCreated && returnedToKernel &&
			VirtualMemoryManager::DestroyAddressSpace(secondAddressSpace) == VirtualMemoryStatus::Success;
		const BOOLEAN userMappingsPassed = firstCreated && secondCreated && translationsIsolated &&
			firstValueVisible && secondValueVisible && firstPageReleased && secondPageReleased &&
			firstUnmapped && secondUnmapped && firstDestroyed && secondDestroyed;
		WriteDiagnosticResult(console, u8"40-bit user ranges isolate same-VA mappings",
			userMappingsPassed ? u8"PASS" : u8"FAIL");

		AddressSpace sharedAddressSpace;
		const BOOLEAN sharedCreated = VirtualMemoryManager::CreateAddressSpace(sharedAddressSpace) ==
			VirtualMemoryStatus::Success;
		KernelVirtualRange kernelRange;
		const BOOLEAN rangeReserved = VirtualMemoryManager::ReserveKernelVirtualRange(1, kernelRange) ==
			VirtualMemoryStatus::Success && kernelRange.IsValid();
		VOID_PTR kernelPage = rangeReserved ? PageAllocator::AllocatePagesZeroed(1) : nullptr;
		const UINT64 kernelPhysicalAddress = static_cast<UINT64>(reinterpret_cast<UINTN>(kernelPage));
		const BOOLEAN kernelMapped = kernelPage != nullptr && VirtualMemoryManager::MapKernelPage(
			kernelRange, 0, kernelPhysicalAddress, PagePermissions::Writable) == VirtualMemoryStatus::Success;
		const BOOLEAN outOfRangeMappingRejected = kernelMapped && VirtualMemoryManager::MapKernelPage(
			kernelRange, 1, kernelPhysicalAddress, PagePermissions::Writable) ==
			VirtualMemoryStatus::InvalidParameters;
		if (kernelMapped)
			*static_cast<volatile UINT8*>(kernelPage) = 0x5A;
		UINT64 translatedKernelAddress = 0;
		const BOOLEAN kernelTranslation = kernelMapped && VirtualMemoryManager::TranslateKernelAddress(
			kernelRange.GetUsableBaseAddress(), &translatedKernelAddress) == VirtualMemoryStatus::Success &&
			translatedKernelAddress == kernelPhysicalAddress;
		const BOOLEAN lowerGuardUnmapped = rangeReserved && VirtualMemoryManager::TranslateKernelAddress(
			kernelRange.GetReservedBaseAddress(), &translatedKernelAddress) == VirtualMemoryStatus::AddressNotMapped;
		const BOOLEAN upperGuardUnmapped = rangeReserved && VirtualMemoryManager::TranslateKernelAddress(
			kernelRange.GetUpperGuardAddress(), &translatedKernelAddress) == VirtualMemoryStatus::AddressNotMapped;
		const VirtualMemoryStatus releaseWhileMappedStatus = kernelMapped
			? VirtualMemoryManager::ReleaseKernelVirtualRange(kernelRange)
			: VirtualMemoryStatus::InvalidParameters;
		const BOOLEAN mappedRangeProtected = kernelMapped && releaseWhileMappedStatus ==
			VirtualMemoryStatus::KernelRangeStillMapped;
		const BOOLEAN sharedSwitched = sharedCreated && VirtualMemoryManager::SwitchAddressSpace(sharedAddressSpace) ==
			VirtualMemoryStatus::Success;
		const BOOLEAN sharedRead = sharedSwitched &&
			*reinterpret_cast<volatile const UINT8*>(static_cast<UINTN>(kernelRange.GetUsableBaseAddress())) == 0x5A;
		if (sharedRead)
			*reinterpret_cast<volatile UINT8*>(static_cast<UINTN>(kernelRange.GetUsableBaseAddress())) = 0xA5;
		const BOOLEAN sharedRootRestored = VirtualMemoryManager::SwitchToKernelAddressSpace() ==
			VirtualMemoryStatus::Success;
		const BOOLEAN sharedWrite = sharedRootRestored && kernelMapped &&
			*static_cast<volatile const UINT8*>(kernelPage) == 0xA5;
		const BOOLEAN sharedDestroyed = sharedCreated && sharedRootRestored &&
			VirtualMemoryManager::DestroyAddressSpace(sharedAddressSpace) == VirtualMemoryStatus::Success;
		const BOOLEAN kernelUnmapped = kernelMapped && VirtualMemoryManager::UnmapKernelPage(kernelRange, 0) ==
			VirtualMemoryStatus::Success;
		const BOOLEAN rangeReleased = rangeReserved && (!kernelMapped || kernelUnmapped) &&
			VirtualMemoryManager::ReleaseKernelVirtualRange(kernelRange) == VirtualMemoryStatus::Success;
		const BOOLEAN kernelPageFreed = kernelPage != nullptr && (!kernelMapped || kernelUnmapped) &&
			PageAllocator::FreePages(kernelPage, 1) == Status::Success;
		const BOOLEAN sharedKernelMappingPassed = rangeReserved && kernelMapped && kernelTranslation &&
			outOfRangeMappingRejected && lowerGuardUnmapped && upperGuardUnmapped && mappedRangeProtected &&
			sharedRead && sharedWrite && sharedDestroyed && kernelUnmapped && rangeReleased && kernelPageFreed;
		WriteDiagnosticResult(console, u8"shared kernel mapping, translation, and guard pages",
			sharedKernelMappingPassed ? u8"PASS" : u8"FAIL");

		KernelStack stack;
		const BOOLEAN stackAllocated = stack.Allocate(2 * VirtualMemoryPageSize + 1, 64) ==
			KernelStackStatus::Success && stack.IsAllocated();
		const UINT64 stackBase = stack.GetUsableBaseAddress();
		UINT64 translatedStackAddress = 0;
		const BOOLEAN stackMapping = stackAllocated && VirtualMemoryManager::TranslateKernelAddress(
			stackBase, &translatedStackAddress) == VirtualMemoryStatus::Success;
		const BOOLEAN stackGuards = stackAllocated && VirtualMemoryManager::TranslateKernelAddress(
			stack.GetLowerGuardAddress(), &translatedStackAddress) == VirtualMemoryStatus::AddressNotMapped &&
			VirtualMemoryManager::TranslateKernelAddress(stack.GetUpperGuardAddress(), &translatedStackAddress) ==
			VirtualMemoryStatus::AddressNotMapped;
		const BOOLEAN stackPermissions = stackAllocated && HasSupervisorWritableNxKernelStack(
			stack.GetUsableBaseAddress(), stack.GetTopAddress());
		if (stackAllocated)
		{
			*reinterpret_cast<volatile UINT8*>(static_cast<UINTN>(stackBase)) = 0x5A;
			*reinterpret_cast<volatile UINT8*>(static_cast<UINTN>(stack.GetTopAddress() - 1)) = 0xA5;
		}
		const BOOLEAN stackReferenceRetained = stackAllocated &&
			stack.RetainForExecutionContext() == KernelStackStatus::Success;
		const BOOLEAN activeStackReleaseRejected = stackReferenceRetained &&
			stack.Release() == KernelStackStatus::ExecutionContextActive &&
			stack.GetExecutionContextReferenceCount() == 1;
		const BOOLEAN stackReferenceReleased = stackReferenceRetained &&
			stack.ReleaseExecutionContextReference() == KernelStackStatus::Success;
		const BOOLEAN stackReleased = stackAllocated && stackReferenceReleased &&
			stack.Release() == KernelStackStatus::Success;
		const BOOLEAN stackUnmapped = stackReleased && VirtualMemoryManager::TranslateKernelAddress(
			stackBase, &translatedStackAddress) == VirtualMemoryStatus::AddressNotMapped;
		const BOOLEAN stackCleanupComplete = stack.GetExecutionContextReferenceCount() == 0 &&
			!stack.HasResources();
		const BOOLEAN guardedStackPassed = stackMapping && stackGuards && stackPermissions &&
			activeStackReleaseRejected && stackReleased && stackUnmapped && stackCleanupComplete;
		WriteDiagnosticResult(console, u8"guarded ARM64 stack permissions and execution lifetime",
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
		const BOOLEAN partialFailurePassed = partialFailureRolledBack &&
			partialFailureCleanupStatus == KernelStackStatus::Success &&
			recoveryAllocationStatus == KernelStackStatus::Success &&
			recoveryReleaseStatus == KernelStackStatus::Success && !recoveryStack.HasResources();
		WriteDiagnosticResult(console, u8"partial guarded stack allocation failure reclaims mappings and pages",
			partialFailurePassed ? u8"PASS" : u8"FAIL");

		const BOOLEAN rangeReservationPassed = RunKernelRangeReservationDiagnostics(console);
		const BOOLEAN userMemoryRangePassed = RunUserMemoryRangeDiagnostics(console);
		return userMappingsPassed && sharedKernelMappingPassed && guardedStackPassed &&
			partialFailurePassed && rangeReservationPassed && userMemoryRangePassed;
	}

#if defined(_DEBUG)
	struct Arm64ContextDiagnosticState
	{
		volatile UINTN Phase = 0;
		volatile UINTN EntryCount = 0;
		volatile UINTN ResumeCount = 0;
		volatile BOOLEAN StackValid = FALSE;
		Kernel::System::Architecture::CpuArchitectureStatus ResumeStatus =
			Kernel::System::Architecture::CpuArchitectureStatus::UnsupportedArchitecture;
	};

	alignas(16) UINT8 g_arm64ContextDiagnosticStack[16 * 1024]{};
	alignas(64) Kernel::System::Architecture::CpuContextARM64 g_arm64ContextDiagnosticContext{};
	alignas(64) Kernel::System::Architecture::CpuContextARM64 g_arm64ContextDiagnosticReturnContext{};

	void Arm64ContextDiagnosticEntry(VOID_PTR argument)
	{
		auto* state = static_cast<Arm64ContextDiagnosticState*>(argument);
		if (state == nullptr)
			return;

		UINT8 stackMarker = 0;
		const UINTN stackAddress = reinterpret_cast<UINTN>(&stackMarker);
		const UINTN stackStart = reinterpret_cast<UINTN>(g_arm64ContextDiagnosticStack);
		state->StackValid = stackAddress >= stackStart &&
			stackAddress - stackStart < sizeof(g_arm64ContextDiagnosticStack);
		++state->EntryCount;
		state->Phase = 1;
		state->ResumeStatus = Kernel::System::Architecture::CpuArchitecture::SwitchContext(
			&g_arm64ContextDiagnosticContext, &g_arm64ContextDiagnosticReturnContext);
		if (state->ResumeStatus == Kernel::System::Architecture::CpuArchitectureStatus::Success)
		{
			++state->ResumeCount;
			state->Phase = 2;
		}
		else
			state->Phase = 3;
	}

	BOOLEAN RunArm64ContextSwitchDiagnostics(Kernel::System::Console& console)
	{
		using Kernel::System::Architecture::CpuArchitecture;
		using Kernel::System::Architecture::CpuArchitectureStatus;

		Arm64ContextDiagnosticState state{};
		const CpuArchitectureStatus initializeStatus = CpuArchitecture::InitializeContext(
			&g_arm64ContextDiagnosticContext, g_arm64ContextDiagnosticStack,
			sizeof(g_arm64ContextDiagnosticStack), &Arm64ContextDiagnosticEntry, &state,
			&g_arm64ContextDiagnosticReturnContext);
		const CpuArchitectureStatus firstSwitchStatus = initializeStatus == CpuArchitectureStatus::Success
			? CpuArchitecture::SwitchContext(&g_arm64ContextDiagnosticReturnContext,
				&g_arm64ContextDiagnosticContext)
			: initializeStatus;
		const CpuArchitectureStatus resumeSwitchStatus = firstSwitchStatus == CpuArchitectureStatus::Success &&
			state.Phase == 1
			? CpuArchitecture::SwitchContext(&g_arm64ContextDiagnosticReturnContext,
				&g_arm64ContextDiagnosticContext)
			: CpuArchitectureStatus::InvalidParameters;
		const BOOLEAN passed = initializeStatus == CpuArchitectureStatus::Success &&
			firstSwitchStatus == CpuArchitectureStatus::Success &&
			resumeSwitchStatus == CpuArchitectureStatus::Success && state.Phase == 2 &&
			state.EntryCount == 1 && state.ResumeCount == 1 && state.StackValid &&
			state.ResumeStatus == CpuArchitectureStatus::Success;
		WriteDiagnosticResult(console, u8"ARM64 context suspend/resume and execution stack",
			passed ? u8"PASS" : u8"FAIL");
		return passed;
	}

	struct Arm64ThreadDiagnosticState
	{
		UINTN EntryCount[2]{};
		UINTN ResumeCount[2]{};
		BOOLEAN PeerEnteredBeforeResume[2]{};
		Kernel::System::Processes::ThreadManagerStatus YieldStatus[2]
		{
			Kernel::System::Processes::ThreadManagerStatus::InvalidState,
			Kernel::System::Processes::ThreadManagerStatus::InvalidState
		};
	};

	struct Arm64ThreadDiagnosticArgument
	{
		Arm64ThreadDiagnosticState* State = nullptr;
		UINTN ThreadIndex = 0;
	};

	void Arm64CooperativeThreadDiagnosticEntry(VOID_PTR argument)
	{
		auto* threadArgument = static_cast<Arm64ThreadDiagnosticArgument*>(argument);
		if (threadArgument == nullptr || threadArgument->State == nullptr || threadArgument->ThreadIndex > 1)
			return;

		auto& state = *threadArgument->State;
		const UINTN threadIndex = threadArgument->ThreadIndex;
		++state.EntryCount[threadIndex];
		state.YieldStatus[threadIndex] = Kernel::System::Processes::ThreadManager::Yield();
		state.PeerEnteredBeforeResume[threadIndex] = state.EntryCount[threadIndex ^ 1] == 1;
		if (state.YieldStatus[threadIndex] == Kernel::System::Processes::ThreadManagerStatus::Success)
			++state.ResumeCount[threadIndex];
	}

	BOOLEAN RunArm64CooperativeThreadDiagnostics(Kernel::System::Console& console)
	{
		using Kernel::System::Processes::KernelThreadId;
		using Kernel::System::Processes::KernelThreadInformation;
		using Kernel::System::Processes::KernelThreadState;
		using Kernel::System::Processes::KernelThreadStackBoundsForTesting;
		using Kernel::System::Processes::ThreadManager;
		using Kernel::System::Processes::ThreadManagerStatus;
		const BOOLEAN schedulerStackAllocationRollbackPassed =
			RunSchedulerStackAllocationRollbackDiagnostic(console);

		const ThreadManagerStatus stackFailureArmed = ThreadManager::FailNextStackAllocationForTesting();
		KernelThreadId failedStackThreadId = 1;
		const ThreadManagerStatus stackFailureStatus = stackFailureArmed == ThreadManagerStatus::Success
			? ThreadManager::CreateKernelThread(&Arm64CooperativeThreadDiagnosticEntry, nullptr,
				&failedStackThreadId)
			: stackFailureArmed;
		const BOOLEAN stackFailurePassed = stackFailureArmed == ThreadManagerStatus::Success &&
			stackFailureStatus == ThreadManagerStatus::OutOfMemory && failedStackThreadId == 0;
		WriteDiagnosticResult(console, u8"ARM64 failed stack allocation rolls back thread state",
			stackFailurePassed ? u8"PASS" : u8"FAIL");

		const ThreadManagerStatus contextFailureArmed = ThreadManager::FailNextContextInitializationForTesting();
		KernelThreadId failedContextThreadId = 1;
		const ThreadManagerStatus contextFailureStatus = contextFailureArmed == ThreadManagerStatus::Success
			? ThreadManager::CreateKernelThread(&Arm64CooperativeThreadDiagnosticEntry, nullptr,
				&failedContextThreadId)
			: contextFailureArmed;
		const BOOLEAN contextFailurePassed = contextFailureArmed == ThreadManagerStatus::Success &&
			contextFailureStatus == ThreadManagerStatus::ContextFailure && failedContextThreadId == 0;
		WriteDiagnosticResult(console, u8"ARM64 failed context initialization releases guarded stack",
			contextFailurePassed ? u8"PASS" : u8"FAIL");

		Arm64ThreadDiagnosticState state{};
		Arm64ThreadDiagnosticArgument arguments[2] = { { &state, 0 },{ &state, 1 } };
		KernelThreadId threadIds[2]{};
		const ThreadManagerStatus firstCreateStatus = ThreadManager::CreateKernelThread(
			&Arm64CooperativeThreadDiagnosticEntry, &arguments[0], &threadIds[0]);
		const ThreadManagerStatus secondCreateStatus = firstCreateStatus == ThreadManagerStatus::Success
			? ThreadManager::CreateKernelThread(&Arm64CooperativeThreadDiagnosticEntry,
				&arguments[1], &threadIds[1])
			: firstCreateStatus;
		KernelThreadStackBoundsForTesting stackBounds[2]{};
		const ThreadManagerStatus firstBoundsStatus = threadIds[0] != 0
			? ThreadManager::GetStackBoundsForTesting(threadIds[0], &stackBounds[0]) : firstCreateStatus;
		const ThreadManagerStatus secondBoundsStatus = threadIds[1] != 0
			? ThreadManager::GetStackBoundsForTesting(threadIds[1], &stackBounds[1]) : secondCreateStatus;
		UINT64 translatedGuard = 0;
		const auto firstLowerGuardStatus = firstBoundsStatus == ThreadManagerStatus::Success
			? Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(
				stackBounds[0].StackLowerGuardAddress, &translatedGuard)
			: Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
		const auto firstUpperGuardStatus = firstBoundsStatus == ThreadManagerStatus::Success
			? Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(
				stackBounds[0].StackUpperGuardAddress, &translatedGuard)
			: Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
		const auto secondLowerGuardStatus = secondBoundsStatus == ThreadManagerStatus::Success
			? Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(
				stackBounds[1].StackLowerGuardAddress, &translatedGuard)
			: Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
		const auto secondUpperGuardStatus = secondBoundsStatus == ThreadManagerStatus::Success
			? Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(
				stackBounds[1].StackUpperGuardAddress, &translatedGuard)
			: Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
		const BOOLEAN guardedThreadStacksPassed = firstBoundsStatus == ThreadManagerStatus::Success &&
			secondBoundsStatus == ThreadManagerStatus::Success &&
			stackBounds[0].StackUsableBaseAddress - stackBounds[0].StackLowerGuardAddress ==
			Kernel::Memory::VirtualMemoryPageSize &&
			stackBounds[0].StackTopAddress - stackBounds[0].StackUsableBaseAddress ==
			4 * Kernel::Memory::VirtualMemoryPageSize &&
			stackBounds[0].StackUpperGuardAddress == stackBounds[0].StackTopAddress &&
			stackBounds[1].StackUsableBaseAddress - stackBounds[1].StackLowerGuardAddress ==
			Kernel::Memory::VirtualMemoryPageSize &&
			stackBounds[1].StackTopAddress - stackBounds[1].StackUsableBaseAddress ==
			4 * Kernel::Memory::VirtualMemoryPageSize &&
			stackBounds[1].StackUpperGuardAddress == stackBounds[1].StackTopAddress &&
			stackBounds[0].StackExecutionContextReferences == 1 &&
			stackBounds[1].StackExecutionContextReferences == 1 &&
			firstLowerGuardStatus == Kernel::Memory::VirtualMemoryStatus::AddressNotMapped &&
			firstUpperGuardStatus == Kernel::Memory::VirtualMemoryStatus::AddressNotMapped &&
			secondLowerGuardStatus == Kernel::Memory::VirtualMemoryStatus::AddressNotMapped &&
			secondUpperGuardStatus == Kernel::Memory::VirtualMemoryStatus::AddressNotMapped &&
			HasSupervisorWritableNxKernelStack(stackBounds[0].StackUsableBaseAddress,
				stackBounds[0].StackTopAddress) &&
			HasSupervisorWritableNxKernelStack(stackBounds[1].StackUsableBaseAddress,
				stackBounds[1].StackTopAddress) &&
			GuardedStackReservationsAreDisjoint(stackBounds[0].StackLowerGuardAddress,
				stackBounds[0].StackUpperGuardAddress, stackBounds[1].StackLowerGuardAddress,
				stackBounds[1].StackUpperGuardAddress);
		WriteDiagnosticResult(console, u8"ARM64 thread stacks are distinct, guarded supervisor RW/NX mappings",
			guardedThreadStacksPassed ? u8"PASS" : u8"FAIL");
#if defined(MYOS_TEST_ARM64_GUARDED_KERNEL_STACK_FAULT)
		if (guardedThreadStacksPassed)
		{
			WriteDiagnosticText(console, u8"[M03] ARM64 lower-guard address=");
			WriteDiagnosticHex64(console, stackBounds[0].StackLowerGuardAddress);
			WriteDiagnosticText(console, u8"; triggering isolated lower thread-stack guard fault.\r\n");
			*reinterpret_cast<volatile UINT8*>(static_cast<UINTN>(stackBounds[0].StackLowerGuardAddress)) = 0xA5;
			WriteDiagnosticResult(console, u8"ARM64 guarded thread-stack fault probe", u8"FAIL");
		}
#endif

		const ThreadManagerStatus runStatus = firstCreateStatus == ThreadManagerStatus::Success
			? ThreadManager::Run() : firstCreateStatus;
		const BOOLEAN schedulerStackOwnershipPassed = RunSchedulerStackOwnershipDiagnostic(console);
		const BOOLEAN stacksReleasedAfterQuiescence = threadIds[0] != 0 && threadIds[1] != 0 &&
			ThreadManager::GetStackBoundsForTesting(threadIds[0], &stackBounds[0]) ==
			ThreadManagerStatus::InvalidState &&
			ThreadManager::GetStackBoundsForTesting(threadIds[1], &stackBounds[1]) ==
			ThreadManagerStatus::InvalidState;
		WriteDiagnosticResult(console, u8"ARM64 thread stacks released after context quiescence",
			stacksReleasedAfterQuiescence ? u8"PASS" : u8"FAIL");

		BOOLEAN releasePassed = TRUE;
		for (UINTN index = 0; index < 2; ++index)
		{
			KernelThreadInformation information{};
			const ThreadManagerStatus informationStatus = threadIds[index] != 0
				? ThreadManager::GetInformation(threadIds[index], &information)
				: ThreadManagerStatus::InvalidThread;
			const ThreadManagerStatus releaseStatus = informationStatus == ThreadManagerStatus::Success &&
				information.State == KernelThreadState::Terminated
				? ThreadManager::Release(threadIds[index]) : ThreadManagerStatus::InvalidState;
			releasePassed = releasePassed && releaseStatus == ThreadManagerStatus::Success;
		}

		const BOOLEAN passed = schedulerStackAllocationRollbackPassed && schedulerStackOwnershipPassed &&
			stackFailurePassed && contextFailurePassed && guardedThreadStacksPassed &&
			stacksReleasedAfterQuiescence && firstCreateStatus == ThreadManagerStatus::Success &&
			secondCreateStatus == ThreadManagerStatus::Success && runStatus == ThreadManagerStatus::Success &&
			state.EntryCount[0] == 1 && state.EntryCount[1] == 1 &&
			state.ResumeCount[0] == 1 && state.ResumeCount[1] == 1 &&
			state.PeerEnteredBeforeResume[0] && state.PeerEnteredBeforeResume[1] &&
			state.YieldStatus[0] == ThreadManagerStatus::Success &&
			state.YieldStatus[1] == ThreadManagerStatus::Success && releasePassed;
		WriteDiagnosticResult(console, u8"ARM64 cooperative thread create/yield/reap",
			passed ? u8"PASS" : u8"FAIL");
		return passed;
	}
#endif
#endif

#if defined(KERNEL_ARCH_ARM64) && defined(_DEBUG)
	struct Arm64TimerPreemptionDiagnosticState
	{
		volatile BOOLEAN PeerStarted = FALSE;
		volatile BOOLEAN FirstThreadObservedPeer = FALSE;
		volatile BOOLEAN FirstThreadTimedOut = FALSE;
		volatile UINT64 FirstThreadProgress = 0;
		volatile UINT64 PeerProgress = 0;
	};

	void Arm64TimerPreemptionFirstThreadEntry(VOID_PTR argument)
	{
		auto* state = static_cast<Arm64TimerPreemptionDiagnosticState*>(argument);
		if (state == nullptr)
			return;

		UINT64 startTicks = 0;
		if (Kernel::System::Interrupts::InterruptArchitecture::ReadLocalTimerTicks(&startTicks) !=
			Kernel::System::Interrupts::InterruptArchitectureStatus::Success)
		{
			state->FirstThreadTimedOut = TRUE;
			return;
		}

		UINT64 currentTicks = startTicks;
		for (UINTN spin = 0; spin < 100000000; ++spin)
		{
			++state->FirstThreadProgress;
			if (state->PeerStarted)
			{
				state->FirstThreadObservedPeer = TRUE;
				return;
			}
			if (Kernel::System::Interrupts::InterruptArchitecture::ReadLocalTimerTicks(&currentTicks) !=
				Kernel::System::Interrupts::InterruptArchitectureStatus::Success ||
				(currentTicks >= startTicks && currentTicks - startTicks >= 30))
			{
				state->FirstThreadTimedOut = TRUE;
				return;
			}
		}
		state->FirstThreadTimedOut = TRUE;
	}

	void Arm64TimerPreemptionPeerThreadEntry(VOID_PTR argument)
	{
		auto* state = static_cast<Arm64TimerPreemptionDiagnosticState*>(argument);
		if (state == nullptr)
			return;
		++state->PeerProgress;
		state->PeerStarted = TRUE;
	}

	BOOLEAN RunArm64TimerPreemptionDiagnostics(Kernel::System::Console& console)
	{
		using Kernel::System::Processes::KernelThreadId;
		using Kernel::System::Processes::KernelThreadInformation;
		using Kernel::System::Processes::KernelThreadState;
		using Kernel::System::Processes::ThreadManager;
		using Kernel::System::Processes::ThreadManagerStatus;

		if (!g_arm64TimerInterruptDiagnosticPassed)
		{
			WriteDiagnosticResult(console, u8"ARM64 timer preemption interrupts CPU-bound thread",
				u8"SKIP (timer unavailable)");
			return FALSE;
		}

		Arm64TimerPreemptionDiagnosticState state{};
		KernelThreadId threadIds[2]{};
		const ThreadManagerStatus firstCreateStatus = ThreadManager::CreateKernelThread(
			&Arm64TimerPreemptionFirstThreadEntry, &state, &threadIds[0]);
		const ThreadManagerStatus peerCreateStatus = firstCreateStatus == ThreadManagerStatus::Success
			? ThreadManager::CreateKernelThread(&Arm64TimerPreemptionPeerThreadEntry, &state, &threadIds[1])
			: firstCreateStatus;
		const ThreadManagerStatus runStatus = firstCreateStatus == ThreadManagerStatus::Success
			? ThreadManager::Run() : firstCreateStatus;

		BOOLEAN releasePassed = TRUE;
		for (UINTN index = 0; index < 2; ++index)
		{
			if (threadIds[index] == 0)
			{
				releasePassed = FALSE;
				continue;
			}
			KernelThreadInformation information{};
			const ThreadManagerStatus informationStatus = ThreadManager::GetInformation(
				threadIds[index], &information);
			const ThreadManagerStatus releaseStatus = informationStatus == ThreadManagerStatus::Success &&
				information.State == KernelThreadState::Terminated
				? ThreadManager::Release(threadIds[index]) : ThreadManagerStatus::InvalidState;
			releasePassed = releasePassed && releaseStatus == ThreadManagerStatus::Success;
		}

		const BOOLEAN passed = firstCreateStatus == ThreadManagerStatus::Success &&
			peerCreateStatus == ThreadManagerStatus::Success && runStatus == ThreadManagerStatus::Success &&
			state.FirstThreadProgress != 0 && state.PeerProgress == 1 &&
			state.FirstThreadObservedPeer && !state.FirstThreadTimedOut && releasePassed;
		WriteDiagnosticResult(console, u8"ARM64 timer preemption interrupts CPU-bound thread",
			passed ? u8"PASS" : u8"FAIL");
		return passed;
	}
#endif

#if defined(KERNEL_ARCH_X64) && defined(_DEBUG)
	BOOLEAN RunAsyncPreemptionDiagnostics(Kernel::System::Console& console)
	{
		using Kernel::System::Processes::KernelThreadId;
		using Kernel::System::Processes::KernelThreadInformation;
		using Kernel::System::Processes::KernelThreadState;
		using Kernel::System::Processes::ThreadManager;
		using Kernel::System::Processes::ThreadManagerStatus;

		AsyncRegisterDiagnosticState registerState{};
		AsyncRegisterDiagnosticThreadArgument registerArguments[2] =
		{
			{ &registerState, 0 },{ &registerState, 1 }
		};
		KernelThreadId registerThreadIds[2]{};
		const ThreadManagerStatus registerCreateStatus = ThreadManager::CreateKernelThread(
			&AsyncRegisterDiagnosticEntry, &registerArguments[0], &registerThreadIds[0]);
		const ThreadManagerStatus registerSecondCreateStatus = registerCreateStatus == ThreadManagerStatus::Success
			? ThreadManager::CreateKernelThread(&AsyncRegisterDiagnosticEntry,
				&registerArguments[1], &registerThreadIds[1]) : registerCreateStatus;
		const ThreadManagerStatus registerRunStatus = registerCreateStatus == ThreadManagerStatus::Success
			? ThreadManager::Run() : registerCreateStatus;
		BOOLEAN registerReleasePassed = TRUE;
		for (UINTN index = 0; index < 2; ++index)
		{
			KernelThreadInformation information{};
			const ThreadManagerStatus informationStatus = registerThreadIds[index] != 0
				? ThreadManager::GetInformation(registerThreadIds[index], &information)
				: ThreadManagerStatus::InvalidThread;
			const ThreadManagerStatus releaseStatus = informationStatus == ThreadManagerStatus::Success &&
				information.State == KernelThreadState::Terminated
				? ThreadManager::Release(registerThreadIds[index]) : ThreadManagerStatus::InvalidState;
			registerReleasePassed = registerReleasePassed && releaseStatus == ThreadManagerStatus::Success;
		}
		const BOOLEAN registerAndStackStatePassed = registerCreateStatus == ThreadManagerStatus::Success &&
			registerSecondCreateStatus == ThreadManagerStatus::Success && registerRunStatus == ThreadManagerStatus::Success &&
			registerReleasePassed && registerState.Counts[0] != 0 && registerState.Counts[1] != 0 &&
			registerState.PeerProgressAtFinish[0] != 0 && registerState.PeerProgressAtFinish[1] != 0 &&
			registerState.Ready[0] == 1 && registerState.Ready[1] == 1 &&
			registerState.BarrierResults[0] == 1 && registerState.BarrierResults[1] == 1 &&
			registerState.RegisterResults[0] == 1 && registerState.RegisterResults[1] == 1 &&
			registerState.StackResults[0] == 1 && registerState.StackResults[1] == 1 &&
			(registerState.InitialFlags[0] & (1ULL << 9)) != 0 &&
			(registerState.InitialFlags[1] & (1ULL << 9)) != 0 &&
			(registerState.SavedFlags[0] & ((1ULL << 0) | (1ULL << 10))) == ((1ULL << 0) | (1ULL << 10)) &&
			(registerState.SavedFlags[1] & ((1ULL << 0) | (1ULL << 10))) == ((1ULL << 0) | (1ULL << 10));
		WriteDiagnosticResult(console, u8"timer preemption preserves GPRs, RFLAGS, and stack state while both CPU-bound threads progress",
			registerAndStackStatePassed ? u8"PASS" : u8"FAIL");
		if (!registerAndStackStatePassed)
		{
			WriteDiagnosticText(console, u8"[KTEST detail] async register run/status=");
			WriteDiagnosticHex64(console, static_cast<UINT64>(registerRunStatus));
			WriteDiagnosticText(console, u8" counts=");
			WriteDiagnosticHex64(console, registerState.Counts[0]);
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, registerState.Counts[1]);
			WriteDiagnosticText(console, u8" peers=");
			WriteDiagnosticHex64(console, registerState.PeerProgressAtFinish[0]);
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, registerState.PeerProgressAtFinish[1]);
			WriteDiagnosticText(console, u8" ready=");
			WriteDiagnosticHex64(console, registerState.Ready[0]);
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, registerState.Ready[1]);
			WriteDiagnosticText(console, u8" barrier=");
			WriteDiagnosticHex64(console, registerState.BarrierResults[0]);
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, registerState.BarrierResults[1]);
			WriteDiagnosticText(console, u8" results=");
			WriteDiagnosticHex64(console, registerState.RegisterResults[0]);
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, registerState.RegisterResults[1]);
			WriteDiagnosticText(console, u8" flags=");
			WriteDiagnosticHex64(console, registerState.SavedFlags[0]);
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, registerState.SavedFlags[1]);
			WriteDiagnosticText(console, u8" stacks=");
			WriteDiagnosticHex64(console, registerState.StackResults[0]);
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, registerState.StackResults[1]);
			WriteDiagnosticText(console, u8" initial-flags=");
			WriteDiagnosticHex64(console, registerState.InitialFlags[0]);
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, registerState.InitialFlags[1]);
			WriteDiagnosticText(console, u8"\r\n");
		}

		AsyncExtendedStateDiagnosticState extendedState{};
		AsyncExtendedStateDiagnosticThreadArgument extendedStateArguments[2] =
		{
			{ &extendedState, 0 },{ &extendedState, 1 }
		};
		KernelThreadId extendedStateThreadIds[2]{};
		const ThreadManagerStatus extendedStateCreateStatus = ThreadManager::CreateKernelThread(
			&AsyncExtendedStateDiagnosticEntry, &extendedStateArguments[0], &extendedStateThreadIds[0]);
		const ThreadManagerStatus extendedStateSecondCreateStatus =
			extendedStateCreateStatus == ThreadManagerStatus::Success
			? ThreadManager::CreateKernelThread(&AsyncExtendedStateDiagnosticEntry,
				&extendedStateArguments[1], &extendedStateThreadIds[1]) : extendedStateCreateStatus;
		const ThreadManagerStatus extendedStateRunStatus =
			extendedStateCreateStatus == ThreadManagerStatus::Success
			? ThreadManager::Run() : extendedStateCreateStatus;
		BOOLEAN extendedStateReleasePassed = TRUE;
		for (UINTN index = 0; index < 2; ++index)
		{
			KernelThreadInformation information{};
			const ThreadManagerStatus informationStatus = extendedStateThreadIds[index] != 0
				? ThreadManager::GetInformation(extendedStateThreadIds[index], &information)
				: ThreadManagerStatus::InvalidThread;
			const ThreadManagerStatus releaseStatus = informationStatus == ThreadManagerStatus::Success &&
				information.State == KernelThreadState::Terminated
				? ThreadManager::Release(extendedStateThreadIds[index]) : ThreadManagerStatus::InvalidState;
			extendedStateReleasePassed = extendedStateReleasePassed && releaseStatus == ThreadManagerStatus::Success;
		}
		const UINT8 extendedStateFeatures =
			Kernel::System::Interrupts::InterruptArchitecture::GetExtendedStateFeatureMask();
		const BOOLEAN avxAvailable = (extendedStateFeatures & static_cast<UINT8>(
			Kernel::System::Interrupts::ExtendedStateFeature::Avx)) != 0;
		const BOOLEAN extendedStateExecutionPassed =
			extendedStateCreateStatus == ThreadManagerStatus::Success &&
			extendedStateSecondCreateStatus == ThreadManagerStatus::Success &&
			extendedStateRunStatus == ThreadManagerStatus::Success && extendedStateReleasePassed &&
			extendedState.Progress[0] != 0 && extendedState.Progress[1] != 0 &&
			extendedState.PeerProgressAtFinish[0] != 0 && extendedState.PeerProgressAtFinish[1] != 0;
		const BOOLEAN x87SseResultsPassed =
			(extendedState.Results[0] & 0x3u) == 0x3u && (extendedState.Results[1] & 0x3u) == 0x3u;
		const BOOLEAN extendedStatePreemptionPassed = extendedStateExecutionPassed && x87SseResultsPassed;
		const BOOLEAN avxResultsPassed = extendedStateExecutionPassed &&
			(extendedState.Results[0] & 0x4u) != 0 && (extendedState.Results[1] & 0x4u) != 0;
		const BOOLEAN extendedStateAvxPassed = !avxAvailable || avxResultsPassed;
		WriteDiagnosticResult(console, u8"x87/SSE state survives asynchronous switches between CPU-bound threads",
			extendedStatePreemptionPassed ? u8"PASS" : u8"FAIL");
		if (!extendedStatePreemptionPassed || (avxAvailable && !avxResultsPassed))
		{
			WriteDiagnosticText(console, u8"[KTEST detail] async xstate run/status=");
			WriteDiagnosticHex64(console, static_cast<UINT64>(extendedStateRunStatus));
			WriteDiagnosticText(console, u8" results=");
			WriteDiagnosticHex64(console, extendedState.Results[0]);
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, extendedState.Results[1]);
			WriteDiagnosticText(console, u8" progress=");
			WriteDiagnosticHex64(console, extendedState.Progress[0]);
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, extendedState.Progress[1]);
			WriteDiagnosticText(console, u8" peers=");
			WriteDiagnosticHex64(console, extendedState.PeerProgressAtFinish[0]);
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, extendedState.PeerProgressAtFinish[1]);
			WriteDiagnosticText(console, u8"\r\n");
		}
		WriteDiagnosticResult(console, u8"AVX YMM state survives asynchronous thread switches",
			!avxAvailable ? u8"SKIP (CPU or bounded state unavailable)" :
			(avxResultsPassed ? u8"PASS" : u8"FAIL"));

		DeferredPreemptionDiagnosticState deferredState{};
		KernelThreadId deferredThreadIds[2]{};
		const ThreadManagerStatus deferredCreateStatus = ThreadManager::CreateKernelThread(
			&DeferredPreemptionHolderDiagnosticEntry, &deferredState, &deferredThreadIds[0]);
		const ThreadManagerStatus deferredSecondCreateStatus = deferredCreateStatus == ThreadManagerStatus::Success
			? ThreadManager::CreateKernelThread(&DeferredPreemptionPeerDiagnosticEntry,
				&deferredState, &deferredThreadIds[1]) : deferredCreateStatus;
		const ThreadManagerStatus deferredRunStatus = deferredCreateStatus == ThreadManagerStatus::Success
			? ThreadManager::Run() : deferredCreateStatus;
		BOOLEAN deferredReleasePassed = TRUE;
		for (UINTN index = 0; index < 2; ++index)
		{
			KernelThreadInformation information{};
			const ThreadManagerStatus informationStatus = deferredThreadIds[index] != 0
				? ThreadManager::GetInformation(deferredThreadIds[index], &information)
				: ThreadManagerStatus::InvalidThread;
			const ThreadManagerStatus releaseStatus = informationStatus == ThreadManagerStatus::Success &&
				information.State == KernelThreadState::Terminated
				? ThreadManager::Release(deferredThreadIds[index]) : ThreadManagerStatus::InvalidState;
			deferredReleasePassed = deferredReleasePassed && releaseStatus == ThreadManagerStatus::Success;
		}
		const BOOLEAN deferredPreemptionPassed = deferredCreateStatus == ThreadManagerStatus::Success &&
			deferredSecondCreateStatus == ThreadManagerStatus::Success && deferredRunStatus == ThreadManagerStatus::Success &&
			deferredReleasePassed && deferredState.HolderTimingPassed && deferredState.ProgressWhileHeld == 0 &&
			deferredState.ProgressAfterRelease != 0 && !deferredState.PeerTimedOut;
		WriteDiagnosticResult(console, u8"reschedule is deferred while a spinlock is held and honored after release",
			deferredPreemptionPassed ? u8"PASS" : u8"FAIL");
		if (!deferredPreemptionPassed)
		{
			WriteDiagnosticText(console, u8"[KTEST detail] deferred run/status=");
			WriteDiagnosticHex64(console, static_cast<UINT64>(deferredRunStatus));
			WriteDiagnosticText(console, u8" holder-ticks=");
			WriteDiagnosticHex64(console, deferredState.HolderTimingPassed);
			WriteDiagnosticText(console, u8" progress-held/after=");
			WriteDiagnosticHex64(console, deferredState.ProgressWhileHeld);
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, deferredState.ProgressAfterRelease);
			WriteDiagnosticText(console, u8" timeout=");
			WriteDiagnosticHex64(console, deferredState.PeerTimedOut);
			WriteDiagnosticText(console, u8"\r\n");
		}

		const BOOLEAN accountingPassed = ThreadManager::VerifyPreemptionAccountingForTesting();
		WriteDiagnosticResult(console, u8"nested preemption-disable and interrupt-nesting accounting",
			accountingPassed ? u8"PASS" : u8"FAIL");
		const BOOLEAN executionContextPassed = ThreadManager::VerifyExecutionContextForTesting();
		WriteDiagnosticResult(console, u8"execution-context classification and dispatch restrictions",
			executionContextPassed ? u8"PASS" : u8"FAIL");

		g_asyncPreemptionDiagnosticsPassed = registerAndStackStatePassed && extendedStatePreemptionPassed &&
			extendedStateAvxPassed && deferredPreemptionPassed && accountingPassed &&
			executionContextPassed;
		return g_asyncPreemptionDiagnosticsPassed;
	}

	BOOLEAN RunThreadManagerDiagnostics(Kernel::System::Console& console)
	{
		using Kernel::System::Processes::KernelThreadId;
		using Kernel::System::Processes::KernelThreadInformation;
		using Kernel::System::Processes::KernelThreadState;
		using Kernel::System::Processes::KernelEvent;
		using Kernel::System::Processes::ProcessCreateRequest;
		using Kernel::System::Processes::ProcessEnvironment;
		using Kernel::System::Processes::ProcessId;
		using Kernel::System::Processes::ProcessManager;
		using Kernel::System::Processes::ProcessStatus;
		using Kernel::System::Processes::SyscallAbi;
		using Kernel::System::Processes::ThreadManager;
		using Kernel::System::Processes::ThreadManagerStatus;

#if defined(_DEBUG) && (defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64))
		const BOOLEAN schedulerStackAllocationRollbackPassed =
			RunSchedulerStackAllocationRollbackDiagnostic(console);
#endif

#if defined(KERNEL_ARCH_X64) && defined(_DEBUG)
		ThreadExtendedStateDiagnosticState extendedState{};
		ThreadExtendedStateDiagnosticThreadArgument extendedStateArguments[2] =
		{
			{ &extendedState, 1 },{ &extendedState, 2 }
		};
		KernelThreadId extendedStateThreadIds[2]{};
		const ThreadManagerStatus extendedStateCreateStatus = ThreadManager::CreateKernelThread(
			&ThreadExtendedStateDiagnosticEntry, &extendedStateArguments[0], &extendedStateThreadIds[0]);
		const ThreadManagerStatus extendedStateSecondCreateStatus =
			extendedStateCreateStatus == ThreadManagerStatus::Success
			? ThreadManager::CreateKernelThread(&ThreadExtendedStateDiagnosticEntry,
				&extendedStateArguments[1], &extendedStateThreadIds[1]) : extendedStateCreateStatus;
		const ThreadManagerStatus extendedStateRunStatus =
			extendedStateCreateStatus == ThreadManagerStatus::Success
			? ThreadManager::Run() : extendedStateCreateStatus;
		BOOLEAN extendedStateReleasePassed = TRUE;
		for (UINTN index = 0; index < 2; ++index)
		{
			KernelThreadInformation information{};
			const ThreadManagerStatus informationStatus = extendedStateThreadIds[index] != 0
				? ThreadManager::GetInformation(extendedStateThreadIds[index], &information)
				: ThreadManagerStatus::InvalidThread;
			const ThreadManagerStatus releaseStatus = informationStatus == ThreadManagerStatus::Success &&
				information.State == KernelThreadState::Terminated
				? ThreadManager::Release(extendedStateThreadIds[index]) : ThreadManagerStatus::InvalidState;
			extendedStateReleasePassed = extendedStateReleasePassed && releaseStatus == ThreadManagerStatus::Success;
		}
		const BOOLEAN perThreadExtendedStatePassed =
			extendedStateCreateStatus == ThreadManagerStatus::Success &&
			extendedStateSecondCreateStatus == ThreadManagerStatus::Success &&
			extendedStateRunStatus == ThreadManagerStatus::Success &&
			extendedState.Results[0] == 1 && extendedState.Results[1] == 1 &&
			extendedStateReleasePassed;
		g_extendedStateDiagnosticsPassed = g_extendedStateDiagnosticsPassed && perThreadExtendedStatePassed;
		WriteDiagnosticResult(console, u8"Per-thread extended-state ownership",
			perThreadExtendedStatePassed ? u8"PASS" : u8"FAIL");
#endif

		ThreadManagerDiagnosticState firstState{};
		ThreadManagerDiagnosticState secondState{};
		KernelThreadId firstThreadId = 0;
		KernelThreadId secondThreadId = 0;
		const ThreadManagerStatus firstCreateStatus = ThreadManager::CreateKernelThread(
			&CooperativeThreadDiagnosticEntry, &firstState, &firstThreadId);
		const ThreadManagerStatus secondCreateStatus = firstCreateStatus == ThreadManagerStatus::Success
			? ThreadManager::CreateKernelThread(&CooperativeThreadDiagnosticEntry, &secondState, &secondThreadId)
			: firstCreateStatus;
		BOOLEAN threadStacksGuarded = TRUE;
		#if defined(KERNEL_ARCH_X64) && defined(_DEBUG)
		Kernel::System::Processes::KernelThreadStackBoundsForTesting stackBounds[2]{};
		const ThreadManagerStatus firstStackBoundsStatus = firstThreadId != 0
			? ThreadManager::GetStackBoundsForTesting(firstThreadId, &stackBounds[0])
			: firstCreateStatus;
		const ThreadManagerStatus secondStackBoundsStatus = secondThreadId != 0
			? ThreadManager::GetStackBoundsForTesting(secondThreadId, &stackBounds[1])
			: secondCreateStatus;
		UINT64 translatedStackGuard = 0;
		const auto firstLowerStackGuardStatus = firstStackBoundsStatus == ThreadManagerStatus::Success
			? Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(
				stackBounds[0].StackLowerGuardAddress, &translatedStackGuard)
			: Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
		const auto firstUpperStackGuardStatus = firstStackBoundsStatus == ThreadManagerStatus::Success
			? Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(
				stackBounds[0].StackUpperGuardAddress, &translatedStackGuard)
			: Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
		const auto secondLowerStackGuardStatus = secondStackBoundsStatus == ThreadManagerStatus::Success
			? Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(
				stackBounds[1].StackLowerGuardAddress, &translatedStackGuard)
			: Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
		const auto secondUpperStackGuardStatus = secondStackBoundsStatus == ThreadManagerStatus::Success
			? Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(
				stackBounds[1].StackUpperGuardAddress, &translatedStackGuard)
			: Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
		threadStacksGuarded = firstStackBoundsStatus == ThreadManagerStatus::Success &&
			secondStackBoundsStatus == ThreadManagerStatus::Success &&
			stackBounds[0].StackUsableBaseAddress - stackBounds[0].StackLowerGuardAddress ==
			Kernel::Memory::VirtualMemoryPageSize &&
			stackBounds[0].StackTopAddress - stackBounds[0].StackUsableBaseAddress ==
			4 * Kernel::Memory::VirtualMemoryPageSize &&
			stackBounds[0].StackUpperGuardAddress == stackBounds[0].StackTopAddress &&
			stackBounds[1].StackUsableBaseAddress - stackBounds[1].StackLowerGuardAddress ==
			Kernel::Memory::VirtualMemoryPageSize &&
			stackBounds[1].StackTopAddress - stackBounds[1].StackUsableBaseAddress ==
			4 * Kernel::Memory::VirtualMemoryPageSize &&
			stackBounds[1].StackUpperGuardAddress == stackBounds[1].StackTopAddress &&
			(stackBounds[0].StackTopAddress & 15) == 0 && (stackBounds[1].StackTopAddress & 15) == 0 &&
			stackBounds[0].StackExecutionContextReferences == 1 &&
			stackBounds[1].StackExecutionContextReferences == 1 &&
			firstLowerStackGuardStatus == Kernel::Memory::VirtualMemoryStatus::AddressNotMapped &&
			firstUpperStackGuardStatus == Kernel::Memory::VirtualMemoryStatus::AddressNotMapped &&
			secondLowerStackGuardStatus == Kernel::Memory::VirtualMemoryStatus::AddressNotMapped &&
			secondUpperStackGuardStatus == Kernel::Memory::VirtualMemoryStatus::AddressNotMapped &&
			HasSupervisorWritableNxKernelStack(stackBounds[0].StackUsableBaseAddress,
				stackBounds[0].StackTopAddress) &&
			HasSupervisorWritableNxKernelStack(stackBounds[1].StackUsableBaseAddress,
				stackBounds[1].StackTopAddress) &&
			GuardedStackReservationsAreDisjoint(stackBounds[0].StackLowerGuardAddress,
				stackBounds[0].StackUpperGuardAddress, stackBounds[1].StackLowerGuardAddress,
				stackBounds[1].StackUpperGuardAddress);
		WriteDiagnosticResult(console, u8"thread stacks are distinct guarded supervisor RW/NX mappings",
			threadStacksGuarded ? u8"PASS" : u8"FAIL");
#if defined(MYOS_TEST_GUARDED_KERNEL_STACK_FAULT)
		if (threadStacksGuarded)
		{
			WriteDiagnosticText(console, u8"[M03] Triggering isolated lower thread-stack guard fault.\r\n");
			*reinterpret_cast<volatile UINT8*>(static_cast<UINTN>(stackBounds[0].StackLowerGuardAddress)) = 0xA5;
			WriteDiagnosticResult(console, u8"guarded thread-stack fault probe", u8"FAIL");
		}
#endif
#endif
		const ThreadManagerStatus runStatus = firstCreateStatus == ThreadManagerStatus::Success
			? ThreadManager::Run() : firstCreateStatus;
		BOOLEAN threadStacksReleasedAfterQuiescence = TRUE;
#if defined(KERNEL_ARCH_X64) && defined(_DEBUG)
		threadStacksReleasedAfterQuiescence = runStatus == ThreadManagerStatus::Success &&
			firstThreadId != 0 && secondThreadId != 0 &&
			ThreadManager::GetStackBoundsForTesting(firstThreadId, &stackBounds[0]) ==
			ThreadManagerStatus::InvalidState &&
			ThreadManager::GetStackBoundsForTesting(secondThreadId, &stackBounds[1]) ==
			ThreadManagerStatus::InvalidState;
		WriteDiagnosticResult(console, u8"thread stacks released after context quiescence",
			threadStacksReleasedAfterQuiescence ? u8"PASS" : u8"FAIL");
#endif
		BOOLEAN schedulerStackGuarded = TRUE;
#if defined(_DEBUG) && (defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64))
		schedulerStackGuarded = RunSchedulerStackOwnershipDiagnostic(console);
#endif

		KernelThreadInformation firstInformation{};
		KernelThreadInformation secondInformation{};
		const ThreadManagerStatus firstInformationStatus = firstThreadId != 0
			? ThreadManager::GetInformation(firstThreadId, &firstInformation) : firstCreateStatus;
		const ThreadManagerStatus secondInformationStatus = secondThreadId != 0
			? ThreadManager::GetInformation(secondThreadId, &secondInformation) : secondCreateStatus;
		const BOOLEAN firstTerminated = firstInformationStatus == ThreadManagerStatus::Success &&
			firstInformation.State == KernelThreadState::Terminated;
		const BOOLEAN secondTerminated = secondInformationStatus == ThreadManagerStatus::Success &&
			secondInformation.State == KernelThreadState::Terminated;
		const ThreadManagerStatus firstReleaseStatus = firstTerminated
			? ThreadManager::Release(firstThreadId) : ThreadManagerStatus::InvalidState;
		const ThreadManagerStatus secondReleaseStatus = secondTerminated
			? ThreadManager::Release(secondThreadId) : ThreadManagerStatus::InvalidState;
		const BOOLEAN yieldPassed = threadStacksGuarded && threadStacksReleasedAfterQuiescence &&
			schedulerStackGuarded &&
			firstCreateStatus == ThreadManagerStatus::Success &&
			secondCreateStatus == ThreadManagerStatus::Success && runStatus == ThreadManagerStatus::Success &&
			firstTerminated && secondTerminated && firstState.EntryCount == 1 && firstState.ResumeCount == 1 &&
			secondState.EntryCount == 1 && secondState.ResumeCount == 1 &&
			firstState.YieldStatus == ThreadManagerStatus::Success &&
			secondState.YieldStatus == ThreadManagerStatus::Success &&
			firstReleaseStatus == ThreadManagerStatus::Success && secondReleaseStatus == ThreadManagerStatus::Success;
		WriteDiagnosticResult(console, u8"thread manager cooperative create, yield, and reap",
			yieldPassed ? u8"PASS" : u8"FAIL");
		if (!yieldPassed)
		{
			WriteDiagnosticText(console, u8"[KTEST detail] create/run/statuses=");
			WriteDiagnosticHex64(console, static_cast<UINT64>(firstCreateStatus));
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, static_cast<UINT64>(secondCreateStatus));
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, static_cast<UINT64>(runStatus));
			WriteDiagnosticText(console, u8" thread-results=");
			WriteDiagnosticHex64(console, firstState.EntryCount);
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, firstState.ResumeCount);
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, static_cast<UINT64>(firstState.YieldStatus));
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, secondState.EntryCount);
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, secondState.ResumeCount);
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, static_cast<UINT64>(secondState.YieldStatus));
			WriteDiagnosticText(console, u8" guards=");
			WriteDiagnosticHex64(console, threadStacksGuarded);
			WriteDiagnosticText(console, u8"/");
			WriteDiagnosticHex64(console, schedulerStackGuarded);
			WriteDiagnosticText(console, u8"\r\n");
		}

		KernelEvent event{};
		ThreadEventDiagnosticState eventState{};
		eventState.Event = &event;
		eventState.WaiterCount = 2;
		KernelThreadId waiterIds[2]{};
		KernelThreadId signalerId = 0;
		const ThreadManagerStatus waiterCreateStatus = ThreadManager::CreateKernelThread(
			&ThreadEventWaitDiagnosticEntry, &eventState, &waiterIds[0]);
		const ThreadManagerStatus secondWaiterCreateStatus = waiterCreateStatus == ThreadManagerStatus::Success
			? ThreadManager::CreateKernelThread(&ThreadEventWaitDiagnosticEntry, &eventState, &waiterIds[1])
			: waiterCreateStatus;
		const ThreadManagerStatus signalerCreateStatus = secondWaiterCreateStatus == ThreadManagerStatus::Success
			? ThreadManager::CreateKernelThread(&ThreadEventSignalDiagnosticEntry, &eventState, &signalerId)
			: secondWaiterCreateStatus;
		eventState.WaiterIds[0] = waiterIds[0];
		eventState.WaiterIds[1] = waiterIds[1];
		const ThreadManagerStatus eventRunStatus = waiterCreateStatus == ThreadManagerStatus::Success &&
			secondWaiterCreateStatus == ThreadManagerStatus::Success &&
			signalerCreateStatus == ThreadManagerStatus::Success
			? ThreadManager::Run() : waiterCreateStatus;
		KernelThreadInformation waiterInformation[2]{};
		KernelThreadInformation signalerInformation{};
		const ThreadManagerStatus waiterInformationStatus = waiterIds[0] != 0
			? ThreadManager::GetInformation(waiterIds[0], &waiterInformation[0]) : waiterCreateStatus;
		const ThreadManagerStatus secondWaiterInformationStatus = waiterIds[1] != 0
			? ThreadManager::GetInformation(waiterIds[1], &waiterInformation[1]) : secondWaiterCreateStatus;
		const ThreadManagerStatus signalerInformationStatus = signalerId != 0
			? ThreadManager::GetInformation(signalerId, &signalerInformation) : signalerCreateStatus;
		const BOOLEAN waiterTerminated = waiterInformationStatus == ThreadManagerStatus::Success &&
			waiterInformation[0].State == KernelThreadState::Terminated;
		const BOOLEAN secondWaiterTerminated = secondWaiterInformationStatus == ThreadManagerStatus::Success &&
			waiterInformation[1].State == KernelThreadState::Terminated;
		const BOOLEAN signalerTerminated = signalerInformationStatus == ThreadManagerStatus::Success &&
			signalerInformation.State == KernelThreadState::Terminated;
		const ThreadManagerStatus waiterReleaseStatus = waiterTerminated
			? ThreadManager::Release(waiterIds[0]) : ThreadManagerStatus::InvalidState;
		const ThreadManagerStatus secondWaiterReleaseStatus = secondWaiterTerminated
			? ThreadManager::Release(waiterIds[1]) : ThreadManagerStatus::InvalidState;
		const ThreadManagerStatus signalerReleaseStatus = signalerTerminated
			? ThreadManager::Release(signalerId) : ThreadManagerStatus::InvalidState;
		const ThreadManagerStatus resetEventStatus = ThreadManager::ResetEvent(event);
		KernelEvent preSignaledEvent{};
		ThreadEventDiagnosticState preSignaledState{};
		preSignaledState.Event = &preSignaledEvent;
		const ThreadManagerStatus preSignalStatus = ThreadManager::SignalEvent(preSignaledEvent);
		KernelThreadId preSignaledWaiterId = 0;
		const ThreadManagerStatus preSignaledCreateStatus = preSignalStatus == ThreadManagerStatus::Success
			? ThreadManager::CreateKernelThread(&ThreadEventWaitDiagnosticEntry,
				&preSignaledState, &preSignaledWaiterId)
			: preSignalStatus;
		const ThreadManagerStatus preSignaledRunStatus = preSignaledCreateStatus == ThreadManagerStatus::Success
			? ThreadManager::Run() : preSignaledCreateStatus;
		const ThreadManagerStatus preSignaledReleaseStatus = preSignaledRunStatus == ThreadManagerStatus::Success
			? ThreadManager::Release(preSignaledWaiterId) : preSignaledRunStatus;
		const BOOLEAN eventPassed = waiterCreateStatus == ThreadManagerStatus::Success &&
			secondWaiterCreateStatus == ThreadManagerStatus::Success && eventRunStatus == ThreadManagerStatus::Success &&
			waiterTerminated && secondWaiterTerminated && signalerTerminated &&
			eventState.QueryStatus == ThreadManagerStatus::Success &&
			eventState.SignalStatus == ThreadManagerStatus::Success &&
			eventState.WaitStatus == ThreadManagerStatus::Success && eventState.CompletedWaits == 2 &&
			waiterReleaseStatus == ThreadManagerStatus::Success &&
			secondWaiterReleaseStatus == ThreadManagerStatus::Success &&
			signalerReleaseStatus == ThreadManagerStatus::Success && resetEventStatus == ThreadManagerStatus::Success &&
			preSignaledCreateStatus == ThreadManagerStatus::Success &&
			preSignaledRunStatus == ThreadManagerStatus::Success &&
			preSignaledState.WaitStatus == ThreadManagerStatus::Success &&
			preSignaledState.CompletedWaits == 1 && preSignaledReleaseStatus == ThreadManagerStatus::Success;
		WriteDiagnosticResult(console, u8"event wait and scheduler wakeup",
			eventPassed ? u8"PASS" : u8"FAIL");

		struct JoinState
		{
			KernelThreadId TargetId = 0;
			ThreadManagerStatus JoinStatus = ThreadManagerStatus::InvalidState;
			ThreadManagerStatus TargetYieldStatus = ThreadManagerStatus::InvalidState;
			UINTN TargetCompletions = 0;
			UINTN JoinCompletions = 0;
		};
		const auto joinTargetEntry = [](VOID_PTR argument)
			{
				auto* state = static_cast<JoinState*>(argument);
				if (state == nullptr)
					return;
				state->TargetYieldStatus = ThreadManager::Yield();
				++state->TargetCompletions;
			};
		const auto joinerEntry = [](VOID_PTR argument)
			{
				auto* state = static_cast<JoinState*>(argument);
				if (state == nullptr || state->TargetId == 0)
					return;
				state->JoinStatus = ThreadManager::Join(state->TargetId);
				if (state->JoinStatus == ThreadManagerStatus::Success)
					++state->JoinCompletions;
			};
		JoinState joinState{};
		KernelThreadId joinerId = 0;
		KernelThreadId targetId = 0;
		const ThreadManagerStatus joinerCreateStatus = ThreadManager::CreateKernelThread(
			joinerEntry, &joinState, &joinerId);
		const ThreadManagerStatus targetCreateStatus = joinerCreateStatus == ThreadManagerStatus::Success
			? ThreadManager::CreateKernelThread(joinTargetEntry, &joinState, &targetId) : joinerCreateStatus;
		joinState.TargetId = targetId;
		const ThreadManagerStatus joinRunStatus = joinerCreateStatus == ThreadManagerStatus::Success
			? ThreadManager::Run() : joinerCreateStatus;
		KernelThreadInformation joinerInformation{};
		KernelThreadInformation targetInformation{};
		const ThreadManagerStatus joinerInformationStatus = joinerId != 0
			? ThreadManager::GetInformation(joinerId, &joinerInformation) : joinerCreateStatus;
		const ThreadManagerStatus targetInformationStatus = targetId != 0
			? ThreadManager::GetInformation(targetId, &targetInformation) : targetCreateStatus;
		const BOOLEAN joinerTerminated = joinerInformationStatus == ThreadManagerStatus::Success &&
			joinerInformation.State == KernelThreadState::Terminated;
		const BOOLEAN targetTerminated = targetInformationStatus == ThreadManagerStatus::Success &&
			targetInformation.State == KernelThreadState::Terminated;
		const ThreadManagerStatus joinerReleaseStatus = joinerTerminated
			? ThreadManager::Release(joinerId) : ThreadManagerStatus::InvalidState;
		const ThreadManagerStatus targetReleaseStatus = targetTerminated
			? ThreadManager::Release(targetId) : ThreadManagerStatus::InvalidState;
		const BOOLEAN joinPassed = joinerCreateStatus == ThreadManagerStatus::Success &&
			targetCreateStatus == ThreadManagerStatus::Success && joinRunStatus == ThreadManagerStatus::Success &&
			joinerTerminated && targetTerminated && joinState.TargetYieldStatus == ThreadManagerStatus::Success &&
			joinState.JoinStatus == ThreadManagerStatus::Success && joinState.TargetCompletions == 1 &&
			joinState.JoinCompletions == 1 && joinerReleaseStatus == ThreadManagerStatus::Success &&
			targetReleaseStatus == ThreadManagerStatus::Success;
		WriteDiagnosticResult(console, u8"thread join waits for target completion",
			joinPassed ? u8"PASS" : u8"FAIL");

		const ProcessCreateRequest processRequest = {
			ProcessEnvironment::UserMode, SyscallAbi::NativeMyOS, 0,
			0x4D4F5341524D3634ULL, nullptr, 0
		};
		ProcessId processId = 0;
		const ProcessStatus processCreateStatus = ProcessManager::Create(processRequest, &processId);
		ProcessThreadDiagnosticState processThreadState{};
		processThreadState.ExpectedProcessId = processId;
		processThreadState.KernelRoot = Kernel::Memory::VirtualMemoryManager::GetCurrentPageTableRoot();
		KernelThreadId processThreadId = 0;
		const ThreadManagerStatus processThreadCreateStatus = processCreateStatus == ProcessStatus::Success
			? ThreadManager::CreateKernelThreadForProcess(processId, &ProcessThreadDiagnosticEntry,
				&processThreadState, &processThreadId)
			: ThreadManagerStatus::ProcessFailure;
		const ProcessStatus destroyWhileThreadActive = processThreadCreateStatus == ThreadManagerStatus::Success
			? ProcessManager::Destroy(processId) : processCreateStatus;
		const ThreadManagerStatus processThreadRunStatus = processThreadCreateStatus == ThreadManagerStatus::Success
			? ThreadManager::Run() : processThreadCreateStatus;
		KernelThreadInformation processThreadInformation{};
		const ThreadManagerStatus processThreadInformationStatus = processThreadId != 0
			? ThreadManager::GetInformation(processThreadId, &processThreadInformation)
			: processThreadCreateStatus;
		const BOOLEAN processThreadTerminated = processThreadInformationStatus == ThreadManagerStatus::Success &&
			processThreadInformation.State == KernelThreadState::Terminated;
		const ThreadManagerStatus processThreadReleaseStatus = processThreadTerminated
			? ThreadManager::Release(processThreadId) : ThreadManagerStatus::InvalidState;
		const ProcessStatus processDestroyStatus = processCreateStatus == ProcessStatus::Success
			? ProcessManager::Destroy(processId) : processCreateStatus;
		const BOOLEAN processThreadPassed = processCreateStatus == ProcessStatus::Success &&
			processThreadCreateStatus == ThreadManagerStatus::Success &&
			destroyWhileThreadActive == ProcessStatus::ProcessHasThreads &&
			processThreadRunStatus == ThreadManagerStatus::Success && processThreadTerminated &&
			processThreadState.QueryStatus == ThreadManagerStatus::Success &&
			processThreadState.ActualProcessId == processThreadState.ExpectedProcessId &&
			processThreadState.ActiveRoot != 0 && processThreadState.ActiveRoot != processThreadState.KernelRoot &&
			Kernel::Memory::VirtualMemoryManager::GetCurrentPageTableRoot() == processThreadState.KernelRoot &&
			processThreadReleaseStatus == ThreadManagerStatus::Success &&
			processDestroyStatus == ProcessStatus::Success;
		WriteDiagnosticResult(console, u8"process-bound thread identity and address-space restore",
			processThreadPassed ? u8"PASS" : u8"FAIL");

		const ThreadManagerStatus stackFailureArmed = ThreadManager::FailNextStackAllocationForTesting();
		KernelThreadId failedStackThreadId = 1;
		const ThreadManagerStatus stackFailureStatus = stackFailureArmed == ThreadManagerStatus::Success
			? ThreadManager::CreateKernelThread(&NoopThreadDiagnosticEntry, nullptr, &failedStackThreadId)
			: stackFailureArmed;
		const BOOLEAN stackFailurePassed = stackFailureArmed == ThreadManagerStatus::Success &&
			stackFailureStatus == ThreadManagerStatus::OutOfMemory && failedStackThreadId == 0;
		WriteDiagnosticResult(console, u8"failed stack allocation rolls back thread and process ownership",
			stackFailurePassed ? u8"PASS" : u8"FAIL");

		const ThreadManagerStatus contextFailureArmed =
			ThreadManager::FailNextContextInitializationForTesting();
		KernelThreadId failedContextThreadId = 1;
		const ThreadManagerStatus contextFailureStatus = contextFailureArmed == ThreadManagerStatus::Success
			? ThreadManager::CreateKernelThread(&NoopThreadDiagnosticEntry, nullptr, &failedContextThreadId)
			: contextFailureArmed;
		const BOOLEAN contextFailurePassed = contextFailureArmed == ThreadManagerStatus::Success &&
			contextFailureStatus == ThreadManagerStatus::ContextFailure && failedContextThreadId == 0;
		WriteDiagnosticResult(console, u8"failed thread context initialization rolls back cleanly",
			contextFailurePassed ? u8"PASS" : u8"FAIL");

		KernelThreadId capacityThreadIds[ThreadManager::MaximumThreadCount]{};
		UINTN capacityCreatedCount = 0;
		ThreadManagerStatus capacityCreateStatus = ThreadManagerStatus::Success;
		for (; capacityCreatedCount < ThreadManager::MaximumThreadCount; ++capacityCreatedCount)
		{
			capacityCreateStatus = ThreadManager::CreateKernelThread(&NoopThreadDiagnosticEntry, nullptr,
				&capacityThreadIds[capacityCreatedCount]);
			if (capacityCreateStatus != ThreadManagerStatus::Success)
				break;
			if ((capacityCreatedCount + 1) % 8 == 0)
			{
				WriteDiagnosticText(console, u8"[KTEST detail] capacity threads created: ");
				WriteDiagnosticHex64(console, capacityCreatedCount + 1);
				WriteDiagnosticText(console, u8"\r\n");
			}
		}
		KernelThreadId overflowThreadId = 0;
		const ThreadManagerStatus overflowCreateStatus = capacityCreatedCount == ThreadManager::MaximumThreadCount
			? ThreadManager::CreateKernelThread(&NoopThreadDiagnosticEntry, nullptr, &overflowThreadId)
			: capacityCreateStatus;
		WriteDiagnosticText(console, u8"[KTEST detail] capacity scheduler starting\r\n");
		const ThreadManagerStatus capacityRunStatus = capacityCreatedCount != 0
			? ThreadManager::Run() : capacityCreateStatus;
		WriteDiagnosticText(console, u8"[KTEST detail] capacity scheduler status: ");
		WriteDiagnosticHex64(console, static_cast<UINT64>(capacityRunStatus));
		WriteDiagnosticText(console, u8"\r\n");
		BOOLEAN capacityReleasePassed = capacityRunStatus == ThreadManagerStatus::Success;
		for (UINTN index = 0; index < capacityCreatedCount; ++index)
		{
			const ThreadManagerStatus releaseStatus = capacityRunStatus == ThreadManagerStatus::Success
				? ThreadManager::Release(capacityThreadIds[index]) : capacityRunStatus;
			capacityReleasePassed = releaseStatus == ThreadManagerStatus::Success && capacityReleasePassed;
			if ((index + 1) % 16 == 0)
				WriteDiagnosticText(console, u8"[KTEST detail] capacity threads released\r\n");
		}
		const BOOLEAN capacityPassed = capacityCreatedCount == ThreadManager::MaximumThreadCount &&
			capacityCreateStatus == ThreadManagerStatus::Success &&
			overflowCreateStatus == ThreadManagerStatus::CapacityExceeded && overflowThreadId == 0 &&
			capacityReleasePassed;
		WriteDiagnosticResult(console, u8"thread registry capacity exhaustion and repeated reclamation",
			capacityPassed ? u8"PASS" : u8"FAIL");

		return yieldPassed && schedulerStackAllocationRollbackPassed && eventPassed && joinPassed &&
			processThreadPassed && stackFailurePassed &&
			contextFailurePassed && capacityPassed;
	}
#endif
#if defined(_DEBUG) && (defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64))

	BOOLEAN RunTimedWaitDiagnostics(Kernel::System::Console& console)
	{
		using namespace Kernel::System::Processes;
		using Kernel::System::Processes::ThreadManager;
		using Kernel::System::Time::KernelClock;
		using Kernel::System::Time::MonotonicClockReading;
		using Kernel::System::Time::MonotonicClockStatus;
		constexpr UINT64 maximum = ~static_cast<UINT64>(0);
		UINT64 deadlineTicks = 0;
		const MonotonicClockReading fractionalReading{ 100, 3 };
		const MonotonicClockReading wholeReading{ 100, 1000 };
		const BOOLEAN conversionPassed =
			KernelClock::ComputeDeadlineTicks(fractionalReading, 1, &deadlineTicks) ==
				MonotonicClockStatus::Success && deadlineTicks == 101 &&
			KernelClock::ComputeDeadlineTicks(wholeReading, 1001, &deadlineTicks) ==
				MonotonicClockStatus::Success && deadlineTicks == 1101 &&
			KernelClock::ComputeDeadlineTicks({ 42, 0 }, 0, &deadlineTicks) ==
				MonotonicClockStatus::Success && deadlineTicks == 42 &&
			KernelClock::ComputeDeadlineTicks({ 0, maximum }, 1001, &deadlineTicks) ==
				MonotonicClockStatus::InvalidParameters &&
			KernelClock::ComputeDeadlineTicks({ maximum, 1000 }, 1, &deadlineTicks) ==
				MonotonicClockStatus::InvalidParameters &&
			KernelClock::ComputeDeadlineTicks(fractionalReading, 1, nullptr) ==
				MonotonicClockStatus::InvalidParameters;
		WriteDiagnosticResult(console, u8"checked monotonic deadline conversion and overflow rejection",
			conversionPassed ? u8"PASS" : u8"FAIL");

		KernelEvent zeroDurationEvent{};
		const ThreadManagerStatus clockFaultArm = ThreadManager::FailNextWakeDeadlineClockReadForTesting();
		const ThreadManagerStatus zeroSleepStatus = ThreadManager::SleepForMilliseconds(0);
		const ThreadManagerStatus zeroEventStatus = ThreadManager::WaitForEventFor(zeroDurationEvent, 0);
		const ThreadManagerStatus zeroEventSignalStatus = ThreadManager::SignalEvent(zeroDurationEvent);
		const ThreadManagerStatus signaledPositiveEventStatus =
			ThreadManager::WaitForEventFor(zeroDurationEvent, 1);
		const ThreadManagerStatus zeroEventResetStatus = ThreadManager::ResetEvent(zeroDurationEvent);
		const ThreadManagerStatus clockUnavailableStatus = ThreadManager::SleepForMilliseconds(1);
		const ThreadManagerStatus timerFaultArm = ThreadManager::FailNextWakeDeadlineTimerReadForTesting();
		const ThreadManagerStatus timerUnavailableStatus = ThreadManager::SleepForMilliseconds(1);
		const ThreadManagerStatus zeroEventResignalStatus = ThreadManager::SignalEvent(zeroDurationEvent);
		const ThreadManagerStatus signaledZeroEventStatus = ThreadManager::WaitForEventFor(zeroDurationEvent, 0);
		const BOOLEAN zeroAndAvailabilityPassed = clockFaultArm == ThreadManagerStatus::Success &&
			zeroSleepStatus == ThreadManagerStatus::Success && zeroEventStatus == ThreadManagerStatus::TimedOut &&
			signaledPositiveEventStatus == ThreadManagerStatus::Success &&
			zeroEventResetStatus == ThreadManagerStatus::Success &&
			clockUnavailableStatus == ThreadManagerStatus::ClockUnavailable &&
			timerFaultArm == ThreadManagerStatus::Success &&
			timerUnavailableStatus == ThreadManagerStatus::TimerUnavailable &&
			zeroEventSignalStatus == ThreadManagerStatus::Success &&
			zeroEventResignalStatus == ThreadManagerStatus::Success &&
			signaledZeroEventStatus == ThreadManagerStatus::Success;
		WriteDiagnosticResult(console, u8"zero-duration operations and unavailable clock/timer status",
			zeroAndAvailabilityPassed ? u8"PASS" : u8"FAIL");

		KernelEvent boundaryEvent{};
		TimedWaitWorkerDiagnosticState boundaryState{};
		boundaryState.Event = &boundaryEvent;
		boundaryState.DurationMilliseconds = 1000;
		KernelThreadId boundaryThreadId = 0;
		const ThreadManagerStatus boundaryHookStatus = ThreadManager::SetTimedWaitContextSwitchHookForTesting(
			&TimedWaitContextSwitchSignalDiagnostic, &boundaryState);
		const ThreadManagerStatus boundaryCreateStatus = boundaryHookStatus == ThreadManagerStatus::Success
			? ThreadManager::CreateKernelThread(&TimedEventWaitDiagnosticEntry, &boundaryState, &boundaryThreadId)
			: boundaryHookStatus;
		const ThreadManagerStatus boundaryRunStatus = boundaryCreateStatus == ThreadManagerStatus::Success
			? ThreadManager::Run() : boundaryCreateStatus;
		KernelThreadInformation boundaryInformation{};
		const ThreadManagerStatus boundaryInformationStatus = boundaryThreadId != 0
			? ThreadManager::GetInformation(boundaryThreadId, &boundaryInformation) : boundaryCreateStatus;
		const ThreadManagerStatus boundaryReleaseStatus = boundaryInformationStatus == ThreadManagerStatus::Success &&
			boundaryInformation.State == KernelThreadState::Terminated
			? ThreadManager::Release(boundaryThreadId) : ThreadManagerStatus::InvalidState;
		const BOOLEAN boundaryPassed = boundaryHookStatus == ThreadManagerStatus::Success &&
			boundaryCreateStatus == ThreadManagerStatus::Success && boundaryRunStatus == ThreadManagerStatus::Success &&
			boundaryState.WakeStatus == ThreadManagerStatus::Success &&
			boundaryState.WaitStatus == ThreadManagerStatus::Success && boundaryState.CompletionCount == 1 &&
			boundaryReleaseStatus == ThreadManagerStatus::Success;
		WriteDiagnosticResult(console, u8"timed-wait block-to-context-switch wake boundary",
			boundaryPassed ? u8"PASS" : u8"FAIL");

		KernelEvent earlySignalEvent{};
		TimedWaitWorkerDiagnosticState earlyWaitState{};
		earlyWaitState.Event = &earlySignalEvent;
		earlyWaitState.DurationMilliseconds = 500;
		TimedEventSignalDiagnosticState earlySignalState{};
		earlySignalState.Event = &earlySignalEvent;
		earlySignalState.DelayMilliseconds = 1;
		KernelThreadId earlyWaiterId = 0;
		KernelThreadId earlySignalerId = 0;
		const ThreadManagerStatus earlyWaiterCreateStatus = ThreadManager::CreateKernelThread(
			&TimedEventWaitDiagnosticEntry, &earlyWaitState, &earlyWaiterId);
		const ThreadManagerStatus earlySignalerCreateStatus = earlyWaiterCreateStatus == ThreadManagerStatus::Success
			? ThreadManager::CreateKernelThread(&TimedEventSignalDiagnosticEntry, &earlySignalState, &earlySignalerId)
			: earlyWaiterCreateStatus;
		const ThreadManagerStatus earlySignalRunStatus = earlySignalerCreateStatus == ThreadManagerStatus::Success
			? ThreadManager::Run() : earlySignalerCreateStatus;
		KernelThreadInformation earlyWaiterInformation{};
		KernelThreadInformation earlySignalerInformation{};
		const ThreadManagerStatus earlyWaiterInformationStatus = earlyWaiterId != 0
			? ThreadManager::GetInformation(earlyWaiterId, &earlyWaiterInformation) : earlyWaiterCreateStatus;
		const ThreadManagerStatus earlySignalerInformationStatus = earlySignalerId != 0
			? ThreadManager::GetInformation(earlySignalerId, &earlySignalerInformation) : earlySignalerCreateStatus;
		const ThreadManagerStatus earlyWaiterReleaseStatus = earlyWaiterInformationStatus ==
			ThreadManagerStatus::Success && earlyWaiterInformation.State == KernelThreadState::Terminated
			? ThreadManager::Release(earlyWaiterId) : ThreadManagerStatus::InvalidState;
		const ThreadManagerStatus earlySignalerReleaseStatus = earlySignalerInformationStatus ==
			ThreadManagerStatus::Success && earlySignalerInformation.State == KernelThreadState::Terminated
			? ThreadManager::Release(earlySignalerId) : ThreadManagerStatus::InvalidState;
		const BOOLEAN earlySignalPassed = earlyWaiterCreateStatus == ThreadManagerStatus::Success &&
			earlySignalerCreateStatus == ThreadManagerStatus::Success &&
			earlySignalRunStatus == ThreadManagerStatus::Success &&
			earlyWaitState.WaitStatus == ThreadManagerStatus::Success && earlyWaitState.CompletionCount == 1 &&
			earlySignalState.SignalStatus == ThreadManagerStatus::Success &&
			earlyWaiterReleaseStatus == ThreadManagerStatus::Success &&
			earlySignalerReleaseStatus == ThreadManagerStatus::Success;
		WriteDiagnosticResult(console, u8"event signal wins before timed-wait expiry",
			earlySignalPassed ? u8"PASS" : u8"FAIL");

		KernelEvent timeoutEvent{};
		TimedWaitWorkerDiagnosticState timeoutState{};
		timeoutState.Event = &timeoutEvent;
		timeoutState.DurationMilliseconds = 1;
		KernelThreadId timeoutThreadId = 0;
		const auto timerRegistrationStatus =
			Kernel::System::Interrupts::InterruptArchitecture::RegisterLocalTimerCallback(
				&TimedWaitTimeoutSignalDiagnosticCallback, &timeoutState);
		const ThreadManagerStatus timeoutCreateStatus = timerRegistrationStatus ==
			Kernel::System::Interrupts::InterruptArchitectureStatus::Success
			? ThreadManager::CreateKernelThread(&TimedEventWaitDiagnosticEntry, &timeoutState, &timeoutThreadId)
			: ThreadManagerStatus::TimerUnavailable;
		timeoutState.ThreadId = timeoutThreadId;
		const ThreadManagerStatus timeoutRunStatus = timeoutCreateStatus == ThreadManagerStatus::Success
			? ThreadManager::Run() : timeoutCreateStatus;
		const auto timerUnregisterStatus = timerRegistrationStatus ==
			Kernel::System::Interrupts::InterruptArchitectureStatus::Success
			? Kernel::System::Interrupts::InterruptArchitecture::UnregisterLocalTimerCallback()
			: Kernel::System::Interrupts::InterruptArchitectureStatus::TimerCallbackNotRegistered;
		KernelThreadInformation timeoutInformation{};
		const ThreadManagerStatus timeoutInformationStatus = timeoutThreadId != 0
			? ThreadManager::GetInformation(timeoutThreadId, &timeoutInformation) : timeoutCreateStatus;
		const ThreadManagerStatus timeoutReleaseStatus = timeoutInformationStatus == ThreadManagerStatus::Success &&
			timeoutInformation.State == KernelThreadState::Terminated
			? ThreadManager::Release(timeoutThreadId) : ThreadManagerStatus::InvalidState;
		const BOOLEAN timeoutWinsPassed = timerRegistrationStatus ==
			Kernel::System::Interrupts::InterruptArchitectureStatus::Success &&
			timeoutCreateStatus == ThreadManagerStatus::Success && timeoutRunStatus == ThreadManagerStatus::Success &&
			timerUnregisterStatus == Kernel::System::Interrupts::InterruptArchitectureStatus::Success &&
			timeoutState.WaitStatus == ThreadManagerStatus::TimedOut && timeoutState.CompletionCount == 1 &&
			timeoutState.WakeStatus == ThreadManagerStatus::Success && timeoutState.CallbackCount == 1 &&
			timeoutReleaseStatus == ThreadManagerStatus::Success;
		WriteDiagnosticResult(console, u8"timeout wins before timer-boundary event signal",
			timeoutWinsPassed ? u8"PASS" : u8"FAIL");

		TimedWaitWorkerDiagnosticState cancelledSleepState{};
		cancelledSleepState.DurationMilliseconds = 1000;
		KernelThreadId cancelledSleepId = 0;
		const ThreadManagerStatus cancelledSleepCreateStatus = ThreadManager::CreateKernelThread(
			&TimedSleepDiagnosticEntry, &cancelledSleepState, &cancelledSleepId);
		TimedWaitWorkerDiagnosticState wakeState{};
		wakeState.ThreadId = cancelledSleepId;
		KernelThreadId wakerThreadId = 0;
		const ThreadManagerStatus wakerCreateStatus = cancelledSleepCreateStatus == ThreadManagerStatus::Success
			? ThreadManager::CreateKernelThread(&TimedWaitWakeByIdDiagnosticEntry, &wakeState, &wakerThreadId)
			: cancelledSleepCreateStatus;
		const ThreadManagerStatus cancellationRunStatus = wakerCreateStatus == ThreadManagerStatus::Success
			? ThreadManager::Run() : wakerCreateStatus;
		KernelThreadInformation cancelledSleepInformation{};
		const ThreadManagerStatus cancelledSleepInformationStatus = cancelledSleepId != 0
			? ThreadManager::GetInformation(cancelledSleepId, &cancelledSleepInformation) : cancelledSleepCreateStatus;
		const ThreadManagerStatus repeatedWakeStatus = cancelledSleepId != 0
			? ThreadManager::Wake(cancelledSleepId) : cancelledSleepCreateStatus;
		const ThreadManagerStatus cancelledSleepReleaseStatus = cancelledSleepInformationStatus ==
			ThreadManagerStatus::Success && cancelledSleepInformation.State == KernelThreadState::Terminated
			? ThreadManager::Release(cancelledSleepId) : ThreadManagerStatus::InvalidState;
		KernelThreadInformation wakerInformation{};
		const ThreadManagerStatus wakerInformationStatus = wakerThreadId != 0
			? ThreadManager::GetInformation(wakerThreadId, &wakerInformation) : wakerCreateStatus;
		const ThreadManagerStatus wakerReleaseStatus = wakerInformationStatus == ThreadManagerStatus::Success &&
			wakerInformation.State == KernelThreadState::Terminated
			? ThreadManager::Release(wakerThreadId) : ThreadManagerStatus::InvalidState;
		const BOOLEAN wakeCancellationPassed = cancelledSleepCreateStatus == ThreadManagerStatus::Success &&
			wakerCreateStatus == ThreadManagerStatus::Success && cancellationRunStatus == ThreadManagerStatus::Success &&
			wakeState.QueryStatus == ThreadManagerStatus::Success &&
			wakeState.WakeStatus == ThreadManagerStatus::Success &&
			cancelledSleepState.SleepStatus == ThreadManagerStatus::Success &&
			cancelledSleepState.CompletionCount == 1 && repeatedWakeStatus == ThreadManagerStatus::InvalidState &&
			cancelledSleepReleaseStatus == ThreadManagerStatus::Success &&
			wakerReleaseStatus == ThreadManagerStatus::Success;
		WriteDiagnosticResult(console, u8"timed sleep cancellation prevents a second wake",
			wakeCancellationPassed ? u8"PASS" : u8"FAIL");

		TimedWaitWorkerDiagnosticState maskedWaitState{};
		maskedWaitState.DurationMilliseconds = 200;
		KernelThreadId maskedWaiterId = 0;
		const ThreadManagerStatus maskedWaiterCreateStatus = ThreadManager::CreateKernelThread(
			&TimedSleepDiagnosticEntry, &maskedWaitState, &maskedWaiterId);
		TimedWaitWorkerDiagnosticState maskedExpiryState{};
		maskedExpiryState.ThreadId = maskedWaiterId;
		KernelThreadId maskedExpiryThreadId = 0;
		const ThreadManagerStatus maskedExpiryCreateStatus = maskedWaiterCreateStatus ==
			ThreadManagerStatus::Success
			? ThreadManager::CreateKernelThread(&TimedWaitMaskedExpiryDiagnosticEntry, &maskedExpiryState,
				&maskedExpiryThreadId)
			: maskedWaiterCreateStatus;
		const ThreadManagerStatus maskedExpiryRunStatus = maskedExpiryCreateStatus ==
			ThreadManagerStatus::Success ? ThreadManager::Run() : maskedExpiryCreateStatus;
		KernelThreadInformation maskedWaiterInformation{};
		const ThreadManagerStatus maskedWaiterInformationStatus = maskedWaiterId != 0
			? ThreadManager::GetInformation(maskedWaiterId, &maskedWaiterInformation) : maskedWaiterCreateStatus;
		const ThreadManagerStatus maskedWaiterReleaseStatus = maskedWaiterInformationStatus ==
			ThreadManagerStatus::Success && maskedWaiterInformation.State == KernelThreadState::Terminated
			? ThreadManager::Release(maskedWaiterId) : ThreadManagerStatus::InvalidState;
		KernelThreadInformation maskedExpiryInformation{};
		const ThreadManagerStatus maskedExpiryInformationStatus = maskedExpiryThreadId != 0
			? ThreadManager::GetInformation(maskedExpiryThreadId, &maskedExpiryInformation) : maskedExpiryCreateStatus;
		const ThreadManagerStatus maskedExpiryReleaseStatus = maskedExpiryInformationStatus ==
			ThreadManagerStatus::Success && maskedExpiryInformation.State == KernelThreadState::Terminated
			? ThreadManager::Release(maskedExpiryThreadId) : ThreadManagerStatus::InvalidState;
		const BOOLEAN maskedExpiryPassed = maskedWaiterCreateStatus == ThreadManagerStatus::Success &&
			maskedExpiryCreateStatus == ThreadManagerStatus::Success &&
			maskedExpiryRunStatus == ThreadManagerStatus::Success &&
			maskedExpiryState.QueryStatus == ThreadManagerStatus::Success &&
			maskedExpiryState.SleepStatus == ThreadManagerStatus::Success &&
			maskedWaitState.SleepStatus == ThreadManagerStatus::Success &&
			maskedWaitState.CompletionCount == 1 &&
			maskedWaiterReleaseStatus == ThreadManagerStatus::Success &&
			maskedExpiryReleaseStatus == ThreadManagerStatus::Success;
		WriteDiagnosticResult(console, u8"timed expiry is delivered after interrupts are masked",
			maskedExpiryPassed ? u8"PASS" : u8"FAIL");

		TimedWaitWorkerDiagnosticState clockLossWaitState{};
		clockLossWaitState.DurationMilliseconds = 1000;
		KernelThreadId clockLossWaiterId = 0;
		const ThreadManagerStatus clockLossWaiterCreateStatus = ThreadManager::CreateKernelThread(
			&TimedSleepDiagnosticEntry, &clockLossWaitState, &clockLossWaiterId);
		TimedWaitWorkerDiagnosticState clockLossArmerState{};
		clockLossArmerState.ThreadId = clockLossWaiterId;
		KernelThreadId clockLossArmerThreadId = 0;
		const ThreadManagerStatus clockLossArmerCreateStatus = clockLossWaiterCreateStatus ==
			ThreadManagerStatus::Success
			? ThreadManager::CreateKernelThread(&TimedWaitClockFailureArmerDiagnosticEntry, &clockLossArmerState,
				&clockLossArmerThreadId)
			: clockLossWaiterCreateStatus;
		const ThreadManagerStatus clockLossRunStatus = clockLossArmerCreateStatus ==
			ThreadManagerStatus::Success ? ThreadManager::Run() : clockLossArmerCreateStatus;
		KernelThreadInformation clockLossWaiterInformation{};
		const ThreadManagerStatus clockLossWaiterInformationStatus = clockLossWaiterId != 0
			? ThreadManager::GetInformation(clockLossWaiterId, &clockLossWaiterInformation) : clockLossWaiterCreateStatus;
		const ThreadManagerStatus clockLossWaiterReleaseStatus = clockLossWaiterInformationStatus ==
			ThreadManagerStatus::Success && clockLossWaiterInformation.State == KernelThreadState::Terminated
			? ThreadManager::Release(clockLossWaiterId) : ThreadManagerStatus::InvalidState;
		KernelThreadInformation clockLossArmerInformation{};
		const ThreadManagerStatus clockLossArmerInformationStatus = clockLossArmerThreadId != 0
			? ThreadManager::GetInformation(clockLossArmerThreadId, &clockLossArmerInformation) : clockLossArmerCreateStatus;
		const ThreadManagerStatus clockLossArmerReleaseStatus = clockLossArmerInformationStatus ==
			ThreadManagerStatus::Success && clockLossArmerInformation.State == KernelThreadState::Terminated
			? ThreadManager::Release(clockLossArmerThreadId) : ThreadManagerStatus::InvalidState;
		const BOOLEAN clockLossPassed = clockLossWaiterCreateStatus == ThreadManagerStatus::Success &&
			clockLossArmerCreateStatus == ThreadManagerStatus::Success &&
			clockLossRunStatus == ThreadManagerStatus::Success &&
			clockLossArmerState.QueryStatus == ThreadManagerStatus::Success &&
			clockLossArmerState.WakeStatus == ThreadManagerStatus::Success &&
			clockLossWaitState.SleepStatus == ThreadManagerStatus::ClockUnavailable &&
			clockLossWaitState.CompletionCount == 1 &&
			clockLossWaiterReleaseStatus == ThreadManagerStatus::Success &&
			clockLossArmerReleaseStatus == ThreadManagerStatus::Success;
		WriteDiagnosticResult(console, u8"clock loss wakes blocked timed waits with an error",
			clockLossPassed ? u8"PASS" : u8"FAIL");

		return conversionPassed && zeroAndAvailabilityPassed && boundaryPassed && earlySignalPassed &&
			timeoutWinsPassed && wakeCancellationPassed && maskedExpiryPassed && clockLossPassed;
	}
#endif
#if defined(KERNEL_ARCH_X64) && defined(_DEBUG)
	BOOLEAN RunVfsDiagnostics(Kernel::System::Console& console);
	BOOLEAN RunAddressSpaceDiagnostics(Kernel::System::Console& console, UINT64 firmwareCr3,
		UINT64* userAddressBase);
	BOOLEAN RunCapabilityDiagnostics(Kernel::System::Console& console, UINT64 userAddressBase);
	BOOLEAN RunExtendedStateDiagnostics(Kernel::System::Console& console);
	BOOLEAN RunSyscallSafetyDiagnostics(Kernel::System::Console& console);
	BOOLEAN RunCpuContextDiagnostics(Kernel::System::Console& console);
	BOOLEAN RunIrqSpinLockDiagnostics(Kernel::System::Console& console);
	BOOLEAN RunLocalTimerDiagnostics(Kernel::System::Console& console);
#endif
}
namespace kernel
{
	static void WriteEarlyText(const CHAR8* text)
	{
		if (text == nullptr || !Kernel::System::KernelSerial::IsInitialized())
			return;
		UINTN length = 0;
		while (text[length] != u8'\0')
			++length;
		Kernel::System::KernelSerial::Write(text, length);
	}

	static void WriteEarlyDiagnosticResult(const CHAR8* name, const CHAR8* result)
	{
		Kernel::System::KTest::WriteEarlyResult(name, result);
	}

	static void WriteEarlyDecimal(UINTN value)
	{
		CHAR8 digits[sizeof(UINTN) * 3]{};
		UINTN length = 0;
		do
		{
			digits[length++] = static_cast<CHAR8>(u8'0' + value % 10);
			value /= 10;
		} while (value != 0);
		while (length != 0)
			Kernel::System::KernelSerial::Write(&digits[--length], 1);
	}

	static void PersistentKernelWorkerEntry(VOID_PTR)
	{
		UINTN timerWakeups = 0;
		for (;;)
		{
			const auto waitStatus = Kernel::System::Processes::ThreadManager::SleepForMilliseconds(1000);
			if (waitStatus != Kernel::System::Processes::ThreadManagerStatus::Success)
			{
				WriteEarlyText(u8"[KERNEL] persistent worker timer wait failed (status ");
				WriteEarlyDecimal(static_cast<UINTN>(waitStatus));
				WriteEarlyText(u8").\r\n");
#if defined(_DEBUG)
				WriteEarlyDiagnosticResult(u8"persistent kernel idle and worker execution", u8"FAIL");
#endif
				for (;;)
					Kernel::System::Architecture::CpuArchitecture::Halt();
			}

			if (timerWakeups < 2 && ++timerWakeups == 2)
			{
#if defined(_DEBUG)
				WriteEarlyDiagnosticResult(u8"persistent kernel idle and worker execution", u8"PASS");
#else
				WriteEarlyText(u8"[KINFO] persistent kernel worker started and timer-woken.\r\n");
#endif
			}
		}
	}

	void CDECL KrnlMain(const Kernel::System::Boot::BootInformation* bootInformation)
	{
#if defined(_DEBUG)
		MyOS::BootProtocol::BootInformation testInformation{};
		MyOS::BootProtocol::MemoryRegion testRegions[2]{};
		MyOS::BootProtocol::ReservedRange testRanges[2]{};
		testRegions[0] = { 0x1000, 2, 0, 0, MyOS::BootProtocol::MemoryRegionType::Usable, 0 };
		testRegions[1] = { 0x4000, 1, 0, 0, MyOS::BootProtocol::MemoryRegionType::Usable, 0 };
		testRanges[0] = { 0x6000, 0x1000, MyOS::BootProtocol::ReservedRangeType::Other,
			MyOS::BootProtocol::ReservedRangeFlags::None };
		testRanges[1] = { 0x6800, 0x1000, MyOS::BootProtocol::ReservedRangeType::Other,
			MyOS::BootProtocol::ReservedRangeFlags::None };
		testInformation.Magic = MyOS::BootProtocol::BootInformationMagic;
		testInformation.Version = MyOS::BootProtocol::BootInformationVersion;
		testInformation.StructureSize = sizeof(testInformation);
		testInformation.CpuArchitecture = MyOS::BootProtocol::Architecture::X64;
		testInformation.Flags = MyOS::BootProtocol::BootInformationFlags::AddressValuesArePhysical |
			MyOS::BootProtocol::BootInformationFlags::MemoryRegionsAreNormalized |
			MyOS::BootProtocol::BootInformationFlags::HasCurrentStackPointer;
		testInformation.KernelImageBase = 0x100000;
		testInformation.KernelImageSize = 0x1000;
		testInformation.KernelEntryPoint = 0x100000;
		testInformation.CurrentStackPointer = 0x8000;
		testInformation.MemoryMapAddress = reinterpret_cast<UINT64>(testRegions);
		testInformation.MemoryRegionCount = 2;
		testInformation.MemoryMapSize = sizeof(testRegions);
		testInformation.ReservedRangesAddress = reinterpret_cast<UINT64>(testRanges);
		testInformation.ReservedRangeCount = 2;
		constexpr CHAR8 testPrefix[] = u8"KERNEL ARM64 VMM DIAGNOSTICS\r\n";
		WriteEarlyText(testPrefix);
		const BOOLEAN overlappingReservationsAccepted = MyOS::BootProtocol::IsValidBootInformation(&testInformation);
		const MyOS::BootProtocol::MemoryRegion firstRegion = testRegions[0];
		testRegions[0] = testRegions[1];
		testRegions[1] = firstRegion;
		const BOOLEAN unsortedMemoryRegionsAccepted = MyOS::BootProtocol::IsValidBootInformation(&testInformation);
		testRegions[0] = firstRegion;
		testRegions[1] = { 0x4000, 1, 0, 0, MyOS::BootProtocol::MemoryRegionType::Usable, 0 };
		testRegions[1].BaseAddress = 0x2000;
		const BOOLEAN overlappingMemoryRegionsRejected = !MyOS::BootProtocol::IsValidBootInformation(&testInformation);
		testRegions[1].BaseAddress = 0x4000;
		testRanges[1].BaseAddress = static_cast<UINT64>(-1) - 7;
		testRanges[1].Size = 16;
		const BOOLEAN overflowingReservationRejected = !MyOS::BootProtocol::IsValidBootInformation(&testInformation);
		const BOOLEAN bootInformationValidationTestsPassed = overlappingReservationsAccepted && unsortedMemoryRegionsAccepted &&
			overlappingMemoryRegionsRejected && overflowingReservationRejected;
#endif

		if (!MyOS::BootProtocol::IsValidBootInformation(bootInformation))
		{
			WriteEarlyDiagnosticResult(u8"boot handoff validation", u8"FAIL");
			return;
		}
#if defined(KERNEL_ARCH_ARM64)
		const Kernel::System::KernelSerialStatus earlySerialStatus =
			Kernel::System::KernelSerial::InitializeEarly(bootInformation);
		if (earlySerialStatus == Kernel::System::KernelSerialStatus::Success)
			WriteEarlyText(u8"[EARLY] Kernel entry after ExitBootServices.\r\n");
#endif
#if defined(_DEBUG)
		WriteEarlyText(bootInformationValidationTestsPassed
			? u8"[KTEST] boot handoff validation: PASS\r\n"
			: u8"[KTEST] boot handoff validation: FAIL\r\n");
#else
		WriteEarlyText(u8"[KINFO] boot handoff validation: PASS\r\n");
#endif
#if defined(KERNEL_ARCH_X64)
		if (Kernel::System::Architecture::CpuArchitecture::InitializeBootstrapCpuLocal() !=
			Kernel::System::Architecture::CpuArchitectureStatus::Success)
			return;
#endif

		const Kernel::System::MemoryManagement::AllocatorStatus allocatorStatus =
			Kernel::System::MemoryManagement::Allocator::SetKernelAllocator(bootInformation);
		if (allocatorStatus != Kernel::System::MemoryManagement::AllocatorStatus::Success)
		{
			WriteEarlyText(u8"[EARLY] physical memory initialization failed (status ");
			WriteEarlyDecimal(static_cast<UINTN>(allocatorStatus));
			WriteEarlyText(u8").\r\n");
			return;
		}
		WriteEarlyText(u8"[EARLY] physical memory initialization: PASS\r\n");

		WriteEarlyText(u8"[EARLY] C runtime initialization starting.\r\n");
		const int crtInitializationStatus = CRT_Initialize();
		if (crtInitializationStatus != 0)
		{
#if defined(KERNEL_ARCH_X64)
			Kernel::System::KernelSerial::Initialize(bootInformation);
#endif
			WriteEarlyText(u8"[EARLY] C runtime initialization failed (status ");
			WriteEarlyDecimal(static_cast<UINTN>(crtInitializationStatus));
			WriteEarlyText(u8").\r\n");
			return;
		}

#if defined(KERNEL_ARCH_X64)
		if (Kernel::System::MemoryManagement::GDT::Initialize() !=
			Kernel::System::MemoryManagement::GDT::GDTStatus::Success)
			return;
		if (Kernel::System::MemoryManagement::GDT::SetKernelStack(
			reinterpret_cast<UINTN>(g_ringTransitionStack + sizeof(g_ringTransitionStack))) !=
			Kernel::System::MemoryManagement::GDT::GDTStatus::Success ||
			Kernel::System::MemoryManagement::GDT::SetInterruptStack(1,
				reinterpret_cast<UINTN>(g_doubleFaultStack + sizeof(g_doubleFaultStack))) !=
			Kernel::System::MemoryManagement::GDT::GDTStatus::Success ||
			Kernel::System::MemoryManagement::GDT::SetInterruptStack(2,
				reinterpret_cast<UINTN>(g_nmiStack + sizeof(g_nmiStack))) !=
			Kernel::System::MemoryManagement::GDT::GDTStatus::Success ||
			Kernel::System::MemoryManagement::GDT::SetInterruptStack(3,
				reinterpret_cast<UINTN>(g_machineCheckStack + sizeof(g_machineCheckStack))) !=
			Kernel::System::MemoryManagement::GDT::GDTStatus::Success ||
			Kernel::System::MemoryManagement::GDT::SetInterruptStack(4,
				reinterpret_cast<UINTN>(g_pageFaultStack + sizeof(g_pageFaultStack))) !=
			Kernel::System::MemoryManagement::GDT::GDTStatus::Success ||
			Kernel::System::MemoryManagement::GDT::Load() !=
			Kernel::System::MemoryManagement::GDT::GDTStatus::Success)
			return;
#endif

		const Kernel::System::Interrupts::InterruptStatus interruptDispatcherStatus =
			Kernel::System::Interrupts::InterruptDispatcher::Initialize();
		if (interruptDispatcherStatus != Kernel::System::Interrupts::InterruptStatus::Success)
		{
			WriteEarlyText(u8"[EARLY] interrupt dispatcher initialization failed.\r\n");
			return;
		}

#if defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
		Kernel::System::KernelSerialStatus serialInitializationStatus =
			Kernel::System::KernelSerialStatus::UnsupportedDevice;
#if defined(KERNEL_ARCH_X64)
		serialInitializationStatus = Kernel::System::KernelSerial::Initialize(bootInformation);
#endif
#endif
#if defined(KERNEL_ARCH_X64)
		const Kernel::System::Interrupts::InterruptArchitectureStatus interruptArchitectureStatus =
			Kernel::System::Interrupts::InterruptArchitecture::Initialize(bootInformation);
		if (interruptArchitectureStatus != Kernel::System::Interrupts::InterruptArchitectureStatus::Success)
		{
			WriteEarlyText(u8"[EARLY] x64 interrupt architecture initialization failed.\r\n");
			return;
		}
#endif

#if defined(KERNEL_ARCH_X64) && defined(MYOS_TEST_KERNEL_BREAKPOINT)
		TriggerKernelBreakpoint();
#endif
#if defined(KERNEL_ARCH_X64) && defined(MYOS_TEST_KERNEL_PAGE_FAULT)
		TriggerKernelPageFault();
#endif
#if defined(KERNEL_ARCH_X64) && defined(MYOS_TEST_KERNEL_NMI_VECTOR)
		TriggerKernelNmiVector();
#endif

		Kernel::Graphics::RenderContext* renderContext =
			Kernel::Graphics::RenderContext::Initialize(bootInformation);
		const BOOLEAN graphicsAvailable = renderContext != nullptr && renderContext->IsInitialized();
		if (graphicsAvailable)
		{
			renderContext->ClearScreen(Kernel::Graphics::Colour(16, 32, 48));
			renderContext->DrawFilledRectangle(200, 200, 200, 200, 10,
				Kernel::Graphics::Colours::White, Kernel::Graphics::Colours::Red);
			renderContext->DrawFilledCircle(renderContext->GetWidth() / 2, renderContext->GetHeight() / 2, 100, Kernel::Graphics::Colours::Magenta);
		}

		Kernel::System::Console console;
		const BOOLEAN consoleAvailable = graphicsAvailable &&
			console.Initialize(renderContext, Kernel::System::ConsoleColour::Blue, Kernel::System::ConsoleColour::White) ==
			Kernel::System::Console::Status::Success;

		constexpr CHAR startupMessage[] = "RenderContext, Kernel:: PSF1 font, and UTF-8 console ready.\r\n";
		if (consoleAvailable)
			console.Write(u8"RenderContext and UTF-8 console ready.\r\n");

#if defined(_DEBUG)
		RunFreestandingRuntimeDiagnostics(console);
#endif
#if defined(_DEBUG)
		WriteEarlyDiagnosticResult(u8"boot handoff validation",
			bootInformationValidationTestsPassed ? u8"PASS" : u8"FAIL");
#if defined(KERNEL_ARCH_X64)
		if (serialInitializationStatus == Kernel::System::KernelSerialStatus::Success)
			console.Write(u8"[KINFO] serial output ready.\r\n");
		else
			console.Write(u8"[KINFO] serial output unavailable.\r\n");
#endif

#if defined(KERNEL_ARCH_X64) && defined(_DEBUG)
		WriteDiagnosticResult(console, u8"boot handoff validation", bootInformationValidationTestsPassed ? u8"PASS" : u8"FAIL");
		WriteDiagnosticText(console, u8"[KTEST] x64 kernel diagnostics begin\r\n");
		g_extendedStateDiagnosticsPassed = RunExtendedStateDiagnostics(console);
		WriteDiagnosticResult(console, u8"extended-state interrupt diagnostics",
			g_extendedStateDiagnosticsPassed ? u8"PASS" : u8"FAIL");
#elif defined(_DEBUG)
		if (consoleAvailable)
		{
			console.Write(u8"[KTEST] boot handoff validation: ");
			console.Write(bootInformationValidationTestsPassed ? u8"PASS\r\n" : u8"FAIL\r\n");
		}
#endif
#endif

#if defined(KERNEL_ARCH_X64) && defined(_DEBUG)
		const UINT64 firmwareCr3 = ReadCurrentPageTableRoot() & ~static_cast<UINT64>(0xFFF);
		UINT64 diagnosticUserAddressBase = 0;
#endif
#if defined(KERNEL_ARCH_ARM64) && defined(_DEBUG)
		BOOLEAN arm64VmmDiagnosticsPassed = FALSE;
#endif
#if defined(KERNEL_ARCH_ARM64)
		WriteEarlyText(u8"[EARLY] ARM64 virtual-memory initialization starting.\r\n");
#endif
		const Kernel::Memory::VirtualMemoryStatus virtualMemoryStatus =
			Kernel::Memory::VirtualMemoryManager::Initialize(bootInformation);
		if (virtualMemoryStatus != Kernel::Memory::VirtualMemoryStatus::Success)
		{
			constexpr CHAR8 virtualMemoryFailure[] = u8"\r\nVirtual memory initialization failed (status ";
			console.Write(virtualMemoryFailure, sizeof(virtualMemoryFailure) - 1);
			WriteDecimal(console, static_cast<UINTN>(virtualMemoryStatus));
			constexpr CHAR8 virtualMemoryFailureSuffix[] = u8")";
			console.Write(virtualMemoryFailureSuffix, sizeof(virtualMemoryFailureSuffix) - 1);
#if defined(KERNEL_ARCH_ARM64)
			if (virtualMemoryStatus == Kernel::Memory::VirtualMemoryStatus::UnsupportedPagingMode)
			{
				const UINT64 tcr = VmmArm64ReadTcr();
				console.Write(u8"ARM64 TCR_EL1: T0SZ=");
				WriteDecimal(console, tcr & 0x3Fu);
				console.Write(u8" TG0=");
				WriteDecimal(console, (tcr >> 14) & 0x3u);
				console.Write(u8" IPS=");
				WriteDecimal(console, (tcr >> 32) & 0x7u);
				console.Write(u8" EPD0=");
				WriteDecimal(console, (tcr >> 7) & 0x1u);
				console.Write(u8" TBI0=");
				WriteDecimal(console, (tcr >> 37) & 0x1u);
				console.Write(u8" DS=");
				WriteDecimal(console, (tcr >> 59) & 0x1u);
				console.Write(u8"\r\n");
			}
			else if (virtualMemoryStatus == Kernel::Memory::VirtualMemoryStatus::UnsupportedPageTableStructure)
				console.Write(u8"ARM64 firmware page tables use an unsupported descriptor shape.\r\n");
#endif
#if defined(KERNEL_ARCH_X64)
			return;
#else
			constexpr CHAR8 retainedFirmwareMappings[] = u8"ARM64 boot will retain the firmware page tables.\r\n";
			console.Write(retainedFirmwareMappings, sizeof(retainedFirmwareMappings) - 1);
#endif
		}
#if defined(KERNEL_ARCH_ARM64)
		else
		{
			serialInitializationStatus = Kernel::System::KernelSerial::Initialize(bootInformation);
			if (serialInitializationStatus == Kernel::System::KernelSerialStatus::Success ||
				serialInitializationStatus == Kernel::System::KernelSerialStatus::AlreadyInitialized)
			{
				WriteEarlyDiagnosticResult(u8"ARM64 virtual-memory initialization", u8"PASS");
				console.Write(u8"ARM64 virtual memory initialized.\r\n");
				console.Write(u8"[KINFO] serial output ready.\r\n");
			}
			else
			{
				console.Write(u8"ARM64 virtual memory initialized.\r\n");
				console.Write(u8"[KINFO] serial output unavailable (status ");
				WriteDecimal(console, static_cast<UINTN>(serialInitializationStatus));
				console.Write(u8").\r\n");
			}
#if defined(_DEBUG)
			arm64VmmDiagnosticsPassed = RunArm64VirtualMemoryDiagnostics(console);
#endif
		}
#endif
#if defined(KERNEL_ARCH_X64)
		if (virtualMemoryStatus == Kernel::Memory::VirtualMemoryStatus::Success)
		{
#if defined(_DEBUG)
			const BOOLEAN guardedEntryStackRollbackPassed = VerifyGuardedEntryStackAllocationRollback();
			WriteDiagnosticResult(console, u8"guarded RSP0/IST allocation rollback preserves bootstrap TSS",
				guardedEntryStackRollbackPassed ? u8"PASS" : u8"FAIL");
#endif
			const GuardedEntryStackStatus guardedEntryStackStatus = InitializeGuardedEntryStacks();
#if defined(_DEBUG)
			g_guardedEntryStackDiagnosticsPassed = guardedEntryStackStatus == GuardedEntryStackStatus::Success &&
				guardedEntryStackRollbackPassed && VerifyGuardedEntryStacks();
			WriteDiagnosticResult(console, u8"guarded RSP0 and IST exception stacks",
				g_guardedEntryStackDiagnosticsPassed ? u8"PASS" : u8"FAIL");
#endif
			if (guardedEntryStackStatus != GuardedEntryStackStatus::Success)
			{
				constexpr CHAR8 guardedStackFailure[] = u8"Guarded RSP0/IST stack initialization failed (status ";
				console.Write(guardedStackFailure, sizeof(guardedStackFailure) - 1);
				WriteDecimal(console, static_cast<UINTN>(guardedEntryStackStatus));
				console.Write(u8"). Kernel startup stopped.\r\n", sizeof(u8"). Kernel startup stopped.\r\n") - 1);
				return;
			}

			const auto cpuManagerStatus = Kernel::System::Architecture::CpuManager::Initialize(bootInformation);
			BOOLEAN perCpuGdtStatesReady = cpuManagerStatus ==
				Kernel::System::Architecture::CpuManagerStatus::Success &&
				Kernel::System::MemoryManagement::GDT::IsInitializedForCpu(0) &&
				Kernel::System::MemoryManagement::GDT::IsLoadedForCpu(0);
			Kernel::System::Architecture::CpuTopologySummary descriptorTopology{};
			if (perCpuGdtStatesReady &&
				Kernel::System::Architecture::CpuManager::GetTopologySummary(&descriptorTopology) !=
				Kernel::System::Architecture::CpuManagerStatus::Success)
				perCpuGdtStatesReady = FALSE;
			for (UINT32 cpuId = 1; perCpuGdtStatesReady && cpuId < descriptorTopology.ProcessorCount; ++cpuId)
			{
				Kernel::System::Architecture::CpuInformation cpuInformation{};
				if (Kernel::System::Architecture::CpuManager::GetCpuInformation(cpuId, &cpuInformation) !=
					Kernel::System::Architecture::CpuManagerStatus::Success)
				{
					perCpuGdtStatesReady = FALSE;
					break;
				}
				if ((cpuInformation.FirmwareFlags & 1U) != 0)
					perCpuGdtStatesReady = Kernel::System::MemoryManagement::GDT::InitializeForCpu(cpuId) ==
					Kernel::System::MemoryManagement::GDT::GDTStatus::Success;
				else if (Kernel::System::MemoryManagement::GDT::IsInitializedForCpu(cpuId))
					perCpuGdtStatesReady = FALSE;
			}
			if (!perCpuGdtStatesReady)
			{
				constexpr CHAR8 descriptorInitializationFailure[] =
					u8"Per-CPU descriptor state initialization failed; AP startup remains disabled.\r\n";
				console.Write(descriptorInitializationFailure, sizeof(descriptorInitializationFailure) - 1);
			}
#if defined(_DEBUG)
			using Kernel::System::Architecture::CpuInformation;
			using Kernel::System::Architecture::CpuManager;
			using Kernel::System::Architecture::CpuManagerStatus;
			using Kernel::System::Architecture::CpuTopologySummary;
			using Kernel::System::Architecture::ProcessorControlBlock;
			using Kernel::System::Architecture::ProcessorLifecycleState;
			CpuTopologySummary cpuSummary{};
			CpuInformation bootstrapCpu{};
			ProcessorControlBlock* currentProcessor = nullptr;
			UINT32 currentCpuId = ~static_cast<UINT32>(0);
			const BOOLEAN summaryReadable = CpuManager::GetTopologySummary(&cpuSummary) ==
				CpuManagerStatus::Success;
			const BOOLEAN bootstrapReadable = CpuManager::GetCpuInformation(0, &bootstrapCpu) ==
				CpuManagerStatus::Success;
			const BOOLEAN currentCpuReadable = CpuManager::GetCurrentCpuId(&currentCpuId) ==
				CpuManagerStatus::Success;
			const BOOLEAN currentProcessorReadable = CpuManager::GetCurrentProcessorControlBlock(&currentProcessor) ==
				CpuManagerStatus::Success;
			WriteDiagnosticText(console, u8"[KTEST] CPU inventory total=");
			WriteDiagnosticHex64(console, cpuSummary.ProcessorCount);
			WriteDiagnosticText(console, u8" enabled=");
			WriteDiagnosticHex64(console, cpuSummary.EnabledProcessorCount);
			WriteDiagnosticText(console, u8" online=");
			WriteDiagnosticHex64(console, cpuSummary.OnlineProcessorCount);
			WriteDiagnosticText(console, u8"\r\n");
			const BOOLEAN bootstrapIdentityPassed = cpuManagerStatus == CpuManagerStatus::Success &&
				summaryReadable && bootstrapReadable && currentCpuReadable &&
				cpuSummary.ProcessorCount != 0 && cpuSummary.ProcessorCount <= CpuManager::MaximumCpuCount &&
				cpuSummary.EnabledProcessorCount != 0 &&
				cpuSummary.EnabledProcessorCount <= cpuSummary.ProcessorCount &&
				cpuSummary.OnlineProcessorCount == 1 && cpuSummary.BootstrapCpuId == 0 &&
				bootstrapCpu.CpuId == 0 && bootstrapCpu.IsBootstrapProcessor &&
				bootstrapCpu.State == ProcessorLifecycleState::Online && currentCpuId == 0;
			WriteDiagnosticResult(console, u8"ACPI MADT inventory and BSP identity",
				bootstrapIdentityPassed ? u8"PASS" : u8"FAIL");
			const BOOLEAN bootstrapLocalStatePassed = currentProcessorReadable && currentProcessor != nullptr &&
				currentProcessor->Information.CpuId == 0 &&
				currentProcessor->Local.Self == static_cast<UINT64>(
					reinterpret_cast<UINTN>(&currentProcessor->Local)) &&
				&Kernel::System::Synchronization::Preemption::CurrentCpuState() ==
				&currentProcessor->Local.State;
			WriteDiagnosticResult(console, u8"BSP GS anchor selects its private preemption state",
				bootstrapLocalStatePassed ? u8"PASS" : u8"FAIL");
			BOOLEAN perCpuGdtStatePassed = perCpuGdtStatesReady &&
				Kernel::System::MemoryManagement::GDT::IsLoadedForCpu(0) &&
				Kernel::System::MemoryManagement::GDT::InitializeForCpu(
					static_cast<UINT32>(MyOS::Common::MaximumProcessorCount)) ==
				Kernel::System::MemoryManagement::GDT::GDTStatus::InvalidParameters;
			for (UINT32 cpuId = 1; perCpuGdtStatePassed && cpuId < cpuSummary.ProcessorCount; ++cpuId)
			{
				CpuInformation information{};
				if (CpuManager::GetCpuInformation(cpuId, &information) != CpuManagerStatus::Success)
				{
					perCpuGdtStatePassed = FALSE;
					break;
				}
				const BOOLEAN enabled = (information.FirmwareFlags & 1U) != 0;
				if (Kernel::System::MemoryManagement::GDT::IsInitializedForCpu(cpuId) != enabled ||
					Kernel::System::MemoryManagement::GDT::IsLoadedForCpu(cpuId) ||
					(enabled && Kernel::System::MemoryManagement::GDT::LoadForCpu(cpuId) !=
						Kernel::System::MemoryManagement::GDT::GDTStatus::InvalidParameters))
					perCpuGdtStatePassed = FALSE;
			}
			WriteDiagnosticResult(console, u8"per-CPU GDT/TSS state remains isolated from BSP load",
				perCpuGdtStatePassed ? u8"PASS" : u8"FAIL");

			BOOLEAN cpuRecordsPassed = bootstrapIdentityPassed;
			UINT32 observedEnabledCount = 0;
			UINT32 observedOnlineCount = 0;
			for (UINT32 cpuId = 0; cpuRecordsPassed && cpuId < cpuSummary.ProcessorCount; ++cpuId)
			{
				CpuInformation information{};
				if (CpuManager::GetCpuInformation(cpuId, &information) != CpuManagerStatus::Success ||
					information.CpuId != cpuId || information.IsBootstrapProcessor != (cpuId == 0))
				{
					cpuRecordsPassed = FALSE;
					break;
				}
				const BOOLEAN enabled = (information.FirmwareFlags & 1U) != 0;
				const ProcessorLifecycleState expectedState = cpuId == 0
					? ProcessorLifecycleState::Online
					: enabled ? ProcessorLifecycleState::Discovered : ProcessorLifecycleState::Offline;
				if (information.State != expectedState)
					cpuRecordsPassed = FALSE;
				if (enabled)
					++observedEnabledCount;
				if (information.State == ProcessorLifecycleState::Online)
					++observedOnlineCount;
				for (UINT32 previousId = 0; cpuRecordsPassed && previousId < cpuId; ++previousId)
				{
					CpuInformation previous{};
					if (CpuManager::GetCpuInformation(previousId, &previous) != CpuManagerStatus::Success ||
						previous.HardwareId == information.HardwareId ||
						previous.FirmwareProcessorId == information.FirmwareProcessorId)
						cpuRecordsPassed = FALSE;
				}
			}
			cpuRecordsPassed = cpuRecordsPassed && observedEnabledCount == cpuSummary.EnabledProcessorCount &&
				observedOnlineCount == cpuSummary.OnlineProcessorCount;
			WriteDiagnosticResult(console, u8"CPU inventory IDs, uniqueness and lifecycle states",
				cpuRecordsPassed ? u8"PASS" : u8"FAIL");

			CpuInformation missingCpu{};
			missingCpu.CpuId = 0xFFFFFFFFU;
			const BOOLEAN invalidQueriesRejected =
				CpuManager::GetTopologySummary(nullptr) == CpuManagerStatus::InvalidParameters &&
				CpuManager::GetCpuInformation(0, nullptr) == CpuManagerStatus::InvalidParameters &&
				CpuManager::GetCurrentCpuId(nullptr) == CpuManagerStatus::InvalidParameters &&
				CpuManager::GetCurrentProcessorControlBlock(nullptr) == CpuManagerStatus::InvalidParameters &&
				CpuManager::GetCpuInformation(cpuSummary.ProcessorCount, &missingCpu) ==
				CpuManagerStatus::CpuNotFound && missingCpu.CpuId == 0 &&
				CpuManager::Initialize(bootInformation) == CpuManagerStatus::AlreadyInitialized;
			WriteDiagnosticResult(console, u8"CPU manager rejects invalid queries and repeat initialization",
				invalidQueriesRejected ? u8"PASS" : u8"FAIL");
			g_cpuTopologyDiagnosticsPassed = bootstrapIdentityPassed && bootstrapLocalStatePassed &&
				perCpuGdtStatePassed &&
				cpuRecordsPassed && invalidQueriesRejected;
#endif
			constexpr CHAR8 virtualMemoryReady[] = u8"\r\nx64 kernel page-table root active; user address spaces are available to kernel callers.\r\n";
			console.Write(virtualMemoryReady, sizeof(virtualMemoryReady) - 1);
#if defined(_DEBUG)
			g_addressSpaceDiagnosticsPassed = RunAddressSpaceDiagnostics(
				console, firmwareCr3, &diagnosticUserAddressBase);
			WriteDiagnosticResult(console, u8"user address-space diagnostics",
				g_addressSpaceDiagnosticsPassed ? u8"PASS" : u8"FAIL");
#endif
		}
#endif
#if defined(KERNEL_ARCH_ARM64) && defined(_DEBUG)
		if (virtualMemoryStatus != Kernel::Memory::VirtualMemoryStatus::Success)
		{
			WriteDiagnosticResult(console, u8"ARM64 kernel diagnostic suite", u8"FAIL (virtual memory unavailable)");
		}
#endif
		if (virtualMemoryStatus == Kernel::Memory::VirtualMemoryStatus::Success)
		{
			const auto kernelClockStatus = Kernel::System::Time::KernelClock::Initialize(bootInformation);
#if defined(KERNEL_ARCH_X64)
			const auto timerStatus = Kernel::System::Interrupts::InterruptArchitecture::StartPeriodicLocalTimer(100);
			const BOOLEAN timerReady = timerStatus ==
				Kernel::System::Interrupts::InterruptArchitectureStatus::Success || timerStatus ==
				Kernel::System::Interrupts::InterruptArchitectureStatus::TimerAlreadyRunning;
			if (timerReady)
				Kernel::System::Interrupts::InterruptArchitecture::EnableInterrupts();
#endif
#if defined(KERNEL_ARCH_ARM64)
			g_arm64InterruptBackendStatus =
				Kernel::System::Interrupts::InterruptArchitecture::Initialize(bootInformation);
			if (g_arm64InterruptBackendStatus ==
				Kernel::System::Interrupts::InterruptArchitectureStatus::Success)
			{
#if defined(_DEBUG)
				g_arm64ExceptionStackDiagnosticPassed =
					Kernel::System::Interrupts::InterruptArchitecture::VerifyBspExceptionStack();
				WriteDiagnosticResult(console,
					u8"ARM64 BSP exception stack has guarded ownership and RW/NX mappings",
					g_arm64ExceptionStackDiagnosticPassed ? u8"PASS" : u8"FAIL");
				g_arm64ExceptionFrameDiagnosticPassed = Arm64RunExceptionFrameDiagnostic() != 0;
#endif
			}
#endif
#if defined(KERNEL_ARCH_X64) && defined(_DEBUG)
			g_kernelClockDiagnosticsPassed =
				kernelClockStatus == Kernel::System::Time::MonotonicClockStatus::Success;
			WriteDiagnosticResult(console, u8"kernel monotonic clock initialization",
				g_kernelClockDiagnosticsPassed ? u8"PASS" : u8"FAIL");
			UINT64 diagnosticCounterTicks = 0;
			UINT64 diagnosticCounterFrequency = 0;
			const auto diagnosticCounterStatus = Kernel::System::Architecture::CpuArchitecture::ReadMonotonicCounter(
				&diagnosticCounterTicks, &diagnosticCounterFrequency);
			WriteDiagnosticResult(console, u8"invariant TSC frequency validated",
				diagnosticCounterStatus == Kernel::System::Architecture::CpuArchitectureStatus::Success
				? u8"PASS" : g_kernelClockDiagnosticsPassed ? u8"SKIP (reliable HPET source)" : u8"FAIL");
#endif
		}
#if defined(KERNEL_ARCH_X64) && defined(_DEBUG)
		else
		{
			g_kernelClockDiagnosticsPassed = FALSE;
			WriteDiagnosticResult(console, u8"kernel monotonic clock initialization", u8"FAIL (virtual memory unavailable)");
		}
#endif
		if (virtualMemoryStatus == Kernel::Memory::VirtualMemoryStatus::Success &&
			Kernel::System::Processes::ProcessManager::Initialize() !=
			Kernel::System::Processes::ProcessStatus::Success)
		{
			constexpr CHAR8 processManagerFailure[] = u8"\r\nProcess manager initialization failed.\r\n";
			console.Write(processManagerFailure, sizeof(processManagerFailure) - 1);
			return;
		}
		if (virtualMemoryStatus == Kernel::Memory::VirtualMemoryStatus::Success &&
			Kernel::System::Processes::ThreadManager::Initialize() !=
			Kernel::System::Processes::ThreadManagerStatus::Success)
		{
			constexpr CHAR8 threadManagerFailure[] = u8"\r\nKernel thread manager initialization failed.\r\n";
			console.Write(threadManagerFailure, sizeof(threadManagerFailure) - 1);
			return;
		}
#if defined(KERNEL_ARCH_ARM64)
		if (virtualMemoryStatus == Kernel::Memory::VirtualMemoryStatus::Success &&
			g_arm64InterruptBackendStatus ==
			Kernel::System::Interrupts::InterruptArchitectureStatus::Success)
		{
			g_arm64TimerBackendStatus =
				Kernel::System::Interrupts::InterruptArchitecture::StartPeriodicLocalTimer(100);
			if (g_arm64TimerBackendStatus ==
				Kernel::System::Interrupts::InterruptArchitectureStatus::Success)
			{
				Kernel::System::Interrupts::InterruptArchitecture::EnableInterrupts();
#if defined(_DEBUG)
				UINT64 startCounter = 0;
				UINT64 counterFrequency = 0;
				UINT64 currentCounter = 0;
				UINT64 timerTicks = 0;
				const auto counterStatus =
					Kernel::System::Architecture::CpuArchitecture::ReadMonotonicCounter(
						&startCounter, &counterFrequency);
				if (counterStatus == Kernel::System::Architecture::CpuArchitectureStatus::Success &&
					counterFrequency != 0)
				{
					while (timerTicks < 2 &&
						Kernel::System::Interrupts::InterruptArchitecture::ReadLocalTimerTicks(&timerTicks) ==
						Kernel::System::Interrupts::InterruptArchitectureStatus::Success &&
						Kernel::System::Architecture::CpuArchitecture::ReadMonotonicTicks(&currentCounter) ==
						Kernel::System::Architecture::CpuArchitectureStatus::Success &&
						currentCounter - startCounter < counterFrequency * 2)
					{
					}
					g_arm64TimerInterruptDiagnosticPassed = timerTicks >= 2;
				}
#endif
			}
		}
#endif
#if defined(KERNEL_ARCH_X64)
		if (virtualMemoryStatus == Kernel::Memory::VirtualMemoryStatus::Success &&
			Kernel::System::Processes::SyscallDispatcher::Initialize() !=
			Kernel::System::Processes::SyscallStatus::Success)
		{
			constexpr CHAR8 syscallDispatcherFailure[] = u8"\r\nSyscall dispatcher initialization failed.\r\n";
			console.Write(syscallDispatcherFailure, sizeof(syscallDispatcherFailure) - 1);
			return;
		}
#endif
#if defined(KERNEL_ARCH_X64) && defined(_DEBUG)
		if (virtualMemoryStatus == Kernel::Memory::VirtualMemoryStatus::Success)
		{
			if (diagnosticUserAddressBase != 0)
			{
				g_capabilityDiagnosticsPassed = RunCapabilityDiagnostics(console, diagnosticUserAddressBase);
				WriteDiagnosticResult(console, u8"capability diagnostics",
					g_capabilityDiagnosticsPassed ? u8"PASS" : u8"FAIL");
			}
			else
			{
				g_capabilityDiagnosticsPassed = FALSE;
				WriteDiagnosticResult(console, u8"capability diagnostics", u8"SKIP (no user range)");
			}
		}
#endif
#if defined(KERNEL_ARCH_ARM64) && defined(_DEBUG)
		if (virtualMemoryStatus == Kernel::Memory::VirtualMemoryStatus::Success)
		{
			const BOOLEAN partitionPassed = RunPartitionDiagnostics(console);
			const BOOLEAN fat12Passed = RunFat12Diagnostics(console);
			const BOOLEAN extPassed = RunExtDiagnostics(console);
			const BOOLEAN exFatPassed = RunExFatDiagnostics(console);
			const BOOLEAN arm64ContextPassed = RunArm64ContextSwitchDiagnostics(console);
			const BOOLEAN arm64ThreadPassed = RunArm64CooperativeThreadDiagnostics(console);
			const BOOLEAN arm64ContextThreadPassed = arm64ContextPassed && arm64ThreadPassed;
			const auto arm64ControllerType =
				Kernel::System::Interrupts::InterruptArchitecture::GetControllerType();
			const BOOLEAN arm64GicV2Selected = arm64ControllerType ==
				Kernel::System::Interrupts::InterruptControllerType::ArmGicV2;
			const BOOLEAN arm64GicV3Selected = arm64ControllerType ==
				Kernel::System::Interrupts::InterruptControllerType::ArmGicV3;
			const BOOLEAN arm64InterruptBackendPassed =
				g_arm64InterruptBackendStatus ==
				Kernel::System::Interrupts::InterruptArchitectureStatus::Success &&
				(arm64GicV2Selected || arm64GicV3Selected) &&
				g_arm64ExceptionFrameDiagnosticPassed && g_arm64ExceptionStackDiagnosticPassed;
			const BOOLEAN arm64TimerBackendPassed =
				g_arm64TimerBackendStatus ==
				Kernel::System::Interrupts::InterruptArchitectureStatus::Success &&
				g_arm64TimerInterruptDiagnosticPassed;
			const BOOLEAN arm64TimerPreemptionPassed = RunArm64TimerPreemptionDiagnostics(console);
			g_timedWaitDiagnosticsPassed = RunTimedWaitDiagnostics(console);
			const BOOLEAN arm64ExecutionContextPassed =
				Kernel::System::Processes::ThreadManager::VerifyExecutionContextForTesting();
			WriteDiagnosticResult(console, u8"execution-context classification and dispatch restrictions",
				arm64ExecutionContextPassed ? u8"PASS" : u8"FAIL");
			const BOOLEAN arm64ExceptionDispatchPassed = RunExceptionDispatchDiagnostics(console);
			const BOOLEAN arm64SerialReceiveDiagnosticsPassed =
				RunSerialReceiveDiagnostics(console, serialInitializationStatus);
			const CHAR8* arm64InterruptResult =
				g_arm64InterruptBackendStatus ==
				Kernel::System::Interrupts::InterruptArchitectureStatus::UnsupportedArchitecture
				? u8"SKIP (GICv2/v3 unavailable)"
				: arm64InterruptBackendPassed ? u8"PASS" : u8"FAIL (exception frame or GIC setup)";
			const CHAR8* arm64TimerResult =
				g_arm64TimerBackendStatus ==
				Kernel::System::Interrupts::InterruptArchitectureStatus::UnsupportedArchitecture
				? u8"SKIP (GICv2/v3 unavailable)"
				: arm64TimerBackendPassed ? u8"PASS" : u8"FAIL (timer IRQ not delivered)";
			WriteDiagnosticResult(console, u8"ARM64 exception frame preserves GPR, SP, PSTATE and FP/SIMD state",
				g_arm64ExceptionFrameDiagnosticPassed ? u8"PASS" : u8"FAIL");
			WriteDiagnosticResult(console, arm64GicV2Selected ? u8"ARM64 GICv2 backend selected" :
				u8"ARM64 GICv3 backend selected",
				arm64GicV2Selected || arm64GicV3Selected ? u8"PASS" : u8"FAIL");
			WriteDiagnosticResult(console, u8"ARM64 exception frame capture and resume", arm64InterruptResult);
			WriteDiagnosticResult(console, u8"ARM64 virtual timer IRQ delivery", arm64TimerResult);
			WriteDiagnosticResult(console, u8"ARM64 timer-preemption diagnostics",
				arm64TimerPreemptionPassed ? u8"PASS" :
				arm64TimerBackendPassed ? u8"FAIL (CPU-bound thread was not preempted)" :
				u8"SKIP (timer unavailable)");
			const BOOLEAN allArm64DiagnosticsPassed = bootInformationValidationTestsPassed &&
				arm64VmmDiagnosticsPassed && partitionPassed && fat12Passed && extPassed && exFatPassed &&
				g_freestandingRuntimeDiagnosticsPassed && arm64ContextThreadPassed &&
				arm64InterruptBackendPassed && arm64TimerBackendPassed && arm64TimerPreemptionPassed &&
				g_timedWaitDiagnosticsPassed && arm64ExecutionContextPassed && arm64ExceptionDispatchPassed &&
				arm64SerialReceiveDiagnosticsPassed;
			WriteDiagnosticResult(console, u8"ARM64 kernel diagnostic suite",
				allArm64DiagnosticsPassed ? u8"PASS" : u8"FAIL (see individual results)");
			WriteDiagnosticResult(console, u8"ARM64 context and thread diagnostic coverage",
				arm64ContextThreadPassed && arm64TimerPreemptionPassed
				? u8"PASS (timer-preemptive and cooperative coverage)" : u8"FAIL");
		}
		else
			WriteDiagnosticResult(console, u8"ARM64 kernel diagnostic suite", u8"FAIL (virtual memory unavailable)");
#endif

		constexpr CHAR8 utf8Message[] = u8"UTF-8 text: caf\xC3\xA9, Greek \xCF\x80";
		console.Write(utf8Message, sizeof(utf8Message) - 1);

		constexpr CHAR16 utf16Message[] = u"UTF-16 text: caf\u00E9 and \U0001F642\r\n";
		console.Write(utf16Message, (sizeof(utf16Message) / sizeof(CHAR16)) - 1);

		constexpr CHAR32 utf32Message[] = { U'U', U'T', U'F', U'-', U'3', U'2', U':', U' ', 0x03C0, U' ', 0x1F642 };
		console.Write(utf32Message, sizeof(utf32Message) / sizeof(CHAR32));

		UINTN ecamRegionCount = 0;
		const Kernel::IO::Pci::PciEcamStatus pciStatus = Kernel::IO::Pci::PciEcam::DiscoverRegions(
			bootInformation, g_ecamRegions, sizeof(g_ecamRegions) / sizeof(g_ecamRegions[0]), &ecamRegionCount);
		if (pciStatus == Kernel::IO::Pci::PciEcamStatus::Success)
		{
			constexpr CHAR8 pciReadyMessage[] = u8"\r\nPCIe ECAM host bridges discovered: ";
			console.Write(pciReadyMessage, sizeof(pciReadyMessage) - 1);
			WriteDecimal(console, ecamRegionCount);
			UINTN pciDeviceCount = 0;
			const Kernel::IO::Pci::PciEcamStatus enumerationStatus = Kernel::IO::Pci::PciEcam::EnumerateDevices(
				g_ecamRegions, ecamRegionCount, g_pciDevices, sizeof(g_pciDevices) / sizeof(g_pciDevices[0]), &pciDeviceCount);
			constexpr CHAR8 pciCountMessage[] = u8"; PCI functions: ";
			console.Write(pciCountMessage, sizeof(pciCountMessage) - 1);
			WriteDecimal(console, pciDeviceCount);
			UINTN ahciFunctionCount = 0;
			if (enumerationStatus == Kernel::IO::Pci::PciEcamStatus::Success)
				for (UINTN index = 0; index < pciDeviceCount; ++index)
				{
					const auto& device = g_pciDevices[index];
					if (device.ClassCode == 0x01 && device.Subclass == 0x06 && device.ProgrammingInterface == 0x01)
						++ahciFunctionCount;
				}
			constexpr CHAR8 ahciCountMessage[] = u8"; AHCI functions: ";
			console.Write(ahciCountMessage, sizeof(ahciCountMessage) - 1);
			WriteDecimal(console, ahciFunctionCount);
			console.Write("\r\n", 2);
		}
		else if (pciStatus == Kernel::IO::Pci::PciEcamStatus::NoHostBridge)
		{
			constexpr CHAR8 noPciHostMessage[] = u8"\r\nNo PCIe ECAM host bridge described by ACPI or device tree.\r\n";
			console.Write(noPciHostMessage, sizeof(noPciHostMessage) - 1);
		}
		else
		{
			constexpr CHAR8 pciDiscoveryFailedMessage[] = u8"\r\nPCIe ECAM host bridge discovery failed.\r\n";
			console.Write(pciDiscoveryFailedMessage, sizeof(pciDiscoveryFailedMessage) - 1);
		}

		const Kernel::IO::BlockIoStatus ahciStatus = Kernel::IO::Drivers::AhciController::Initialize(bootInformation);
		const BOOLEAN useAhci = ahciStatus == Kernel::IO::BlockIoStatus::Success &&
			Kernel::IO::Drivers::AhciController::GetDeviceCount() != 0;
		if (useAhci)
		{
			Kernel::System::Interrupts::InterruptArchitecture::EnableInterrupts();
			if (Kernel::IO::Drivers::AhciController::UsesHardwareInterrupts())
			{
				constexpr CHAR8 ahciIrqMessage[] = u8"\r\nAHCI PCI MSI hardware interrupts enabled.\r\n";
				console.Write(ahciIrqMessage, sizeof(ahciIrqMessage) - 1);
			}
			else
			{
				constexpr CHAR8 ahciPollingMessage[] = u8"\r\nAHCI MSI unavailable; using polled completion.\r\n";
				console.Write(ahciPollingMessage, sizeof(ahciPollingMessage) - 1);
			}
		}
		else
		{
			const Kernel::IO::BlockIoStatus ataStatus = Kernel::IO::Drivers::AtaPioController::Initialize();
			if (ataStatus == Kernel::IO::BlockIoStatus::Unsupported)
			{
				constexpr CHAR8 unsupportedAtaMessage[] = u8"\r\nATA PIO is not supported on this architecture.\r\n";
				console.Write(unsupportedAtaMessage, sizeof(unsupportedAtaMessage) - 1);
			}
		}
		const UINTN storageDeviceCount = useAhci
			? Kernel::IO::Drivers::AhciController::GetDeviceCount()
			: Kernel::IO::Drivers::AtaPioController::GetDeviceCount();
		if (storageDeviceCount == 0)
		{
			constexpr CHAR8 noDiskMessage[] = u8"\r\nNo AHCI or ATA PIO block devices found; continuing without storage.\r\n";
			console.Write(noDiskMessage, sizeof(noDiskMessage) - 1);
		}
		else
		{
			const Kernel::FileSystem::FileStatus registrationStatus = Kernel::FileSystem::RegisterBuiltInFileSystems();
			if (registrationStatus != Kernel::FileSystem::FileStatus::Success)
			{
				constexpr CHAR8 vfsRegistrationFailed[] = u8"\r\nBuilt-in filesystem registration failed.\r\n";
				console.Write(vfsRegistrationFailed, sizeof(vfsRegistrationFailed) - 1);
				return;
			}

			const Kernel::IO::BlockDevice* bootDisk = useAhci
				? Kernel::IO::Drivers::AhciController::GetDevice(0)
				: Kernel::IO::Drivers::AtaPioController::GetDevice(0);
			if (bootDisk == nullptr) return;
#if defined(KERNEL_ARCH_X64) && defined(_DEBUG)
			const UINT64 ahciInterruptCountBefore = useAhci
				? Kernel::IO::Drivers::AhciController::GetInterruptHandlerInvocationCount()
				: 0;
#endif
			const Kernel::IO::BlockIoStatus readStatus = bootDisk->ReadBlocks(0, 1, g_sectorZero);
#if defined(KERNEL_ARCH_X64) && defined(_DEBUG)
			if (!useAhci)
				WriteDiagnosticResult(console, u8"AHCI completion interrupt", u8"SKIP (AHCI not active)");
			else if (!Kernel::IO::Drivers::AhciController::UsesHardwareInterrupts())
				WriteDiagnosticResult(console, u8"AHCI completion interrupt", u8"SKIP (MSI unavailable)");
			else
			{
				g_ahciInterruptDiagnosticExecuted = TRUE;
				const BOOLEAN interruptDelivered = readStatus == Kernel::IO::BlockIoStatus::Success &&
					Kernel::IO::Drivers::AhciController::GetInterruptHandlerInvocationCount() > ahciInterruptCountBefore;
				g_ahciInterruptDiagnosticPassed = interruptDelivered;
				WriteDiagnosticResult(console, u8"AHCI completion interrupt delivered",
					interruptDelivered ? u8"PASS" : u8"FAIL");
			}
#endif
			if (readStatus == Kernel::IO::BlockIoStatus::Success)
			{
				if (useAhci)
				{
					constexpr CHAR8 diskReadyMessage[] = u8"\r\nAHCI DMA block read succeeded; sector 0 signature: ";
					console.Write(diskReadyMessage, sizeof(diskReadyMessage) - 1);
				}
				else
				{
					constexpr CHAR8 diskReadyMessage[] = u8"\r\nATA PIO block read succeeded; sector 0 signature: ";
					console.Write(diskReadyMessage, sizeof(diskReadyMessage) - 1);
				}
				if (g_sectorZero[510] == 0x55 && g_sectorZero[511] == 0xAA)
				{
					constexpr CHAR8 validSignatureMessage[] = u8"0xAA55\r\n";
					console.Write(validSignatureMessage, sizeof(validSignatureMessage) - 1);
				}
				else
				{
					constexpr CHAR8 invalidSignatureMessage[] = u8"not an MBR/VBR signature\r\n";
					console.Write(invalidSignatureMessage, sizeof(invalidSignatureMessage) - 1);
				}

				for (UINTN deviceIndex = 0; deviceIndex < storageDeviceCount; ++deviceIndex)
				{
					const Kernel::IO::BlockDevice* device = useAhci
						? Kernel::IO::Drivers::AhciController::GetDevice(deviceIndex)
						: Kernel::IO::Drivers::AtaPioController::GetDevice(deviceIndex);
					if (device == nullptr)
						continue;

					Kernel::IO::Partitions::PartitionInfo partitions[32];
					UINTN partitionCount = 0;
					const auto queryStatus = Kernel::IO::Partitions::PartitionParser::QueryMap(*device, partitions, 32, &partitionCount);

					if (queryStatus == Kernel::IO::BlockIoStatus::Unsupported ||
						(queryStatus == Kernel::IO::BlockIoStatus::Success && partitionCount == 0))
					{
						MountVolume(console, Kernel::FileSystem::VolumeHandle::Create(
							const_cast<Kernel::IO::BlockDevice*>(device), 0, device->BlockCount));
						continue;
					}
					if (queryStatus != Kernel::IO::BlockIoStatus::Success)
					{
						constexpr CHAR8 partitionQueryFailed[] = u8"\r\nPartition map validation failed; raw-volume fallback skipped.\r\n";
						console.Write(partitionQueryFailed, sizeof(partitionQueryFailed) - 1);
						continue;
					}

					for (UINTN p = 0; p < partitionCount; ++p)
					{
						const auto& partition = partitions[p];
						if (g_partitionAdapterCount >= MaximumPartitionAdapters)
						{
							constexpr CHAR8 adapterCapacity[] = u8"\r\nPartition adapter capacity reached; remaining partitions skipped.\r\n";
							console.Write(adapterCapacity, sizeof(adapterCapacity) - 1);
							break;
						}
						auto& partitionAdapter = g_partitionAdapters[g_partitionAdapterCount];
						const auto adapterStatus = Kernel::IO::Partitions::PartitionBlockDevice::Create(
							*device, partition, &partitionAdapter);
						if (adapterStatus != Kernel::IO::BlockIoStatus::Success)
						{
							constexpr CHAR8 adapterFailure[] = u8"\r\nPartition block-device creation failed (status ";
							constexpr CHAR8 suffix[] = u8")";
							console.Write(adapterFailure, sizeof(adapterFailure) - 1);
							WriteDecimal(console, static_cast<UINTN>(adapterStatus));
							console.Write(suffix, sizeof(suffix) - 1);
							constexpr CHAR8 partitionDetails[] = u8" device=";
							constexpr CHAR8 schemeLabel[] = u8", scheme=";
							constexpr CHAR8 startLabel[] = u8", start=";
							constexpr CHAR8 countLabel[] = u8", sectors=";
							constexpr CHAR8 deviceCountLabel[] = u8", device-blocks=";
							console.Write(partitionDetails, sizeof(partitionDetails) - 1);
							WriteDecimal(console, deviceIndex);
							console.Write(schemeLabel, sizeof(schemeLabel) - 1);
							WriteDecimal(console, static_cast<UINTN>(partition.Scheme));
							console.Write(startLabel, sizeof(startLabel) - 1);
							WriteDecimal64(console, partition.StartingLba);
							console.Write(countLabel, sizeof(countLabel) - 1);
							WriteDecimal64(console, partition.SectorCount);
							console.Write(deviceCountLabel, sizeof(deviceCountLabel) - 1);
							WriteDecimal64(console, device->BlockCount);
							console.Write("\r\n", 2);
							continue;
						}
						++g_partitionAdapterCount;
						MountVolume(console, Kernel::FileSystem::VolumeHandle::Create(
							&partitionAdapter.Device, 0, partitionAdapter.BlockCount));
					}
				}
			}
			else
			{
				if (useAhci)
				{
					constexpr CHAR8 diskReadFailedMessage[] = u8"\r\nAHCI DMA block read failed.\r\n";
					console.Write(diskReadFailedMessage, sizeof(diskReadFailedMessage) - 1);
				}
				else
				{
					constexpr CHAR8 diskReadFailedMessage[] = u8"\r\nATA PIO block read failed.\r\n";
					console.Write(diskReadFailedMessage, sizeof(diskReadFailedMessage) - 1);
				}
			}
		}
#if defined(KERNEL_ARCH_X64) && defined(_DEBUG)
		RunPartitionDiagnostics(console);
		RunFat12Diagnostics(console);
		RunExtDiagnostics(console);
		RunExFatDiagnostics(console);
		g_vfsDiagnosticsPassed = RunVfsDiagnostics(console);
		WriteDiagnosticResult(console, u8"VFS diagnostics",
			g_vfsDiagnosticsPassed ? u8"PASS" : u8"FAIL");
		g_timerDiagnosticsPassed = RunLocalTimerDiagnostics(console);
		WriteDiagnosticResult(console, u8"local timer diagnostics",
			g_timerDiagnosticsPassed ? u8"PASS" : u8"FAIL");
		g_contextSwitchDiagnosticsPassed = RunCpuContextDiagnostics(console);
		WriteDiagnosticResult(console, u8"CPU context diagnostics",
			g_contextSwitchDiagnosticsPassed ? u8"PASS" : u8"FAIL");
		g_irqSpinLockDiagnosticsPassed = RunIrqSpinLockDiagnostics(console);
		WriteDiagnosticResult(console, u8"IRQ spin-lock diagnostics",
			g_irqSpinLockDiagnosticsPassed ? u8"PASS" : u8"FAIL");
		g_threadManagerDiagnosticsPassed = RunThreadManagerDiagnostics(console);
		g_timedWaitDiagnosticsPassed = RunTimedWaitDiagnostics(console);
		RunAsyncPreemptionDiagnostics(console);
		g_syscallDiagnosticsPassed = RunSyscallSafetyDiagnostics(console);
		WriteDiagnosticResult(console, u8"syscall safety diagnostics",
			g_syscallDiagnosticsPassed ? u8"PASS" : u8"FAIL");
		g_exceptionDispatchDiagnosticsPassed = RunExceptionDispatchDiagnostics(console);
		const BOOLEAN serialReceiveDiagnosticsPassed =
			RunSerialReceiveDiagnostics(console, serialInitializationStatus);
		const BOOLEAN allDiagnosticsPassed = g_extendedStateDiagnosticsPassed &&
			g_cpuTopologyDiagnosticsPassed &&
			g_guardedEntryStackDiagnosticsPassed && g_kernelClockDiagnosticsPassed &&
			g_addressSpaceDiagnosticsPassed && g_capabilityDiagnosticsPassed &&
			g_vfsDiagnosticsPassed && g_timerDiagnosticsPassed && g_interruptWaitDiagnosticsPassed &&
			g_contextSwitchDiagnosticsPassed && g_irqSpinLockDiagnosticsPassed && g_syscallDiagnosticsPassed &&
			g_exceptionDispatchDiagnosticsPassed &&
			g_freestandingRuntimeDiagnosticsPassed &&
			g_ahciInterruptDiagnosticPassed && g_partitionDiagnosticsPassed && g_fat12DiagnosticsPassed &&
			g_extDiagnosticsPassed && g_exFatDiagnosticsPassed &&
			g_threadManagerDiagnosticsPassed && g_timedWaitDiagnosticsPassed && g_asyncPreemptionDiagnosticsPassed;
		const BOOLEAN serialAndKernelDiagnosticsPassed = allDiagnosticsPassed && serialReceiveDiagnosticsPassed;
		const CHAR8* suiteResult = serialAndKernelDiagnosticsPassed
			? u8"PASS"
			: g_ahciInterruptDiagnosticExecuted ? u8"FAIL (see individual results)"
			: u8"INCOMPLETE (AHCI MSI unavailable)";
		WriteDiagnosticResult(console, u8"x64 kernel diagnostic suite", suiteResult);
#endif
		CRT_Terminate();
		Kernel::System::Processes::KernelThreadId persistentWorkerId = 0;
		const auto workerStatus = Kernel::System::Processes::ThreadManager::CreateKernelThread(
			&PersistentKernelWorkerEntry, nullptr, &persistentWorkerId);
		if (workerStatus != Kernel::System::Processes::ThreadManagerStatus::Success)
		{
			WriteEarlyText(u8"[KERNEL] persistent worker initialization failed (status ");
			WriteEarlyDecimal(static_cast<UINTN>(workerStatus));
			WriteEarlyText(u8").\r\n");
#if defined(_DEBUG)
			WriteEarlyText(u8"[KTEST] persistent kernel idle and worker execution: FAIL\r\n");
#endif
			for (;;)
				Kernel::System::Architecture::CpuArchitecture::Halt();
		}
		const auto schedulerStatus = Kernel::System::Processes::ThreadManager::Run();
		WriteEarlyText(u8"[KERNEL] persistent scheduler returned unexpectedly (status ");
		WriteEarlyDecimal(static_cast<UINTN>(schedulerStatus));
		WriteEarlyText(u8").\r\n");
#if defined(_DEBUG)
		WriteEarlyText(u8"[KTEST] persistent kernel idle and worker execution: FAIL\r\n");
#endif
		for (;;)
			Kernel::System::Architecture::CpuArchitecture::Halt();
	}
}

namespace
{
#if defined(KERNEL_ARCH_X64) && defined(_DEBUG)
	BOOLEAN RunVfsDiagnostics(Kernel::System::Console& console)
	{
		using Kernel::FileSystem::FileAttribute;
		using Kernel::FileSystem::FileHandle;
		using Kernel::FileSystem::FileInfo;
		using Kernel::FileSystem::FileMode;
		using Kernel::FileSystem::FileStatus;
		using Kernel::FileSystem::VirtualFileSystem;

		BOOLEAN rootEnumerationPassed = g_mountedVolumeCount != 0;
		BOOLEAN nestedEnumerationsPassed = TRUE;
		UINTN enumeratedMountCount = 0;
		UINTN nestedDirectoryCount = 0;
		CHAR16 selectedFilePath[256]{};
		UINT64 selectedFileSize = 0;
		BOOLEAN selectedFile = FALSE;

		for (UINTN mountOffset = 0; mountOffset < g_mountedVolumeCount; ++mountOffset)
		{
			CHAR16 mountPath[16]{};
			BuildVolumeMountPath(g_mountedVolumeIndices[mountOffset], mountPath);
			UINTN entryCount = 0;
			const FileStatus enumerationStatus = VirtualFileSystem::Enumerate(mountPath,
				g_vfsDiagnosticEntries, VfsDiagnosticEntryCapacity, &entryCount);
			if (enumerationStatus != FileStatus::Success || entryCount > VfsDiagnosticEntryCapacity)
			{
				rootEnumerationPassed = FALSE;
				continue;
			}
			++enumeratedMountCount;

			for (UINTN entryIndex = 0; entryIndex < entryCount; ++entryIndex)
			{
				const auto& entry = g_vfsDiagnosticEntries[entryIndex];
				if ((entry.Info.Attribute & FileAttribute::Directory) != 0)
				{
					CHAR16 directoryPath[256]{};
					if (!BuildVfsEntryPath(mountPath, entry.Name, directoryPath,
						sizeof(directoryPath) / sizeof(directoryPath[0])))
						continue;
					++nestedDirectoryCount;
					UINTN nestedEntryCount = 0;
					const FileStatus nestedStatus = VirtualFileSystem::Enumerate(directoryPath,
						g_vfsDiagnosticNestedEntries, VfsDiagnosticEntryCapacity, &nestedEntryCount);
					if (nestedStatus != FileStatus::Success || nestedEntryCount > VfsDiagnosticEntryCapacity)
						nestedEnumerationsPassed = FALSE;
				}
				else if (!selectedFile && entry.Info.FileSize != 0 &&
					BuildVfsEntryPath(mountPath, entry.Name, selectedFilePath,
						sizeof(selectedFilePath) / sizeof(selectedFilePath[0])))
				{
					selectedFile = TRUE;
					selectedFileSize = entry.Info.FileSize;
				}
			}
		}

		rootEnumerationPassed = rootEnumerationPassed && enumeratedMountCount == g_mountedVolumeCount;
		WriteDiagnosticResult(console, u8"VFS enumerates mounted volume roots",
			rootEnumerationPassed ? u8"PASS" : u8"FAIL");
		const BOOLEAN nestedEnumerationPassed = nestedDirectoryCount != 0 && nestedEnumerationsPassed;
		WriteDiagnosticResult(console, u8"VFS enumerates nested directories",
			nestedEnumerationPassed ? u8"PASS" : u8"FAIL");

		FileInfo metadata{};
		const FileStatus metadataStatus = selectedFile
			? VirtualFileSystem::GetFileInfo(selectedFilePath, &metadata)
			: FileStatus::NotFound;
		const BOOLEAN metadataPassed = selectedFile && metadataStatus == FileStatus::Success &&
			metadata.FileSize == selectedFileSize && (metadata.Attribute & FileAttribute::Directory) == 0;
		FileHandle handle{};
		const FileStatus openStatus = selectedFile
			? VirtualFileSystem::OpenFile(selectedFilePath, FileMode::Read, 0, &handle)
			: FileStatus::NotFound;
		const BOOLEAN opened = openStatus == FileStatus::Success && handle.IsValid() &&
			handle.Size == selectedFileSize;
		WriteDiagnosticResult(console, u8"VFS metadata and read-only file open",
			metadataPassed && opened ? u8"PASS" : u8"FAIL");

		BOOLEAN rangeReadsPassed = FALSE;
		if (handle.IsValid() && selectedFileSize != 0)
		{
			UINT8 buffer[4]{};
			const UINTN firstRequest = selectedFileSize < sizeof(buffer)
				? static_cast<UINTN>(selectedFileSize) : sizeof(buffer);
			UINTN firstReadCount = firstRequest;
			const FileStatus firstReadStatus = handle.Read(&firstReadCount, buffer);
			UINT64 firstPosition = 0;
			const BOOLEAN firstReadPassed = firstReadStatus == FileStatus::Success &&
				firstReadCount == firstRequest && handle.GetPosition(&firstPosition) == FileStatus::Success &&
				firstPosition == firstRequest;

			UINT64 offset = selectedFileSize / 2;
			if (offset == 0 && selectedFileSize > 1)
				offset = 1;
			const UINT64 remaining = selectedFileSize - offset;
			const UINTN offsetRequest = remaining < sizeof(buffer)
				? static_cast<UINTN>(remaining) : sizeof(buffer);
			const BOOLEAN positioned = handle.SetPosition(offset) == FileStatus::Success;
			UINTN offsetReadCount = offsetRequest;
			const FileStatus offsetReadStatus = positioned
				? handle.Read(&offsetReadCount, buffer) : FileStatus::InvalidParameters;
			UINT64 offsetPosition = 0;
			const BOOLEAN offsetReadPassed = offsetReadStatus == FileStatus::Success &&
				offsetReadCount == offsetRequest && handle.GetPosition(&offsetPosition) == FileStatus::Success &&
				offsetPosition == offset + offsetRequest;

			const BOOLEAN eofPositioned = handle.SetPosition(selectedFileSize) == FileStatus::Success;
			UINTN eofReadCount = 1;
			const FileStatus eofStatus = eofPositioned
				? handle.Read(&eofReadCount, buffer) : FileStatus::InvalidParameters;
			const BOOLEAN eofHandled = eofStatus == FileStatus::EndOfFile && eofReadCount == 0;
			const BOOLEAN closed = handle.Close() == FileStatus::Success;
			rangeReadsPassed = firstReadPassed && offsetReadPassed && eofHandled && closed;
		}
		else if (handle.IsValid())
			handle.Close();
		WriteDiagnosticResult(console, u8"VFS offset reads, seeking and EOF handling",
			rangeReadsPassed ? u8"PASS" : u8"FAIL");

		g_vfsDiagnosticsPassed = rootEnumerationPassed && nestedEnumerationPassed &&
			metadataPassed && opened && rangeReadsPassed;
		return g_vfsDiagnosticsPassed;
	}

	BOOLEAN RunAddressSpaceDiagnostics(Kernel::System::Console& console, UINT64 firmwareCr3,
		UINT64* userAddressBase)
	{
		if (userAddressBase == nullptr)
			return FALSE;

		Kernel::Memory::AddressSpace addressSpace;
		const auto createStatus = Kernel::Memory::VirtualMemoryManager::CreateAddressSpace(addressSpace);
		const BOOLEAN created = createStatus == Kernel::Memory::VirtualMemoryStatus::Success;
		WriteDiagnosticResult(console, u8"user address-space create", created ? u8"PASS" : u8"FAIL");
		if (!created)
			return FALSE;

		const UINT64 base = addressSpace.GetUserAddressBase();
		*userAddressBase = base;
		BOOLEAN passed = TRUE;

#if defined(KERNEL_ARCH_X64)
		Kernel::Memory::KernelVirtualRange kernelRange;
		const auto reserveKernelRangeStatus = Kernel::Memory::VirtualMemoryManager::ReserveKernelVirtualRange(
			1, kernelRange);
		const BOOLEAN kernelRangeReserved = reserveKernelRangeStatus ==
			Kernel::Memory::VirtualMemoryStatus::Success && kernelRange.IsValid();
		const UINT64 kernelRangeReservedBase = kernelRangeReserved
			? kernelRange.GetReservedBaseAddress() : 0;
		const BOOLEAN guardedLayoutValid = kernelRangeReserved &&
			kernelRange.GetUsableBaseAddress() == kernelRangeReservedBase +
			Kernel::Memory::VirtualMemoryPageSize &&
			kernelRange.GetUpperGuardAddress() == kernelRange.GetUsableBaseAddress() +
			kernelRange.GetUsablePageCount() * Kernel::Memory::VirtualMemoryPageSize;
		if (!guardedLayoutValid)
		{
			WriteDiagnosticText(console, u8"[KTEST detail] guarded range reserve status=");
			WriteDiagnosticHex64(console, static_cast<UINT64>(reserveKernelRangeStatus));
			WriteDiagnosticText(console, u8"\r\n");
		}
		WriteDiagnosticResult(console, u8"guarded kernel virtual-range reservation",
			guardedLayoutValid ? u8"PASS" : u8"FAIL");
		passed = guardedLayoutValid && passed;

		VOID_PTR kernelPage = kernelRangeReserved
			? Kernel::Memory::PageAllocator::AllocatePagesZeroed(1) : nullptr;
		const UINT64 kernelPagePhysicalAddress = static_cast<UINT64>(reinterpret_cast<UINTN>(kernelPage));
		const auto executableKernelMapStatus = kernelPage != nullptr
			? Kernel::Memory::VirtualMemoryManager::MapKernelPage(kernelRange, 0, kernelPagePhysicalAddress,
				Kernel::Memory::PagePermissions::Writable | Kernel::Memory::PagePermissions::Executable)
			: Kernel::Memory::VirtualMemoryStatus::OutOfMemory;
		const BOOLEAN executableKernelMapRejected = kernelPage != nullptr && executableKernelMapStatus ==
			Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
		WriteDiagnosticResult(console, u8"kernel range rejects executable stack mappings",
			executableKernelMapRejected ? u8"PASS" : u8"FAIL");
		passed = executableKernelMapRejected && passed;

		const auto kernelMapStatus = kernelPage != nullptr && kernelRangeReserved
			? Kernel::Memory::VirtualMemoryManager::MapKernelPage(kernelRange, 0, kernelPagePhysicalAddress,
				Kernel::Memory::PagePermissions::Writable)
			: Kernel::Memory::VirtualMemoryStatus::OutOfMemory;
		const BOOLEAN kernelPageMapped = kernelMapStatus == Kernel::Memory::VirtualMemoryStatus::Success;
		const BOOLEAN kernelRangeBoundaryRejected = kernelPageMapped &&
			Kernel::Memory::VirtualMemoryManager::MapKernelPage(kernelRange, 1, kernelPagePhysicalAddress,
				Kernel::Memory::PagePermissions::Writable) == Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
		WriteDiagnosticResult(console, u8"kernel virtual-range mapping rejects cross-boundary index",
			kernelRangeBoundaryRejected ? u8"PASS" : u8"FAIL");
		passed = kernelRangeBoundaryRejected && passed;
		const auto duplicateKernelMapStatus = kernelPageMapped
			? Kernel::Memory::VirtualMemoryManager::MapKernelPage(kernelRange, 0, kernelPagePhysicalAddress,
				Kernel::Memory::PagePermissions::Writable)
			: Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
		const BOOLEAN duplicateKernelMapRejected = kernelPageMapped && duplicateKernelMapStatus ==
			Kernel::Memory::VirtualMemoryStatus::AddressAlreadyMapped;
		WriteDiagnosticResult(console, u8"duplicate kernel-page mapping rejected",
			duplicateKernelMapRejected ? u8"PASS" : u8"FAIL");
		passed = duplicateKernelMapRejected && passed;
		if (kernelPageMapped)
			*static_cast<volatile UINT8*>(kernelPage) = 0x5A;

		UINT64 kernelPageTranslation = 0;
		const auto kernelTranslationStatus = kernelPageMapped
			? Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(
				kernelRange.GetUsableBaseAddress(), &kernelPageTranslation)
			: Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
		const BOOLEAN kernelPageTranslationMatched = kernelPageMapped &&
			kernelTranslationStatus == Kernel::Memory::VirtualMemoryStatus::Success &&
			kernelPageTranslation == kernelPagePhysicalAddress;
		const auto lowerGuardStatus = kernelRangeReserved
			? Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(
				kernelRange.GetReservedBaseAddress(), &kernelPageTranslation)
			: Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
		const auto upperGuardStatus = kernelRangeReserved
			? Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(
				kernelRange.GetUpperGuardAddress(), &kernelPageTranslation)
			: Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
		const BOOLEAN kernelGuardsUnmapped = kernelPageMapped &&
			lowerGuardStatus == Kernel::Memory::VirtualMemoryStatus::AddressNotMapped &&
			upperGuardStatus == Kernel::Memory::VirtualMemoryStatus::AddressNotMapped;
		WriteDiagnosticResult(console, u8"kernel stack mapping and guard pages",
			kernelPageTranslationMatched && kernelGuardsUnmapped ? u8"PASS" : u8"FAIL");
		passed = kernelPageTranslationMatched && kernelGuardsUnmapped && passed;

		const auto releaseWhileMappedStatus = kernelPageMapped
			? Kernel::Memory::VirtualMemoryManager::ReleaseKernelVirtualRange(kernelRange)
			: Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
		const BOOLEAN mappedRangeProtected = kernelPageMapped && releaseWhileMappedStatus ==
			Kernel::Memory::VirtualMemoryStatus::KernelRangeStillMapped;
		WriteDiagnosticResult(console, u8"mapped kernel range cannot be reclaimed",
			mappedRangeProtected ? u8"PASS" : u8"FAIL");
		passed = mappedRangeProtected && passed;

		const auto kernelAddressSpaceSwitchStatus = kernelPageMapped
			? Kernel::Memory::VirtualMemoryManager::SwitchAddressSpace(addressSpace)
			: Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
		const BOOLEAN kernelRangeShared = kernelAddressSpaceSwitchStatus ==
			Kernel::Memory::VirtualMemoryStatus::Success &&
			*reinterpret_cast<volatile const UINT8*>(static_cast<UINTN>(kernelRange.GetUsableBaseAddress())) == 0x5A;
		if (kernelRangeShared)
			*reinterpret_cast<volatile UINT8*>(static_cast<UINTN>(kernelRange.GetUsableBaseAddress())) = 0xA5;
		const BOOLEAN kernelRootRestored = Kernel::Memory::VirtualMemoryManager::SwitchToKernelAddressSpace() ==
			Kernel::Memory::VirtualMemoryStatus::Success;
		const BOOLEAN kernelWriteShared = kernelRootRestored && kernelPageMapped &&
			*static_cast<volatile const UINT8*>(kernelPage) == 0xA5;
		WriteDiagnosticResult(console, u8"supervisor kernel mapping shared across address spaces",
			kernelRangeShared && kernelWriteShared ? u8"PASS" : u8"FAIL");
		passed = kernelRangeShared && kernelWriteShared && passed;

		const auto kernelUnmapStatus = kernelPageMapped && kernelRootRestored
			? Kernel::Memory::VirtualMemoryManager::UnmapKernelPage(kernelRange, 0)
			: Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
		UINT64 unmappedKernelPhysicalAddress = 0;
		const auto unmappedKernelTranslationStatus = kernelUnmapStatus ==
			Kernel::Memory::VirtualMemoryStatus::Success
			? Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(
				kernelRange.GetUsableBaseAddress(), &unmappedKernelPhysicalAddress)
			: Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
		const BOOLEAN kernelPageUnmapped = kernelUnmapStatus == Kernel::Memory::VirtualMemoryStatus::Success &&
			unmappedKernelTranslationStatus == Kernel::Memory::VirtualMemoryStatus::AddressNotMapped;
		const auto releaseKernelRangeStatus = kernelRange.IsValid() && (!kernelPageMapped || kernelPageUnmapped)
			? Kernel::Memory::VirtualMemoryManager::ReleaseKernelVirtualRange(kernelRange)
			: Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
		const BOOLEAN kernelRangeReleased = (kernelRangeReserved && (!kernelPageMapped || kernelPageUnmapped)) &&
			releaseKernelRangeStatus ==
			Kernel::Memory::VirtualMemoryStatus::Success && !kernelRange.IsValid();
		if (kernelPage != nullptr && (!kernelPageMapped || kernelPageUnmapped))
			passed = Kernel::Memory::PageAllocator::FreePages(kernelPage, 1) ==
			Kernel::Memory::Status::Success && passed;
		WriteDiagnosticResult(console, u8"kernel page unmap and range reclamation",
			kernelPageUnmapped && kernelRangeReleased ? u8"PASS" : u8"FAIL");
		passed = kernelPageUnmapped && kernelRangeReleased && passed;

		Kernel::Memory::KernelVirtualRange reusedKernelRange;
		const auto reuseKernelRangeStatus = kernelRangeReleased
			? Kernel::Memory::VirtualMemoryManager::ReserveKernelVirtualRange(1, reusedKernelRange)
			: Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
		const BOOLEAN kernelRangeReused = reuseKernelRangeStatus ==
			Kernel::Memory::VirtualMemoryStatus::Success && reusedKernelRange.IsValid() &&
			reusedKernelRange.GetReservedBaseAddress() == kernelRangeReservedBase;
		const auto releaseReusedRangeStatus = reusedKernelRange.IsValid()
			? Kernel::Memory::VirtualMemoryManager::ReleaseKernelVirtualRange(reusedKernelRange)
			: Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
		WriteDiagnosticResult(console, u8"kernel virtual-range slot reclamation and reuse",
			kernelRangeReused && releaseReusedRangeStatus == Kernel::Memory::VirtualMemoryStatus::Success
			? u8"PASS" : u8"FAIL");
		passed = kernelRangeReused && releaseReusedRangeStatus ==
			Kernel::Memory::VirtualMemoryStatus::Success && passed;
		const BOOLEAN rangeReservationDiagnosticsPassed = RunKernelRangeReservationDiagnostics(console);
		passed = rangeReservationDiagnosticsPassed && passed;
		const BOOLEAN userMemoryRangeDiagnosticsPassed = RunUserMemoryRangeDiagnostics(console);
		passed = userMemoryRangeDiagnosticsPassed && passed;
		Kernel::Memory::KernelStack partialFailureStack;
		const auto pageFailureInjectionStatus =
			Kernel::Memory::PageAllocator::FailPageAllocationAfterForTesting(1);
		const auto partialFailureStatus = pageFailureInjectionStatus == Kernel::Memory::Status::Success
			? partialFailureStack.Allocate(2 * Kernel::Memory::VirtualMemoryPageSize)
			: Kernel::Memory::KernelStackStatus::NotInitialized;
		Kernel::Memory::PageAllocator::ClearPageAllocationFailureForTesting();
		const BOOLEAN partialFailureRolledBack =
			pageFailureInjectionStatus == Kernel::Memory::Status::Success &&
			partialFailureStatus == Kernel::Memory::KernelStackStatus::OutOfMemory &&
			!partialFailureStack.HasResources();
		const auto partialFailureCleanupStatus = partialFailureStack.HasResources()
			? partialFailureStack.Release() : Kernel::Memory::KernelStackStatus::Success;
		Kernel::Memory::KernelStack recoveryStack;
		const auto recoveryAllocationStatus = recoveryStack.Allocate(2 * Kernel::Memory::VirtualMemoryPageSize);
		const auto recoveryReleaseStatus = recoveryAllocationStatus == Kernel::Memory::KernelStackStatus::Success
			? recoveryStack.Release() : Kernel::Memory::KernelStackStatus::InvalidParameters;
		const BOOLEAN partialFailurePassed = partialFailureRolledBack &&
			partialFailureCleanupStatus == Kernel::Memory::KernelStackStatus::Success &&
			recoveryAllocationStatus == Kernel::Memory::KernelStackStatus::Success &&
			recoveryReleaseStatus == Kernel::Memory::KernelStackStatus::Success && !recoveryStack.HasResources();
		WriteDiagnosticResult(console, u8"partial guarded stack allocation failure reclaims mappings and pages",
			partialFailurePassed ? u8"PASS" : u8"FAIL");
		passed = partialFailurePassed && passed;

		Kernel::Memory::KernelStack stack;
		const BOOLEAN invalidStackParametersRejected =
			stack.Allocate(0) == Kernel::Memory::KernelStackStatus::InvalidParameters &&
			stack.Allocate(Kernel::Memory::VirtualMemoryPageSize, 24) ==
			Kernel::Memory::KernelStackStatus::InvalidParameters &&
			stack.Allocate(1023 * Kernel::Memory::VirtualMemoryPageSize) ==
			Kernel::Memory::KernelStackStatus::InvalidParameters;
		const auto stackAllocateStatus = stack.Allocate(2 * Kernel::Memory::VirtualMemoryPageSize + 1, 64);
		const BOOLEAN stackAllocated = stackAllocateStatus == Kernel::Memory::KernelStackStatus::Success &&
			stack.IsAllocated();
		const UINT64 stackBase = stack.GetUsableBaseAddress();
		const UINT64 stackTop = stack.GetTopAddress();
		const BOOLEAN stackGeometryValid = stackAllocated && invalidStackParametersRejected &&
			stack.GetRequestedSize() == 2 * Kernel::Memory::VirtualMemoryPageSize + 1 &&
			stack.GetMappedSize() == 3 * Kernel::Memory::VirtualMemoryPageSize &&
			stack.GetAlignment() == 64 && stackBase > stack.GetLowerGuardAddress() &&
			stackBase - stack.GetLowerGuardAddress() == Kernel::Memory::VirtualMemoryPageSize &&
			stackTop == stack.GetUpperGuardAddress() && (stackTop & 63) == 0;
		WriteDiagnosticResult(console, u8"kernel stack allocation size, alignment and bounds",
			stackGeometryValid ? u8"PASS" : u8"FAIL");
		passed = stackGeometryValid && passed;

		UINT64 translatedStackAddress = 0;
		const auto stackMapStatus = stackAllocated
			? Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(stackBase, &translatedStackAddress)
			: Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
		const auto stackLowerGuardStatus = stackAllocated
			? Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(
				stack.GetLowerGuardAddress(), &translatedStackAddress)
			: Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
		const auto stackUpperGuardStatus = stackAllocated
			? Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(stackTop, &translatedStackAddress)
			: Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
		if (stackAllocated)
		{
			*reinterpret_cast<volatile UINT8*>(static_cast<UINTN>(stackBase)) = 0x5A;
			*reinterpret_cast<volatile UINT8*>(static_cast<UINTN>(stackTop - 1)) = 0xA5;
		}
		const BOOLEAN stackMappingAndGuardsValid = stackAllocated &&
			stackMapStatus == Kernel::Memory::VirtualMemoryStatus::Success &&
			stackLowerGuardStatus == Kernel::Memory::VirtualMemoryStatus::AddressNotMapped &&
			stackUpperGuardStatus == Kernel::Memory::VirtualMemoryStatus::AddressNotMapped;
		WriteDiagnosticResult(console, u8"kernel stack pages mapped with unmapped guard pages",
			stackMappingAndGuardsValid ? u8"PASS" : u8"FAIL");
		passed = stackMappingAndGuardsValid && passed;
		const BOOLEAN stackPermissionsValid = stackAllocated &&
			HasSupervisorWritableNxKernelStack(stackBase, stackTop);
		WriteDiagnosticResult(console, u8"kernel stack pages are supervisor writable and NX",
			stackPermissionsValid ? u8"PASS" : u8"FAIL");
		passed = stackPermissionsValid && passed;

		const BOOLEAN stackReferenceRetained = stackAllocated &&
			stack.RetainForExecutionContext() == Kernel::Memory::KernelStackStatus::Success;
		const BOOLEAN activeStackReleaseRejected = stackReferenceRetained &&
			stack.Release() == Kernel::Memory::KernelStackStatus::ExecutionContextActive &&
			stack.GetExecutionContextReferenceCount() == 1;
		const BOOLEAN stackReferenceReleased = stackReferenceRetained &&
			stack.ReleaseExecutionContextReference() == Kernel::Memory::KernelStackStatus::Success;
		const BOOLEAN stackReclaimed = stackAllocated && stackReferenceReleased &&
			stack.Release() == Kernel::Memory::KernelStackStatus::Success && !stack.IsAllocated();
		const auto postReleaseStackStatus = stackReclaimed
			? Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(stackBase, &translatedStackAddress)
			: Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
		const auto finalStackCleanupStatus = stack.GetExecutionContextReferenceCount() == 0
			? stack.Release() : Kernel::Memory::KernelStackStatus::ExecutionContextActive;
		const BOOLEAN stackCleanupComplete = finalStackCleanupStatus ==
			Kernel::Memory::KernelStackStatus::Success && !stack.HasResources();
		WriteDiagnosticResult(console, u8"active execution context prevents stack reclamation",
			activeStackReleaseRejected && stackReclaimed &&
			postReleaseStackStatus == Kernel::Memory::VirtualMemoryStatus::AddressNotMapped &&
			stackCleanupComplete ? u8"PASS" : u8"FAIL");
		passed = activeStackReleaseRejected && stackReclaimed &&
			postReleaseStackStatus == Kernel::Memory::VirtualMemoryStatus::AddressNotMapped &&
			stackCleanupComplete && passed;
#else
		WriteDiagnosticResult(console, u8"guarded kernel virtual range",
			u8"SKIP (architecture backend not implemented)");
#endif

		Kernel::Memory::UserPage wxPage;
		const BOOLEAN wxPageAllocated = Kernel::Memory::PageAllocator::AllocateUserPage(wxPage) ==
			Kernel::Memory::Status::Success;
		const VOID_PTR wxPageAddress = wxPageAllocated ? wxPage.GetAddress() : nullptr;
		const auto wxStatus = wxPageAllocated
			? Kernel::Memory::VirtualMemoryManager::MapUserPage(addressSpace, base,
				static_cast<Kernel::Memory::UserPage&&>(wxPage),
				Kernel::Memory::PagePermissions::Writable | Kernel::Memory::PagePermissions::Executable)
			: Kernel::Memory::VirtualMemoryStatus::OutOfMemory;
		const BOOLEAN wxRejected = wxPageAllocated &&
			wxStatus == Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
		const BOOLEAN wxPageCleanupSucceeded = wxStatus == Kernel::Memory::VirtualMemoryStatus::Success
			? Kernel::Memory::VirtualMemoryManager::UnmapUserPage(addressSpace, base) ==
			Kernel::Memory::VirtualMemoryStatus::Success
			: !wxPageAllocated || Kernel::Memory::PageAllocator::FreePages(wxPageAddress, 1) ==
			Kernel::Memory::Status::Success;
		passed = wxPageCleanupSucceeded && passed;
		WriteDiagnosticResult(console, u8"W^X mapping rejection", wxRejected ? u8"PASS" : u8"FAIL");
		passed = wxRejected && passed;

		Kernel::Memory::UserPage userPage;
		const BOOLEAN pageAllocated = Kernel::Memory::PageAllocator::AllocateUserPage(userPage) ==
			Kernel::Memory::Status::Success;
		const VOID_PTR userPageAddress = pageAllocated ? userPage.GetAddress() : nullptr;
		const UINT64 expectedPhysicalAddress = pageAllocated ? userPage.GetPhysicalAddress() : 0;
		if (pageAllocated)
			*static_cast<volatile UINT8*>(userPage.GetAddress()) = 0xA5;
		const auto mapStatus = pageAllocated
			? Kernel::Memory::VirtualMemoryManager::MapUserPage(addressSpace, base,
				static_cast<Kernel::Memory::UserPage&&>(userPage), Kernel::Memory::PagePermissions::None)
			: Kernel::Memory::VirtualMemoryStatus::OutOfMemory;
		const BOOLEAN mapped = pageAllocated && mapStatus == Kernel::Memory::VirtualMemoryStatus::Success;
		if (pageAllocated && !mapped)
			passed = Kernel::Memory::PageAllocator::FreePages(userPageAddress, 1) ==
			Kernel::Memory::Status::Success && passed;

		UINT64 translatedAddress = 0;
		const auto translateStatus = mapped
			? Kernel::Memory::VirtualMemoryManager::TranslateUserAddress(addressSpace, base, &translatedAddress)
			: Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
		const BOOLEAN translated = mapped && translateStatus == Kernel::Memory::VirtualMemoryStatus::Success &&
			translatedAddress == expectedPhysicalAddress;
		WriteDiagnosticResult(console, u8"user-page mapping and physical translation",
			translated ? u8"PASS" : u8"FAIL");
		passed = translated && passed;

		const UINT64 kernelRootBeforeSwitch = Kernel::Memory::VirtualMemoryManager::GetCurrentPageTableRoot();
		const auto switchStatus = mapped
			? Kernel::Memory::VirtualMemoryManager::SwitchAddressSpace(addressSpace)
			: Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
		const UINT64 activeRoot = ReadCurrentPageTableRoot() & ~static_cast<UINT64>(0xFFF);
		const BOOLEAN switched = switchStatus == Kernel::Memory::VirtualMemoryStatus::Success &&
			activeRoot != 0 && activeRoot != kernelRootBeforeSwitch &&
			Kernel::Memory::VirtualMemoryManager::GetCurrentPageTableRoot() == activeRoot;
		const BOOLEAN pageReadable = switched &&
			*reinterpret_cast<volatile const UINT8*>(static_cast<UINTN>(base)) == 0xA5;
		const BOOLEAN cr3Matches = switched &&
			activeRoot == Kernel::Memory::VirtualMemoryManager::GetCurrentPageTableRoot();
		WriteDiagnosticResult(console, u8"address-space switch and mapped-page access",
			pageReadable && cr3Matches ? u8"PASS" : u8"FAIL");
		passed = pageReadable && cr3Matches && passed;

		const auto unmapStatus = mapped
			? Kernel::Memory::VirtualMemoryManager::UnmapUserPage(addressSpace, base)
			: Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
		translatedAddress = 0;
		const auto unmappedTranslationStatus = Kernel::Memory::VirtualMemoryManager::TranslateUserAddress(
			addressSpace, base, &translatedAddress);
		const BOOLEAN unmapped = unmapStatus == Kernel::Memory::VirtualMemoryStatus::Success &&
			unmappedTranslationStatus == Kernel::Memory::VirtualMemoryStatus::AddressNotMapped;
		WriteDiagnosticResult(console, u8"active unmap and stale-translation rejection",
			unmapped ? u8"PASS" : u8"FAIL");
		passed = unmapped && passed;

		const BOOLEAN returnedToKernel = Kernel::Memory::VirtualMemoryManager::SwitchToKernelAddressSpace() ==
			Kernel::Memory::VirtualMemoryStatus::Success &&
			(ReadCurrentPageTableRoot() & ~static_cast<UINT64>(0xFFF)) ==
			Kernel::Memory::VirtualMemoryManager::GetKernelPageTableRoot();
		const auto destroyStatus = returnedToKernel
			? Kernel::Memory::VirtualMemoryManager::DestroyAddressSpace(addressSpace)
			: Kernel::Memory::VirtualMemoryStatus::AddressSpaceActive;
		const BOOLEAN destroyed = returnedToKernel && destroyStatus == Kernel::Memory::VirtualMemoryStatus::Success &&
			!addressSpace.IsInitialized();
		WriteDiagnosticResult(console, u8"kernel-root restore and address-space destroy",
			destroyed ? u8"PASS" : u8"FAIL");
		passed = destroyed && passed;

		const UINT64 kernelRoot = Kernel::Memory::VirtualMemoryManager::GetKernelPageTableRoot();
		const UINT64 currentRoot = ReadCurrentPageTableRoot() & ~static_cast<UINT64>(0xFFF);
		const BOOLEAN rootHandoff = firmwareCr3 != 0 && firmwareCr3 != kernelRoot &&
			kernelRoot == currentRoot && Kernel::Memory::VirtualMemoryManager::GetCurrentPageTableRoot() == currentRoot;
		WriteDiagnosticText(console, u8"[KTEST] CR3 firmware=");
		WriteDiagnosticHex64(console, firmwareCr3);
		WriteDiagnosticText(console, u8" kernel=");
		WriteDiagnosticHex64(console, kernelRoot);
		WriteDiagnosticText(console, u8"\r\n");
		WriteDiagnosticResult(console, u8"firmware-to-kernel CR3 handoff",
			rootHandoff ? u8"PASS" : u8"FAIL");
		g_addressSpaceDiagnosticsPassed = rootHandoff && passed;
		return g_addressSpaceDiagnosticsPassed;
	}

	BOOLEAN RunCapabilityDiagnostics(Kernel::System::Console& console, UINT64 userAddressBase)
	{
		using namespace Kernel::System::Processes;
		using Kernel::System::Time::KernelClock;
		using Kernel::System::Time::MonotonicClockReading;
		using Kernel::System::Time::MonotonicClockStatus;
		constexpr UINT32 ReadAccess = static_cast<UINT32>(MemoryMapAccess::Read);
		MonotonicClockReading initialClock{};
		if (KernelClock::ReadMonotonicClock(&initialClock) != MonotonicClockStatus::Success ||
			initialClock.FrequencyHz == 0 ||
			initialClock.FrequencyHz > ~static_cast<UINT64>(0) / 60 ||
			initialClock.Ticks > ~static_cast<UINT64>(0) - initialClock.FrequencyHz * 60)
		{
			WriteDiagnosticResult(console, u8"capability expiry clock available", u8"FAIL");
			return FALSE;
		}
		WriteDiagnosticResult(console, u8"capability expiry clock available", u8"PASS");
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
		WriteDiagnosticResult(console, u8"capability diagnostic process create",
			processCreated ? u8"PASS" : u8"FAIL");
		if (!processCreated)
			return FALSE;
		ProcessId otherProcessId = 0;
		const BOOLEAN otherProcessCreated = ProcessManager::Create(createRequest, &otherProcessId) ==
			ProcessStatus::Success;
		WriteDiagnosticResult(console, u8"second capability test process create",
			otherProcessCreated ? u8"PASS" : u8"FAIL");
		if (!otherProcessCreated)
		{
			ProcessManager::Destroy(processId);
			return FALSE;
		}

		g_capabilityDiagnosticProcessId = processId;
		g_capabilityDiagnosticAddressA = requests[0].ResourceId;
		g_capabilityDiagnosticAddressC = requests[2].ResourceId;
		const BOOLEAN policyInstalled = SecurityManager::InstallCapabilityPolicy(
			DiagnosticCapabilityPolicy, nullptr) == SecurityStatus::Success;
		WriteDiagnosticResult(console, u8"scoped diagnostic authorization policy",
			policyInstalled ? u8"PASS" : u8"FAIL");

		Kernel::Memory::VirtualMemoryStatus memoryStatus = Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
		auto expectDeniedMap = [&](UINT64 address,
			Kernel::Memory::PagePermissions permissions) -> BOOLEAN
			{
				Kernel::Memory::UserPage page;
				if (Kernel::Memory::PageAllocator::AllocateUserPage(page) != Kernel::Memory::Status::Success)
					return FALSE;
				const VOID_PTR pageAddress = page.GetAddress();
				const ProcessStatus status = ProcessManager::MapUserPage(processId, address,
					static_cast<Kernel::Memory::UserPage&&>(page), permissions, &memoryStatus);
				const ProcessStatus cleanupStatus = status == ProcessStatus::Success
					? ProcessManager::UnmapUserPage(processId, address, &memoryStatus)
					: ProcessStatus::Success;
				const BOOLEAN pageCleanupSucceeded = status == ProcessStatus::Success
					? cleanupStatus == ProcessStatus::Success
					: Kernel::Memory::PageAllocator::FreePages(pageAddress, 1) ==
					Kernel::Memory::Status::Success;
				const BOOLEAN denied = status == ProcessStatus::CapabilityDenied;
				return denied && pageCleanupSucceeded;
			};

		const BOOLEAN automaticGrantDenied = expectDeniedMap(requests[0].ResourceId,
			Kernel::Memory::PagePermissions::None);
		WriteDiagnosticResult(console, u8"requested capability is not auto-granted",
			automaticGrantDenied ? u8"PASS" : u8"FAIL");

		const SecurityStatus installStatus = policyInstalled ? SecurityStatus::Success : SecurityStatus::PolicyDenied;
		CapabilityGrantId exactGrantId = 0;
		CapabilityGrantId expiredGrantId = 0;
		SecurityStatus accessGrantStatus = SecurityStatus::NotInitialized;
		SecurityStatus scopeGrantStatus = SecurityStatus::NotInitialized;
		BOOLEAN accessAndScopeDenied = FALSE;
		if (policyInstalled)
		{
			const CapabilityRequest excessiveAccess = {
				CapabilityType::MemoryMap, requests[0].ResourceId,
				ReadAccess | static_cast<UINT32>(MemoryMapAccess::Write)
			};
			accessGrantStatus = SecurityManager::GrantCapability(processId, excessiveAccess,
				longExpiryTicks, &exactGrantId);
			scopeGrantStatus = SecurityManager::GrantCapability(processId, requests[1],
				longExpiryTicks, &exactGrantId);
			accessAndScopeDenied = accessGrantStatus == SecurityStatus::CapabilityNotRequested &&
				scopeGrantStatus == SecurityStatus::PolicyDenied;
		}
		WriteDiagnosticResult(console, u8"unrequested access and other resource scope denied",
			accessAndScopeDenied ? u8"PASS" : u8"FAIL");

		const SecurityStatus grantStatus = policyInstalled
			? SecurityManager::GrantCapability(processId, requests[0], longExpiryTicks,
				&exactGrantId)
			: installStatus;
		Kernel::Memory::UserPage writePage;
		const BOOLEAN writePageAllocated = Kernel::Memory::PageAllocator::AllocateUserPage(writePage) ==
			Kernel::Memory::Status::Success;
		const ProcessStatus writeMapStatus = writePageAllocated
			? ProcessManager::MapUserPage(processId, requests[0].ResourceId,
				static_cast<Kernel::Memory::UserPage&&>(writePage), Kernel::Memory::PagePermissions::Writable,
				&memoryStatus)
			: ProcessStatus::AddressSpaceFailure;
		if (writeMapStatus == ProcessStatus::Success)
			ProcessManager::UnmapUserPage(processId, requests[0].ResourceId, &memoryStatus);
		const BOOLEAN writeDenied = grantStatus == SecurityStatus::Success && writePageAllocated &&
			writeMapStatus == ProcessStatus::CapabilityDenied;
		const BOOLEAN writePageReleased = !writePage.IsValid() ||
			writePage.Release() == Kernel::Memory::Status::Success;
		WriteDiagnosticResult(console, u8"read-only grant rejects writable mapping",
			writeDenied && writePageReleased ? u8"PASS" : u8"FAIL");

		const BOOLEAN otherScopeDenied = grantStatus == SecurityStatus::Success &&
			expectDeniedMap(requests[1].ResourceId, Kernel::Memory::PagePermissions::None);
		WriteDiagnosticResult(console, u8"grant does not authorize another requested address",
			otherScopeDenied ? u8"PASS" : u8"FAIL");

		Kernel::Memory::UserPage otherProcessPage;
		const BOOLEAN otherProcessPageAllocated = Kernel::Memory::PageAllocator::AllocateUserPage(otherProcessPage) ==
			Kernel::Memory::Status::Success;
		const ProcessStatus otherProcessMapStatus = otherProcessPageAllocated
			? ProcessManager::MapUserPage(otherProcessId, requests[0].ResourceId,
				static_cast<Kernel::Memory::UserPage&&>(otherProcessPage), Kernel::Memory::PagePermissions::None,
				&memoryStatus)
			: ProcessStatus::AddressSpaceFailure;
		const BOOLEAN otherProcessDenied = otherProcessMapStatus == ProcessStatus::CapabilityDenied;
		const BOOLEAN otherProcessPageReleased = !otherProcessPage.IsValid() ||
			otherProcessPage.Release() == Kernel::Memory::Status::Success;
		WriteDiagnosticResult(console, u8"grant does not authorize another process",
			otherProcessDenied && otherProcessPageReleased ? u8"PASS" : u8"FAIL");

		Kernel::Memory::UserPage mappedPage;
		const BOOLEAN mappedPageAllocated = Kernel::Memory::PageAllocator::AllocateUserPage(mappedPage) ==
			Kernel::Memory::Status::Success;
		const UINT64 expectedPhysical = mappedPageAllocated ? mappedPage.GetPhysicalAddress() : 0;
		const ProcessStatus mappedStatus = grantStatus == SecurityStatus::Success && mappedPageAllocated
			? ProcessManager::MapUserPage(processId, requests[0].ResourceId,
				static_cast<Kernel::Memory::UserPage&&>(mappedPage), Kernel::Memory::PagePermissions::None,
				&memoryStatus)
			: ProcessStatus::CapabilityDenied;
		if (mappedStatus == ProcessStatus::Success && mappedPage.IsValid())
			mappedPage.Release();
		UINT64 translatedPhysical = 0;
		const ProcessStatus translatedStatus = mappedStatus == ProcessStatus::Success
			? ProcessManager::TranslateUserAddress(processId, requests[0].ResourceId,
				&translatedPhysical, &memoryStatus)
			: ProcessStatus::AddressSpaceFailure;
		const BOOLEAN mappedAndTranslated = mappedStatus == ProcessStatus::Success &&
			translatedStatus == ProcessStatus::Success && translatedPhysical == expectedPhysical;
		if (mappedPage.IsValid())
			mappedPage.Release();
		const ProcessStatus unmapStatus = mappedAndTranslated
			? ProcessManager::UnmapUserPage(processId, requests[0].ResourceId, &memoryStatus)
			: ProcessStatus::AddressSpaceFailure;
		WriteDiagnosticResult(console, u8"authorized read-only mapping and unmapping",
			mappedAndTranslated && unmapStatus == ProcessStatus::Success ? u8"PASS" : u8"FAIL");

		const BOOLEAN revoked = grantStatus == SecurityStatus::Success &&
			SecurityManager::RevokeCapability(processId, exactGrantId) == SecurityStatus::Success;
		const BOOLEAN revokedGrantDenied = revoked && expectDeniedMap(requests[0].ResourceId,
			Kernel::Memory::PagePermissions::None);
		WriteDiagnosticResult(console, u8"revocation immediately denies subsequent mapping",
			revokedGrantDenied ? u8"PASS" : u8"FAIL");

		MonotonicClockReading expiryClock{};
		const BOOLEAN expiryClockReadable = KernelClock::ReadMonotonicClock(&expiryClock) ==
			MonotonicClockStatus::Success && expiryClock.FrequencyHz != 0;
		const UINT64 expiryDurationTicks = expiryClock.FrequencyHz / 10 == 0
			? 1 : expiryClock.FrequencyHz / 10;
		const BOOLEAN expiryClockAvailable = expiryClockReadable &&
			expiryClock.Ticks <= ~static_cast<UINT64>(0) - expiryDurationTicks;
		const UINT64 shortExpiryTicks = expiryClockAvailable
			? expiryClock.Ticks + expiryDurationTicks : 0;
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
			const auto restoreInterruptStatus =
				Kernel::System::Architecture::CpuArchitecture::RestoreInterrupts(expiryInterruptState);
			if (restoreInterruptStatus != Kernel::System::Architecture::CpuArchitectureStatus::Success)
				expiryReached = FALSE;
		}
		const BOOLEAN expiredDenied = interruptsMasked && expiryReached &&
			expectDeniedMap(requests[2].ResourceId, Kernel::Memory::PagePermissions::None);
		WriteDiagnosticResult(console, u8"capability expiry remains enforced after prolonged interrupt masking",
			expiredDenied ? u8"PASS" : u8"FAIL");

		g_capabilityDiagnosticProcessId = 0;
		const BOOLEAN destroyed = ProcessManager::Destroy(processId) == ProcessStatus::Success;
		WriteDiagnosticResult(console, u8"capability diagnostic process cleanup",
			destroyed ? u8"PASS" : u8"FAIL");
		const BOOLEAN otherProcessDestroyed = ProcessManager::Destroy(otherProcessId) == ProcessStatus::Success;
		WriteDiagnosticResult(console, u8"second capability test process cleanup",
			otherProcessDestroyed ? u8"PASS" : u8"FAIL");
		g_capabilityDiagnosticsPassed = automaticGrantDenied && policyInstalled && accessAndScopeDenied && writeDenied &&
			writePageReleased && otherScopeDenied && otherProcessDenied && otherProcessPageReleased &&
			mappedAndTranslated &&
			unmapStatus == ProcessStatus::Success && revokedGrantDenied && expiredDenied && destroyed &&
			otherProcessDestroyed;
		return g_capabilityDiagnosticsPassed;
	}

	BOOLEAN RunExtendedStateDiagnostics(Kernel::System::Console& console)
	{
		const BOOLEAN abiNonvolatileStatePassed =
			RunX64NonvolatileStatePattern(&ClobberKernelExtendedStateDiagnosticCallback) == 1;
		WriteDiagnosticResult(console, u8"ordinary ABI call preserves nonvolatile registers and control state",
			abiNonvolatileStatePassed ? u8"PASS" : u8"FAIL");

		g_extendedStateInterruptCount = 0;
		const auto registrationStatus = Kernel::System::Interrupts::InterruptDispatcher::RegisterHandler(
			ExtendedStateDiagnosticVector, ExtendedStateDiagnosticHandler, nullptr);
		const BOOLEAN registered = registrationStatus == Kernel::System::Interrupts::InterruptStatus::Success;
		const UINT32 stateResult = registered ? RunKernelExtendedStateDiagnostic() : 0;
		const UINT8 featureMask = Kernel::System::Interrupts::InterruptArchitecture::GetExtendedStateFeatureMask();
		const BOOLEAN xsaveAvailable = (featureMask & static_cast<UINT8>(
			Kernel::System::Interrupts::ExtendedStateFeature::Xsave)) != 0;
		const BOOLEAN avxAvailable = (featureMask & static_cast<UINT8>(
			Kernel::System::Interrupts::ExtendedStateFeature::Avx)) != 0;
		const BOOLEAN x87StateRestored = registered && (stateResult & 1) != 0 &&
			g_extendedStateInterruptCount == 1;
		const BOOLEAN sseMxcsrStateRestored = registered && (stateResult & 2) != 0 &&
			g_extendedStateInterruptCount == 1;
		const BOOLEAN avxStateRestored = !avxAvailable || (stateResult & 4) != 0;
		const auto removalStatus = registered
			? Kernel::System::Interrupts::InterruptDispatcher::UnregisterHandler(ExtendedStateDiagnosticVector)
			: Kernel::System::Interrupts::InterruptStatus::HandlerNotRegistered;
		const BOOLEAN removed = removalStatus == Kernel::System::Interrupts::InterruptStatus::Success;
		g_extendedStateDiagnosticsPassed = abiNonvolatileStatePassed && x87StateRestored &&
			sseMxcsrStateRestored && avxStateRestored && removed;
		WriteDiagnosticResult(console, u8"x87 state survives interrupt-handler clobber",
			x87StateRestored ? u8"PASS" : u8"FAIL");
		WriteDiagnosticResult(console, u8"SSE and MXCSR state survive interrupt-handler clobber",
			sseMxcsrStateRestored ? u8"PASS" : u8"FAIL");
		WriteDiagnosticResult(console, u8"XSAVE state restoration",
			!xsaveAvailable ? u8"SKIP (FXSAVE fallback)" :
			(x87StateRestored && sseMxcsrStateRestored ? u8"PASS" : u8"FAIL"));
		WriteDiagnosticResult(console, u8"AVX YMM state survives interrupt-handler clobber",
			!avxAvailable ? u8"SKIP (CPU or bounded state unavailable)" :
			((stateResult & 4) != 0 ? u8"PASS" : u8"FAIL"));
		return g_extendedStateDiagnosticsPassed;
	}

	Kernel::System::Processes::SyscallStatus SyscallDiagnosticHandler(
		const Kernel::System::Processes::SyscallContext&, UINT64*, VOID_PTR)
	{
		return Kernel::System::Processes::SyscallStatus::Success;
	}

	void ReservedVectorDiagnosticHandler(UINTN, VOID_PTR, VOID_PTR)
	{}

	BOOLEAN RunSyscallSafetyDiagnostics(Kernel::System::Console& console)
	{
		using Kernel::System::Interrupts::InterruptDispatcher;
		using Kernel::System::Interrupts::InterruptStatus;
		using Kernel::System::Processes::SyscallAbi;
		using Kernel::System::Processes::SyscallDispatcher;
		using Kernel::System::Processes::SyscallStatus;
		const SyscallStatus entryDisabled = SyscallDispatcher::InstallAbiHandler(
			SyscallAbi::NativeMyOS, &SyscallDiagnosticHandler, nullptr);
		const SyscallStatus invalidAbi = SyscallDispatcher::InstallAbiHandler(
			static_cast<SyscallAbi>(0xFF), &SyscallDiagnosticHandler, nullptr);
		const InterruptStatus reservedRegistration = InterruptDispatcher::RegisterHandler(
			Kernel::System::Processes::SyscallInterruptVector, &ReservedVectorDiagnosticHandler, nullptr);
		const InterruptStatus reservedRemoval = InterruptDispatcher::UnregisterHandler(
			Kernel::System::Processes::SyscallInterruptVector);
		g_syscallDiagnosticsPassed = entryDisabled == SyscallStatus::EntryDisabled &&
			invalidAbi == SyscallStatus::InvalidParameters &&
			reservedRegistration == InterruptStatus::ReservedVector &&
			reservedRemoval == InterruptStatus::ReservedVector;
		WriteDiagnosticResult(console, u8"user syscall entry remains disabled and vector 0x80 is reserved",
			g_syscallDiagnosticsPassed ? u8"PASS" : u8"FAIL");
		return g_syscallDiagnosticsPassed;
	}

	BOOLEAN RunCpuContextDiagnostics(Kernel::System::Console& console)
	{
		using Kernel::System::Architecture::CpuArchitecture;
		using Kernel::System::Architecture::CpuArchitectureStatus;
		g_contextSwitchDiagnosticPhase = 0;
		g_contextSwitchDiagnosticStackValid = FALSE;
		const BOOLEAN overlappingStackRejected = CpuArchitecture::InitializeContext(&g_contextSwitchContext,
			&g_contextSwitchContext, 1024, CpuContextDiagnosticEntry, nullptr,
			&g_contextSwitchReturnContext) == CpuArchitectureStatus::InvalidParameters;
		WriteDiagnosticResult(console, u8"context initializer rejects overlapping stack",
			overlappingStackRejected ? u8"PASS" : u8"FAIL");
		const BOOLEAN initialized = CpuArchitecture::InitializeContext(&g_contextSwitchContext,
			g_contextSwitchStack, sizeof(g_contextSwitchStack), CpuContextDiagnosticEntry, nullptr,
			&g_contextSwitchReturnContext) == CpuArchitectureStatus::Success;
		WriteDiagnosticResult(console, u8"cooperative x64 context initialization",
			initialized ? u8"PASS" : u8"FAIL");
		if (!initialized)
		{
			g_contextSwitchDiagnosticsPassed = FALSE;
			return FALSE;
		}

		const BOOLEAN firstSwitchReturned = CpuArchitecture::SwitchContext(&g_contextSwitchReturnContext,
			&g_contextSwitchContext) == CpuArchitectureStatus::Success;
		const BOOLEAN yieldedOnDedicatedStack = firstSwitchReturned &&
			g_contextSwitchDiagnosticPhase == 1 && g_contextSwitchDiagnosticStackValid;
		WriteDiagnosticResult(console, u8"cooperative context enters and yields from dedicated stack",
			yieldedOnDedicatedStack ? u8"PASS" : u8"FAIL");

		const BOOLEAN resumedAndReturned = yieldedOnDedicatedStack &&
			CpuArchitecture::SwitchContext(&g_contextSwitchReturnContext, &g_contextSwitchContext) ==
			CpuArchitectureStatus::Success && g_contextSwitchDiagnosticPhase == 2;
		WriteDiagnosticResult(console, u8"cooperative context resumes and returns to caller",
			resumedAndReturned ? u8"PASS" : u8"FAIL");
		g_contextSwitchDiagnosticsPassed = overlappingStackRejected && initialized &&
			yieldedOnDedicatedStack && resumedAndReturned;
		return g_contextSwitchDiagnosticsPassed;
	}

	BOOLEAN RunIrqSpinLockDiagnostics(Kernel::System::Console& console)
	{
		using Kernel::System::Architecture::CpuArchitecture;
		using Kernel::System::Architecture::CpuArchitectureStatus;
		using Kernel::System::Architecture::CpuInterruptState;
		using Kernel::System::Interrupts::InterruptDispatcher;
		using Kernel::System::Interrupts::InterruptStatus;
		constexpr UINT32 InterruptEnableFlag = 1U << 9;
		constexpr UINTN DiagnosticVector = 0xF2;

		CpuInterruptState originalState{};
		const BOOLEAN initialStateSaved = CpuArchitecture::SaveAndDisableInterrupts(&originalState) ==
			CpuArchitectureStatus::Success;
		const BOOLEAN initialRestoreSucceeded = initialStateSaved &&
			CpuArchitecture::RestoreInterrupts(originalState) == CpuArchitectureStatus::Success;
		const BOOLEAN originallyEnabled = (originalState.Value & InterruptEnableFlag) != 0;
		const auto registrationStatus = initialRestoreSucceeded
			? InterruptDispatcher::RegisterHandler(DiagnosticVector, IrqLockDiagnosticHandler, nullptr)
			: InterruptStatus::UnsupportedArchitecture;
		BOOLEAN enabledStateRestored = FALSE;
		BOOLEAN dispatchSucceeded = FALSE;
		if (registrationStatus == InterruptStatus::Success)
		{
			BOOLEAN registrationStateEnabled = FALSE;
			enabledStateRestored = CaptureInterruptEnableState(&registrationStateEnabled) &&
				registrationStateEnabled == originallyEnabled;
			dispatchSucceeded = InterruptDispatcher::Dispatch(DiagnosticVector, nullptr) ==
				InterruptStatus::Success;
			BOOLEAN dispatchStateEnabled = FALSE;
			dispatchSucceeded = dispatchSucceeded && CaptureInterruptEnableState(&dispatchStateEnabled) &&
				dispatchStateEnabled == originallyEnabled;
		}

		CpuInterruptState outerState{};
		const BOOLEAN outerStateSaved = CpuArchitecture::SaveAndDisableInterrupts(&outerState) ==
			CpuArchitectureStatus::Success;
		BOOLEAN remainedDisabled = FALSE;
		BOOLEAN unregistered = FALSE;
		if (outerStateSaved && registrationStatus == InterruptStatus::Success)
		{
			unregistered = InterruptDispatcher::UnregisterHandler(DiagnosticVector) == InterruptStatus::Success;
			CpuInterruptState afterDisabledScope{};
			const BOOLEAN disabledStateCaptured = CpuArchitecture::SaveAndDisableInterrupts(&afterDisabledScope) ==
				CpuArchitectureStatus::Success;
			remainedDisabled = disabledStateCaptured &&
				(afterDisabledScope.Value & InterruptEnableFlag) == 0;
			if (disabledStateCaptured)
				CpuArchitecture::RestoreInterrupts(afterDisabledScope);
			CpuArchitecture::RestoreInterrupts(outerState);
		}
		else if (outerStateSaved)
		{
			CpuArchitecture::RestoreInterrupts(outerState);
		}

		if (initialStateSaved)
			CpuArchitecture::RestoreInterrupts(originalState);
		g_irqSpinLockDiagnosticsPassed = registrationStatus == InterruptStatus::Success &&
			enabledStateRestored && dispatchSucceeded && unregistered && remainedDisabled;
		WriteDiagnosticResult(console, u8"IRQ-safe handler registry preserves prior interrupt state",
			registrationStatus == InterruptStatus::Success && enabledStateRestored && dispatchSucceeded
			? u8"PASS" : u8"FAIL");
		WriteDiagnosticResult(console, u8"IRQ-safe handler registry preserves disabled interrupt state",
			unregistered && remainedDisabled ? u8"PASS" : u8"FAIL");
		return g_irqSpinLockDiagnosticsPassed;
	}

	BOOLEAN RunLocalTimerDiagnostics(Kernel::System::Console& console)
	{
		using Kernel::System::Interrupts::InterruptArchitecture;
		const auto startStatus = InterruptArchitecture::StartPeriodicLocalTimer(100);
		const BOOLEAN timerStartedHere = startStatus ==
			Kernel::System::Interrupts::InterruptArchitectureStatus::Success;
		if (!timerStartedHere && startStatus !=
			Kernel::System::Interrupts::InterruptArchitectureStatus::TimerAlreadyRunning)
		{
			WriteDiagnosticResult(console, u8"PIT-calibrated local APIC periodic timer", u8"FAIL (setup)");
			return FALSE;
		}

		UINT64 initialTicks = 0;
		UINT64 currentTicks = 0;
		BOOLEAN ticksReadable = InterruptArchitecture::ReadLocalTimerTicks(&initialTicks) ==
			Kernel::System::Interrupts::InterruptArchitectureStatus::Success;
		InterruptArchitecture::EnableInterrupts();
		for (UINTN spin = 0; ticksReadable && spin < 100000000 && currentTicks < initialTicks + 2; ++spin)
			ticksReadable = InterruptArchitecture::ReadLocalTimerTicks(&currentTicks) ==
			Kernel::System::Interrupts::InterruptArchitectureStatus::Success;

		const BOOLEAN ticksDelivered = ticksReadable && currentTicks >= initialTicks + 2;
		BOOLEAN atomicWaitPassed = FALSE;
		if (ticksDelivered)
		{
			using Kernel::System::Architecture::CpuArchitecture;
			using Kernel::System::Architecture::CpuArchitectureStatus;
			using Kernel::System::Architecture::CpuInterruptState;
			CpuInterruptState beforeWaitState{};
			const BOOLEAN beforeStateSaved = CpuArchitecture::SaveAndDisableInterrupts(&beforeWaitState) ==
				CpuArchitectureStatus::Success;
			UINT64 ticksBeforeWait = 0;
			const BOOLEAN ticksBeforeReadable = beforeStateSaved &&
				InterruptArchitecture::ReadLocalTimerTicks(&ticksBeforeWait) ==
				Kernel::System::Interrupts::InterruptArchitectureStatus::Success;
			const auto waitStatus = ticksBeforeReadable
				? CpuArchitecture::EnableInterruptsAndWait()
				: CpuArchitectureStatus::InvalidParameters;
			CpuInterruptState wakeState{};
			const BOOLEAN wakeStateSaved = waitStatus == CpuArchitectureStatus::Success &&
				CpuArchitecture::SaveAndDisableInterrupts(&wakeState) == CpuArchitectureStatus::Success;
			const BOOLEAN interruptsEnabledOnWake = wakeStateSaved && (wakeState.Value & 0x200) != 0;
			UINT64 ticksAfterWait = 0;
			const BOOLEAN ticksAfterReadable = wakeStateSaved &&
				InterruptArchitecture::ReadLocalTimerTicks(&ticksAfterWait) ==
				Kernel::System::Interrupts::InterruptArchitectureStatus::Success;
			if (wakeStateSaved)
				CpuArchitecture::RestoreInterrupts(wakeState);
			if (beforeStateSaved)
				CpuArchitecture::RestoreInterrupts(beforeWaitState);
			atomicWaitPassed = ticksBeforeReadable && waitStatus == CpuArchitectureStatus::Success &&
				wakeStateSaved && interruptsEnabledOnWake && ticksAfterReadable &&
				ticksAfterWait > ticksBeforeWait;
		}
		g_interruptWaitDiagnosticsPassed = atomicWaitPassed;
		WriteDiagnosticResult(console, u8"atomic x86/x64 enable-and-wait wakes on APIC timer",
			atomicWaitPassed ? u8"PASS" : u8"FAIL");
		const auto stopStatus = timerStartedHere
			? InterruptArchitecture::StopPeriodicLocalTimer()
			: Kernel::System::Interrupts::InterruptArchitectureStatus::Success;
		g_timerDiagnosticsPassed = ticksDelivered &&
			stopStatus == Kernel::System::Interrupts::InterruptArchitectureStatus::Success;
		WriteDiagnosticResult(console, u8"PIT-calibrated local APIC periodic timer",
			g_timerDiagnosticsPassed ? u8"PASS (two ticks)" : u8"FAIL (interrupt or shutdown)");
		return g_timerDiagnosticsPassed;
	}
#endif
}
