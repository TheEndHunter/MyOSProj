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
#include "Diagnostics/FreestandingRuntimeDiagnostics.h"
#include "Diagnostics/StorageDiagnostics.h"
#include "Diagnostics/FilesystemDiagnostics.h"
#include "Diagnostics/ExtendedStateDiagnostics.h"
#include "Diagnostics/X64CpuDiagnostics.h"
#include "Diagnostics/ExceptionDispatchDiagnostics.h"
#include "Diagnostics/SerialReceiveDiagnostics.h"
#include "Diagnostics/X64SyscallDiagnostics.h"
#include "Diagnostics/X64CpuContextDiagnostics.h"
#include "Diagnostics/X64IrqSpinLockDiagnostics.h"
#include "Diagnostics/X64LocalTimerDiagnostics.h"
#if defined(_DEBUG)
static BOOLEAN g_freestandingRuntimeDiagnosticsPassed = FALSE;
static BOOLEAN g_timedWaitDiagnosticsPassed = FALSE;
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


	void WriteDiagnosticHex64(Kernel::System::Console& console, UINT64 value)
	{
		static constexpr CHAR8 digits[] = u8"0123456789ABCDEF";
		WriteDiagnosticText(console, u8"0x");
		for (INT32 shift = 60; shift >= 0; shift -= 4)
			WriteDiagnosticText(console, &digits[(value >> shift) & 0xF], 1);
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



#endif //_DEBUG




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
		g_freestandingRuntimeDiagnosticsPassed =
			Kernel::System::Diagnostics::RunFreestandingRuntimeDiagnostics(console);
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
		g_extendedStateDiagnosticsPassed =
			Kernel::System::Diagnostics::RunInterruptExtendedStateDiagnostics(console);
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
			arm64VmmDiagnosticsPassed =
				Kernel::System::KTest::RunArm64VirtualMemoryDiagnostics(console);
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
			g_cpuTopologyDiagnosticsPassed = Kernel::System::Diagnostics::RunX64CpuDiagnostics(
				console, bootInformation, cpuManagerStatus, perCpuGdtStatesReady);
#endif
			constexpr CHAR8 virtualMemoryReady[] = u8"\r\nx64 kernel page-table root active; user address spaces are available to kernel callers.\r\n";
			console.Write(virtualMemoryReady, sizeof(virtualMemoryReady) - 1);
#if defined(_DEBUG)
			g_addressSpaceDiagnosticsPassed = Kernel::System::KTest::RunAddressSpaceDiagnostics(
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
				g_capabilityDiagnosticsPassed = Kernel::System::KTest::RunCapabilityDiagnostics(
					console, diagnosticUserAddressBase);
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
			const BOOLEAN partitionPassed = Kernel::System::Diagnostics::RunPartitionDiagnostics(console);
			const BOOLEAN fat12Passed = Kernel::System::Diagnostics::RunFat12Diagnostics(console);
			const BOOLEAN extPassed = Kernel::System::Diagnostics::RunExtDiagnostics(console);
			const BOOLEAN exFatPassed = Kernel::System::Diagnostics::RunExFatDiagnostics(console);
			const BOOLEAN arm64ContextPassed =
				Kernel::System::KTest::RunArm64ContextSwitchDiagnostics(console);
			const BOOLEAN arm64ThreadPassed =
				Kernel::System::KTest::RunArm64CooperativeThreadDiagnostics(console);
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
			const BOOLEAN arm64TimerPreemptionPassed =
				Kernel::System::KTest::RunArm64TimerPreemptionDiagnostics(
					console, g_arm64TimerInterruptDiagnosticPassed);
			g_timedWaitDiagnosticsPassed = Kernel::System::KTest::RunTimedWaitDiagnostics(console);
			const BOOLEAN arm64ExecutionContextPassed =
				Kernel::System::Processes::ThreadManager::VerifyExecutionContextForTesting();
			WriteDiagnosticResult(console, u8"execution-context classification and dispatch restrictions",
				arm64ExecutionContextPassed ? u8"PASS" : u8"FAIL");
			const BOOLEAN arm64ExceptionDispatchPassed =
				Kernel::System::Diagnostics::RunExceptionDispatchDiagnostics(console);
			const BOOLEAN arm64SerialReceiveDiagnosticsPassed =
				Kernel::System::Diagnostics::RunSerialReceiveDiagnostics(console, serialInitializationStatus);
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
		g_partitionDiagnosticsPassed = Kernel::System::Diagnostics::RunPartitionDiagnostics(console);
		g_fat12DiagnosticsPassed = Kernel::System::Diagnostics::RunFat12Diagnostics(console);
		g_extDiagnosticsPassed = Kernel::System::Diagnostics::RunExtDiagnostics(console);
		g_exFatDiagnosticsPassed = Kernel::System::Diagnostics::RunExFatDiagnostics(console);
		g_vfsDiagnosticsPassed = Kernel::System::Diagnostics::RunVfsDiagnostics(
			console, g_mountedVolumeIndices, g_mountedVolumeCount);
		WriteDiagnosticResult(console, u8"VFS diagnostics",
			g_vfsDiagnosticsPassed ? u8"PASS" : u8"FAIL");
		g_timerDiagnosticsPassed = Kernel::System::Diagnostics::RunX64LocalTimerDiagnostics(
			console, &g_interruptWaitDiagnosticsPassed);
		WriteDiagnosticResult(console, u8"local timer diagnostics",
			g_timerDiagnosticsPassed ? u8"PASS" : u8"FAIL");
		g_contextSwitchDiagnosticsPassed = Kernel::System::Diagnostics::RunX64CpuContextDiagnostics(console);
		WriteDiagnosticResult(console, u8"CPU context diagnostics",
			g_contextSwitchDiagnosticsPassed ? u8"PASS" : u8"FAIL");
		g_irqSpinLockDiagnosticsPassed = Kernel::System::Diagnostics::RunX64IrqSpinLockDiagnostics(console);
		WriteDiagnosticResult(console, u8"IRQ spin-lock diagnostics",
			g_irqSpinLockDiagnosticsPassed ? u8"PASS" : u8"FAIL");
		BOOLEAN threadExtendedStatePassed = FALSE;
		g_threadManagerDiagnosticsPassed = Kernel::System::KTest::RunThreadManagerDiagnostics(
			console, threadExtendedStatePassed);
		g_extendedStateDiagnosticsPassed = g_extendedStateDiagnosticsPassed && threadExtendedStatePassed;
		g_timedWaitDiagnosticsPassed = Kernel::System::KTest::RunTimedWaitDiagnostics(console);
		g_asyncPreemptionDiagnosticsPassed = Kernel::System::KTest::RunAsyncPreemptionDiagnostics(console);
		g_syscallDiagnosticsPassed =
			Kernel::System::Diagnostics::RunSyscallSafetyDiagnostics(console);
		WriteDiagnosticResult(console, u8"syscall safety diagnostics",
			g_syscallDiagnosticsPassed ? u8"PASS" : u8"FAIL");
		g_exceptionDispatchDiagnosticsPassed =
			Kernel::System::Diagnostics::RunExceptionDispatchDiagnostics(console);
		const BOOLEAN serialReceiveDiagnosticsPassed =
			Kernel::System::Diagnostics::RunSerialReceiveDiagnostics(console, serialInitializationStatus);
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

}
