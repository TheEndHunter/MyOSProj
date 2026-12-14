#include "GuardedEntryStacks.h"

#if defined(KERNEL_ARCH_X64)
#include <System/Architecture/CpuArchitecture.h>
#include <System/Memory/VirtualMemoryManager.h>
#include <System/MemoryManagement/GDT/GDT.h>

namespace
{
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

	Kernel::Memory::KernelStack** GetGuardedEntryStacks()
	{
		static Kernel::Memory::KernelStack* stacks[Kernel::Startup::X64GuardedEntryStackCount] =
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
		const Kernel::Startup::X64BootstrapDescriptorStackTops stackTops =
			Kernel::Startup::GetX64BootstrapDescriptorStackTops();
		BOOLEAN restored = Kernel::System::MemoryManagement::GDT::SetKernelStack(
			stackTops.KernelStackTop) == GDTStatus::Success;
		restored = Kernel::System::MemoryManagement::GDT::SetInterruptStack(1,
			stackTops.DoubleFaultStackTop) == GDTStatus::Success && restored;
		restored = Kernel::System::MemoryManagement::GDT::SetInterruptStack(2,
			stackTops.NmiStackTop) == GDTStatus::Success && restored;
		restored = Kernel::System::MemoryManagement::GDT::SetInterruptStack(3,
			stackTops.MachineCheckStackTop) == GDTStatus::Success && restored;
		restored = Kernel::System::MemoryManagement::GDT::SetInterruptStack(4,
			stackTops.PageFaultStackTop) == GDTStatus::Success && restored;
		return restored;
	}
}

namespace Kernel::Startup
{
	X64BootstrapDescriptorStackTops GetX64BootstrapDescriptorStackTops()
	{
		return
		{
			reinterpret_cast<UINTN>(g_ringTransitionStack + sizeof(g_ringTransitionStack)),
			reinterpret_cast<UINTN>(g_doubleFaultStack + sizeof(g_doubleFaultStack)),
			reinterpret_cast<UINTN>(g_nmiStack + sizeof(g_nmiStack)),
			reinterpret_cast<UINTN>(g_machineCheckStack + sizeof(g_machineCheckStack)),
			reinterpret_cast<UINTN>(g_pageFaultStack + sizeof(g_pageFaultStack))
		};
	}

	X64GuardedEntryStackStatus InitializeX64GuardedEntryStacks()
	{
		if (g_guardedEntryStacksConfigured)
			return X64GuardedEntryStackStatus::Success;

		Kernel::Memory::KernelStack** stacks = GetGuardedEntryStacks();
		UINTN allocatedCount = 0;
		for (; allocatedCount < X64GuardedEntryStackCount; ++allocatedCount)
		{
			if (stacks[allocatedCount]->Allocate(GuardedEntryStackSize, 16) !=
				Kernel::Memory::KernelStackStatus::Success)
				return ReleaseGuardedEntryStacks(allocatedCount +
					(stacks[allocatedCount]->HasResources() ? 1 : 0))
				? X64GuardedEntryStackStatus::StackAllocationFailure
				: X64GuardedEntryStackStatus::CleanupFailure;
		}

		for (UINTN stackIndex = 0; stackIndex < X64GuardedEntryStackCount; ++stackIndex)
		{
			if (stacks[stackIndex]->RetainForExecutionContext() != Kernel::Memory::KernelStackStatus::Success)
				return ReleaseGuardedEntryStacks(allocatedCount)
				? X64GuardedEntryStackStatus::ContextReferenceFailure
				: X64GuardedEntryStackStatus::CleanupFailure;
		}

		Kernel::System::Architecture::CpuInterruptState savedInterruptState{};
		if (Kernel::System::Architecture::CpuArchitecture::SaveAndDisableInterrupts(&savedInterruptState) !=
			Kernel::System::Architecture::CpuArchitectureStatus::Success)
			return ReleaseGuardedEntryStacks(allocatedCount)
			? X64GuardedEntryStackStatus::InterruptStateFailure
			: X64GuardedEntryStackStatus::CleanupFailure;

		using Kernel::System::MemoryManagement::GDT::GDTStatus;
		BOOLEAN descriptorsConfigured = Kernel::System::MemoryManagement::GDT::SetKernelStack(
			static_cast<UINTN>(stacks[0]->GetTopAddress())) == GDTStatus::Success;
		for (UINTN stackIndex = 1; stackIndex < X64GuardedEntryStackCount; ++stackIndex)
			descriptorsConfigured = Kernel::System::MemoryManagement::GDT::SetInterruptStack(
				static_cast<UINT8>(stackIndex), static_cast<UINTN>(stacks[stackIndex]->GetTopAddress())) ==
			GDTStatus::Success && descriptorsConfigured;

		const BOOLEAN descriptorsRestored = descriptorsConfigured || RestoreBootstrapEntryStacks();
		const BOOLEAN interruptsRestored = Kernel::System::Architecture::CpuArchitecture::RestoreInterrupts(
			savedInterruptState) == Kernel::System::Architecture::CpuArchitectureStatus::Success;
		if (!descriptorsConfigured || !interruptsRestored)
		{
			if (!descriptorsRestored || !interruptsRestored)
				return X64GuardedEntryStackStatus::DescriptorConfigurationFailure;
			return ReleaseGuardedEntryStacks(allocatedCount)
				? X64GuardedEntryStackStatus::DescriptorConfigurationFailure
				: X64GuardedEntryStackStatus::CleanupFailure;
		}

		g_guardedEntryStacksConfigured = TRUE;
		return X64GuardedEntryStackStatus::Success;
	}

#if defined(_DEBUG)
	X64GuardedEntryStackDiagnosticsView GetX64GuardedEntryStackDiagnosticsView()
	{
		X64GuardedEntryStackDiagnosticsView view{};
		const X64BootstrapDescriptorStackTops bootstrapStackTops = GetX64BootstrapDescriptorStackTops();
		view.BootstrapStackTops[0] = bootstrapStackTops.KernelStackTop;
		view.BootstrapStackTops[1] = bootstrapStackTops.DoubleFaultStackTop;
		view.BootstrapStackTops[2] = bootstrapStackTops.NmiStackTop;
		view.BootstrapStackTops[3] = bootstrapStackTops.MachineCheckStackTop;
		view.BootstrapStackTops[4] = bootstrapStackTops.PageFaultStackTop;

		Kernel::Memory::KernelStack** stacks = GetGuardedEntryStacks();
		for (UINTN stackIndex = 0; stackIndex < X64GuardedEntryStackCount; ++stackIndex)
			view.Stacks[stackIndex] = stacks[stackIndex];
		view.StackCount = X64GuardedEntryStackCount;
		view.StackSize = GuardedEntryStackSize;
		view.Configured = &g_guardedEntryStacksConfigured;
		return view;
	}
#endif
}
#endif