// Kernel.cpp : This file contains the 'KrnlMain' function. Program execution begins and ends there.

#include "TypeDefs.h"
#include "Kernel.h"

#include "Startup\ConsoleInitialization.h"
#include "Startup\EarlyBootServices.h"
#include "Startup\GuardedEntryStacks.h"
#include "Startup\InterruptTimeInitialization.h"
#include "Startup\MemoryInitialization.h"
#include "Startup\PersistentKernelExecution.h"
#include "Startup\ProcessorInitialization.h"
#include "Startup\StorageInitialization.h"

#include "KTest/KTest.h"
#include<CRT/CRT_Stubs.h>

#include <System/Boot/BootInformation.h>
#include <System/Interrupts/InterruptDispatcher.h>
#include <System/Interrupts/InterruptArchitecture.h>
#include <System/Interrupts/ExceptionDispatcher.h>
#include <System/KernelConsole.h>
#include <System/IO/KernelSerial.h>
#include <System/MemoryManagement/Allocator.h>
#include <System/MemoryManagement/MemFuncs.h>
#include <System/Memory/VirtualMemoryManager.h>
#include <System/Memory/VirtualMemoryManagerARM64.h>
#include <System/MemoryManagement/GDT/GDT.h>
#include <System/Processes/ProcessManager.h>
#include <System/Processes/ThreadManager.h>
#include <System/Processes/SyscallDispatcher.h>
#include <System/Processes/SecurityManager.h>
#include <System/Architecture/CpuArchitecture.h>
#include <System/Architecture/CpuManager.h>
#include <System/Synchronization/KernelWorkQueue.h>
#include <System/Synchronization/Preemption.h>
#include <System/Time/KernelClock.h>

#include "Diagnostics/FreestandingRuntimeDiagnostics.h"
#include "Diagnostics/StorageDiagnostics.h"
#include "Diagnostics/FilesystemDiagnostics.h"
#include "Diagnostics/ExtendedStateDiagnostics.h"
#include "Diagnostics/X64CpuDiagnostics.h"
#include "Diagnostics/ExceptionDispatchDiagnostics.h"
#include "Diagnostics/SerialReceiveDiagnostics.h"
#include "Diagnostics/X64SyscallDiagnostics.h"
#include "Diagnostics/X64CpuContextDiagnostics.h"
#include "Diagnostics/InterruptRegistryDiagnostics.h"
#include "Diagnostics/X64LocalTimerDiagnostics.h"
#include "Diagnostics/TimedWaitDiagnostics.h"
#include "Diagnostics/ThreadManagerDiagnostics.h"
#include "Diagnostics/ARM64VirtualMemoryDiagnostics.h"
#include "Diagnostics/ARM64ContextDiagnostics.h"
#include "Diagnostics/ARM64ThreadDiagnostics.h"
#include "Diagnostics/ARM64PreemptionDiagnostics.h"
#include "Diagnostics/X64PreemptionDiagnostics.h"
#include "Diagnostics/X64AddressSpaceDiagnostics.h"
#include "Diagnostics/X64GuardedEntryStackDiagnostics.h"
#include "Diagnostics/X64CapabilityDiagnostics.h"

#if defined(_DEBUG)
static BOOLEAN g_freestandingRuntimeDiagnosticsPassed = FALSE;
static BOOLEAN g_timedWaitDiagnosticsPassed = FALSE;
static BOOLEAN g_capabilityDiagnosticsPassed = FALSE;
static BOOLEAN g_kernelClockDiagnosticsPassed = FALSE;
static BOOLEAN g_threadManagerDiagnosticsPassed = FALSE;
static BOOLEAN g_vfsDiagnosticsPassed = FALSE;
static BOOLEAN g_exceptionDispatchDiagnosticsPassed = FALSE;
static BOOLEAN g_serialReceiveDiagnosticsPassed = FALSE;
static BOOLEAN g_executionContextDiagnosticsPassed = FALSE;
static BOOLEAN g_interruptRegistryDiagnosticsPassed = FALSE;
static BOOLEAN g_f01StorageDiagnosticsPassed = FALSE;
static BOOLEAN g_monitorContextDiagnosticsPassed = FALSE;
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
#if defined(KERNEL_ARCH_X64) && defined(_DEBUG)
	BOOLEAN TryInitializeGuardedEntryStacksWithAllocationFailure()
	{
		const Kernel::Startup::X64GuardedEntryStackStatus initializationStatus =
			Kernel::Startup::InitializeX64GuardedEntryStacks();
		return initializationStatus == Kernel::Startup::X64GuardedEntryStackStatus::StackAllocationFailure;
	}
#endif

#if defined(_DEBUG) && (defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64))
	void WriteDiagnosticResult(Kernel::System::Console& console, const CHAR8* name, const CHAR8* result);
#endif

	void WriteDecimal(Kernel::System::Console& console, UINTN value);

#if defined(KERNEL_ARCH_X64) && defined(_DEBUG)
	BOOLEAN g_extendedStateDiagnosticsPassed = FALSE;
	BOOLEAN g_addressSpaceDiagnosticsPassed = FALSE;
	BOOLEAN g_asyncPreemptionDiagnosticsPassed = FALSE;
	BOOLEAN g_timerDiagnosticsPassed = FALSE;
	BOOLEAN g_interruptWaitDiagnosticsPassed = FALSE;
	BOOLEAN g_contextSwitchDiagnosticsPassed = FALSE;
	BOOLEAN g_syscallDiagnosticsPassed = FALSE;
	BOOLEAN g_cpuTopologyDiagnosticsPassed = FALSE;
	BOOLEAN g_guardedEntryStackDiagnosticsPassed = FALSE;
#endif

#if defined(_DEBUG)
	BOOLEAN g_partitionDiagnosticsPassed = FALSE;
	BOOLEAN g_fat12DiagnosticsPassed = FALSE;
	BOOLEAN g_extDiagnosticsPassed = FALSE;
	BOOLEAN g_exFatDiagnosticsPassed = FALSE;
#endif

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

#if defined(_DEBUG)
	void WriteDiagnosticResult(Kernel::System::Console& console, const CHAR8* name, const CHAR8* result)
	{
		Kernel::System::KTest::WriteResult(console, name, result);
	}

#endif //_DEBUG




}
namespace kernel
{
	static void WriteEarlyDiagnosticResult(const CHAR8* name, const CHAR8* result)
	{
		Kernel::System::KTest::WriteEarlyResult(name, result);
	}

	void CDECL KrnlMain(const Kernel::System::Boot::BootInformation* bootInformation)
	{
#if defined(_DEBUG)
		alignas(16) MyOS::BootProtocol::BootInformation testInformation{};
		alignas(16) MyOS::BootProtocol::MemoryRegion testRegions[2]{};
		alignas(16) MyOS::BootProtocol::ReservedRange testRanges[2]{};
		testRegions[0].BaseAddress = 0x1000;
		testRegions[0].PageCount = 2;
		testRegions[0].Type = MyOS::BootProtocol::MemoryRegionType::Usable;
		testRegions[1].BaseAddress = 0x4000;
		testRegions[1].PageCount = 1;
		testRegions[1].Type = MyOS::BootProtocol::MemoryRegionType::Usable;
		testRanges[0].BaseAddress = 0x6000;
		testRanges[0].Size = 0x1000;
		testRanges[0].Type = MyOS::BootProtocol::ReservedRangeType::Other;
		testRanges[0].Flags = MyOS::BootProtocol::ReservedRangeFlags::None;
		testRanges[1].BaseAddress = 0x6800;
		testRanges[1].Size = 0x1000;
		testRanges[1].Type = MyOS::BootProtocol::ReservedRangeType::Other;
		testRanges[1].Flags = MyOS::BootProtocol::ReservedRangeFlags::None;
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
		Kernel::Startup::WriteEarlyText(testPrefix);
		const BOOLEAN overlappingReservationsAccepted = MyOS::BootProtocol::IsValidBootInformation(&testInformation);
		const UINT64 firstRegionBaseAddress = testRegions[0].BaseAddress;
		const UINT64 firstRegionPageCount = testRegions[0].PageCount;
		const UINT64 firstRegionVirtualAddress = testRegions[0].VirtualAddress;
		const UINT64 firstRegionAttributes = testRegions[0].Attributes;
		const MyOS::BootProtocol::MemoryRegionType firstRegionType = testRegions[0].Type;
		const UINT32 firstRegionFirmwareType = testRegions[0].FirmwareType;
		testRegions[0].BaseAddress = testRegions[1].BaseAddress;
		testRegions[0].PageCount = testRegions[1].PageCount;
		testRegions[0].VirtualAddress = testRegions[1].VirtualAddress;
		testRegions[0].Attributes = testRegions[1].Attributes;
		testRegions[0].Type = testRegions[1].Type;
		testRegions[0].FirmwareType = testRegions[1].FirmwareType;
		testRegions[1].BaseAddress = firstRegionBaseAddress;
		testRegions[1].PageCount = firstRegionPageCount;
		testRegions[1].VirtualAddress = firstRegionVirtualAddress;
		testRegions[1].Attributes = firstRegionAttributes;
		testRegions[1].Type = firstRegionType;
		testRegions[1].FirmwareType = firstRegionFirmwareType;
		const BOOLEAN unsortedMemoryRegionsAccepted = MyOS::BootProtocol::IsValidBootInformation(&testInformation);
		testRegions[0].BaseAddress = firstRegionBaseAddress;
		testRegions[0].PageCount = firstRegionPageCount;
		testRegions[0].VirtualAddress = firstRegionVirtualAddress;
		testRegions[0].Attributes = firstRegionAttributes;
		testRegions[0].Type = firstRegionType;
		testRegions[0].FirmwareType = firstRegionFirmwareType;
		testRegions[1].BaseAddress = 0x4000;
		testRegions[1].PageCount = 1;
		testRegions[1].VirtualAddress = 0;
		testRegions[1].Attributes = 0;
		testRegions[1].Type = MyOS::BootProtocol::MemoryRegionType::Usable;
		testRegions[1].FirmwareType = 0;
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
			Kernel::Startup::WriteEarlyText(u8"[EARLY] Kernel entry after ExitBootServices.\r\n");
#endif
#if defined(_DEBUG)
		Kernel::Startup::WriteEarlyText(bootInformationValidationTestsPassed
			? u8"[KTEST] boot handoff validation: PASS\r\n"
			: u8"[KTEST] boot handoff validation: FAIL\r\n");
#else
		Kernel::Startup::WriteEarlyText(u8"[KINFO] boot handoff validation: PASS\r\n");
#endif
#if defined(KERNEL_ARCH_X64)
		if (Kernel::Startup::InitializeX64BootstrapCpuLocal() !=
			Kernel::System::Architecture::CpuArchitectureStatus::Success)
			return;
#endif

		const Kernel::System::MemoryManagement::AllocatorStatus allocatorStatus =
			Kernel::Startup::InitializePhysicalAllocator(bootInformation);
		if (allocatorStatus != Kernel::System::MemoryManagement::AllocatorStatus::Success)
		{
			Kernel::Startup::WriteEarlyText(u8"[EARLY] physical memory initialization failed (status ");
			Kernel::Startup::WriteEarlyDecimal(static_cast<UINTN>(allocatorStatus));
			Kernel::Startup::WriteEarlyText(u8").\r\n");
			return;
		}
		Kernel::Startup::WriteEarlyText(u8"[EARLY] physical memory initialization: PASS\r\n");

		Kernel::Startup::WriteEarlyText(u8"[EARLY] C runtime initialization starting.\r\n");
		const int crtInitializationStatus = CRT_Initialize();
		if (crtInitializationStatus != 0)
		{
#if defined(KERNEL_ARCH_X64)
			Kernel::System::KernelSerial::Initialize(bootInformation);
#endif
			Kernel::Startup::WriteEarlyText(u8"[EARLY] C runtime initialization failed (status ");
			Kernel::Startup::WriteEarlyDecimal(static_cast<UINTN>(crtInitializationStatus));
			Kernel::Startup::WriteEarlyText(u8").\r\n");
			return;
		}

#if defined(KERNEL_ARCH_X64)
		const Kernel::Startup::X64BootstrapDescriptorStackTops bootstrapDescriptorStackTops =
			Kernel::Startup::GetX64BootstrapDescriptorStackTops();
		if (Kernel::Startup::InitializeX64BootstrapDescriptors(bootstrapDescriptorStackTops) !=
			Kernel::System::MemoryManagement::GDT::GDTStatus::Success)
			return;
#endif

		const Kernel::System::Interrupts::InterruptStatus interruptDispatcherStatus =
			Kernel::Startup::InitializeCommonInterruptDispatcher();
		if (interruptDispatcherStatus != Kernel::System::Interrupts::InterruptStatus::Success)
		{
			Kernel::Startup::WriteEarlyText(u8"[EARLY] interrupt dispatcher initialization failed.\r\n");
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
			Kernel::Startup::InitializeInterruptArchitecture(bootInformation);
		if (interruptArchitectureStatus != Kernel::System::Interrupts::InterruptArchitectureStatus::Success)
		{
			Kernel::Startup::WriteEarlyText(u8"[EARLY] x64 interrupt architecture initialization failed.\r\n");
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

		Kernel::System::Console console;
		const Kernel::Startup::GraphicsConsoleInitializationResult graphicsConsoleInitialization =
			Kernel::Startup::InitializeGraphicsAndConsole(bootInformation, console);
		const BOOLEAN consoleAvailable = graphicsConsoleInitialization.ConsoleAvailable;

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
		Kernel::System::KTest::WriteDiagnosticText(console, u8"[KTEST] x64 kernel diagnostics begin\r\n");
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
#endif
#if defined(_DEBUG) && (defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64))
		UINT64 diagnosticUserAddressBase = 0;
#endif
#if defined(KERNEL_ARCH_ARM64) && defined(_DEBUG)
		BOOLEAN arm64VmmDiagnosticsPassed = FALSE;
#endif
#if defined(KERNEL_ARCH_ARM64)
		Kernel::Startup::WriteEarlyText(u8"[EARLY] ARM64 virtual-memory initialization starting.\r\n");
#endif
		const Kernel::Memory::VirtualMemoryStatus virtualMemoryStatus =
			Kernel::Startup::InitializeVirtualMemory(bootInformation);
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
			else if (virtualMemoryStatus == Kernel::Memory::VirtualMemoryStatus::UnsupportedHardware)
			{
				const UINT64 currentEl = VmmArm64ReadCurrentEl();
				const UINTN currentElLevel = static_cast<UINTN>((currentEl >> 2) & 0x3u);
				console.Write(u8"ARM64 VMM hardware state: EL=");
				WriteDecimal(console, currentElLevel);
				if (currentElLevel == 1 || currentElLevel == 2)
				{
					const UINT64 sctlr = VmmArm64ReadSctlr();
					const UINT64 tcr = VmmArm64ReadTcr();
					const UINT64 mair = VmmArm64ReadMair();
					UINTN normalMemoryAttributeIndex = 8;
					for (UINTN index = 0; index < 8; ++index)
					{
						if (((mair >> (index * 8)) & 0xFFu) == 0xFFu)
						{
							normalMemoryAttributeIndex = index;
							break;
						}
					}

					console.Write(u8" SCTLR.M=");
					WriteDecimal(console, sctlr & 0x1u);
					console.Write(u8" TCR.IPS=");
					WriteDecimal(console, (tcr >> 32) & 0x7u);
					console.Write(u8" MAIR.normal-index=");
					WriteDecimal(console, normalMemoryAttributeIndex);
				}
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
#if defined(_DEBUG)
			const UINT64 currentEl = VmmArm64ReadCurrentEl();
			const UINT64 sctlr = VmmArm64ReadSctlr();
			const UINT64 tcr = VmmArm64ReadTcr();
			const UINT64 mair = VmmArm64ReadMair();
			UINTN normalMemoryAttributeIndex = 8;
			for (UINTN index = 0; index < 8; ++index)
			{
				if (((mair >> (index * 8)) & 0xFFu) == 0xFFu)
				{
					normalMemoryAttributeIndex = index;
					break;
				}
			}
			console.Write(u8"[ARM64 VMM] active state: EL=");
			WriteDecimal(console, static_cast<UINTN>((currentEl >> 2) & 0x3u));
			console.Write(u8" SCTLR.M=");
			WriteDecimal(console, sctlr & 0x1u);
			console.Write(u8" TCR.T0SZ=");
			WriteDecimal(console, tcr & 0x3Fu);
			console.Write(u8" TG0=");
			WriteDecimal(console, (tcr >> 14) & 0x3u);
			console.Write(u8" IPS=");
			WriteDecimal(console, (tcr >> 32) & 0x7u);
			console.Write(u8" MAIR.normal-index=");
			WriteDecimal(console, normalMemoryAttributeIndex);
			console.Write(u8"\r\n");
#endif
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
				Kernel::System::Diagnostics::RunArm64VirtualMemoryDiagnostics(
					console, &diagnosticUserAddressBase);
#endif
		}
#endif
#if defined(KERNEL_ARCH_X64)
		if (virtualMemoryStatus == Kernel::Memory::VirtualMemoryStatus::Success)
		{
#if defined(_DEBUG)
			const Kernel::Startup::X64GuardedEntryStackDiagnosticsView stackDiagnostics =
				Kernel::Startup::GetX64GuardedEntryStackDiagnosticsView();
			const Kernel::System::Diagnostics::GuardedEntryStackRollbackDiagnosticInputs rollbackInputs
			{
				stackDiagnostics.BootstrapStackTops,
				stackDiagnostics.Stacks,
				stackDiagnostics.StackCount,
				stackDiagnostics.Configured,
				&TryInitializeGuardedEntryStacksWithAllocationFailure
			};
			const BOOLEAN guardedEntryStackRollbackPassed =
				Kernel::System::Diagnostics::RunGuardedEntryStackAllocationRollbackDiagnostics(rollbackInputs);
			WriteDiagnosticResult(console, u8"guarded RSP0/IST allocation rollback preserves bootstrap TSS",
				guardedEntryStackRollbackPassed ? u8"PASS" : u8"FAIL");
#endif
			const Kernel::Startup::X64GuardedEntryStackStatus guardedEntryStackStatus =
				Kernel::Startup::InitializeX64GuardedEntryStacks();
#if defined(_DEBUG)
			g_guardedEntryStackDiagnosticsPassed = guardedEntryStackStatus ==
				Kernel::Startup::X64GuardedEntryStackStatus::Success &&
				guardedEntryStackRollbackPassed &&
				Kernel::System::Diagnostics::VerifyGuardedEntryStackConfigurationDiagnostics(
					stackDiagnostics.Stacks, stackDiagnostics.StackCount, stackDiagnostics.StackSize,
					*stackDiagnostics.Configured);
			WriteDiagnosticResult(console, u8"guarded RSP0 and IST exception stacks",
				g_guardedEntryStackDiagnosticsPassed ? u8"PASS" : u8"FAIL");
#endif
			if (guardedEntryStackStatus != Kernel::Startup::X64GuardedEntryStackStatus::Success)
			{
				constexpr CHAR8 guardedStackFailure[] = u8"Guarded RSP0/IST stack initialization failed (status ";
				console.Write(guardedStackFailure, sizeof(guardedStackFailure) - 1);
				WriteDecimal(console, static_cast<UINTN>(guardedEntryStackStatus));
				console.Write(u8"). Kernel startup stopped.\r\n", sizeof(u8"). Kernel startup stopped.\r\n") - 1);
				return;
			}

			const auto processorInitialization =
				Kernel::Startup::InitializeX64ProcessorInventoryAndDescriptors(bootInformation);
			const auto cpuManagerStatus = processorInitialization.Status;
			const BOOLEAN perCpuGdtStatesReady = processorInitialization.PerCpuGdtStatesReady;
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
			g_addressSpaceDiagnosticsPassed = Kernel::System::Diagnostics::RunAddressSpaceDiagnostics(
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
	#if defined(KERNEL_ARCH_X64)
			const auto ioApicRoutingStatus =
				Kernel::System::Interrupts::InterruptArchitecture::InitializeX64IoApicRouting(
					bootInformation);
			if (ioApicRoutingStatus !=
				Kernel::System::Interrupts::InterruptArchitectureStatus::Success)
			{
				console.Write(u8"[KINFO] x64 IOAPIC routing unavailable (status ");
				WriteDecimal(console, static_cast<UINTN>(ioApicRoutingStatus));
				console.Write(u8").\r\n");
			}
	#endif
			const auto kernelClockStatus = Kernel::Startup::InitializeKernelClock(bootInformation);
#if defined(KERNEL_ARCH_X64)
			const auto timerStatus = Kernel::Startup::StartPeriodicLocalTimer(100);
			const BOOLEAN timerReady = timerStatus ==
				Kernel::System::Interrupts::InterruptArchitectureStatus::Success || timerStatus ==
				Kernel::System::Interrupts::InterruptArchitectureStatus::TimerAlreadyRunning;
			if (timerReady)
				Kernel::System::Interrupts::InterruptArchitecture::EnableInterrupts();
#endif
#if defined(KERNEL_ARCH_ARM64)
			g_arm64InterruptBackendStatus =
				Kernel::Startup::InitializeInterruptArchitecture(bootInformation);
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
#if defined(_DEBUG)
			g_kernelClockDiagnosticsPassed =
				kernelClockStatus == Kernel::System::Time::MonotonicClockStatus::Success;
			WriteDiagnosticResult(console, u8"kernel monotonic clock initialization",
				g_kernelClockDiagnosticsPassed ? u8"PASS" : u8"FAIL");
#if defined(KERNEL_ARCH_X64)
			UINT64 diagnosticCounterTicks = 0;
			UINT64 diagnosticCounterFrequency = 0;
			const auto diagnosticCounterStatus = Kernel::System::Architecture::CpuArchitecture::ReadMonotonicCounter(
				&diagnosticCounterTicks, &diagnosticCounterFrequency);
			WriteDiagnosticResult(console, u8"invariant TSC frequency validated",
				diagnosticCounterStatus == Kernel::System::Architecture::CpuArchitectureStatus::Success
				? u8"PASS" : g_kernelClockDiagnosticsPassed ? u8"SKIP (reliable HPET source)" : u8"FAIL");
#endif
#endif
		}
#if defined(_DEBUG)
		else
		{
			g_kernelClockDiagnosticsPassed = FALSE;
			WriteDiagnosticResult(console, u8"kernel monotonic clock initialization", u8"FAIL (virtual memory unavailable)");
		}
#endif
		if (virtualMemoryStatus == Kernel::Memory::VirtualMemoryStatus::Success &&
			Kernel::Startup::InitializeProcessManager() !=
			Kernel::System::Processes::ProcessStatus::Success)
		{
			constexpr CHAR8 processManagerFailure[] = u8"\r\nProcess manager initialization failed.\r\n";
			console.Write(processManagerFailure, sizeof(processManagerFailure) - 1);
			return;
		}
		if (virtualMemoryStatus == Kernel::Memory::VirtualMemoryStatus::Success &&
			Kernel::Startup::InitializeThreadManager() !=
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
				Kernel::Startup::StartPeriodicLocalTimer(100);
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
			Kernel::Startup::InitializeX64SyscallDispatcher() !=
			Kernel::System::Processes::SyscallStatus::Success)
		{
			constexpr CHAR8 syscallDispatcherFailure[] = u8"\r\nSyscall dispatcher initialization failed.\r\n";
			console.Write(syscallDispatcherFailure, sizeof(syscallDispatcherFailure) - 1);
			return;
		}
#endif
#if defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
		Kernel::System::KernelSerialStatus serialReceiveServiceStatus = serialInitializationStatus;
		if (serialInitializationStatus == Kernel::System::KernelSerialStatus::Success ||
			serialInitializationStatus == Kernel::System::KernelSerialStatus::AlreadyInitialized)
			serialReceiveServiceStatus = Kernel::System::KernelSerial::EnableReceiveService();
		if (serialReceiveServiceStatus != Kernel::System::KernelSerialStatus::Success)
		{
			console.Write(u8"[KINFO] serial receive service unavailable (status ");
			WriteDecimal(console, static_cast<UINTN>(serialReceiveServiceStatus));
			console.Write(u8").\r\n");
		}
#endif
#if defined(_DEBUG) && (defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64))
		if (virtualMemoryStatus == Kernel::Memory::VirtualMemoryStatus::Success)
		{
			if (diagnosticUserAddressBase != 0)
			{
				g_capabilityDiagnosticsPassed = Kernel::System::Diagnostics::RunCapabilityDiagnostics(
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
		constexpr CHAR8 utf8Message[] = u8"UTF-8 text: caf\xC3\xA9, Greek \xCF\x80";
		console.Write(utf8Message, sizeof(utf8Message) - 1);

		constexpr CHAR16 utf16Message[] = u"UTF-16 text: caf\u00E9 and \U0001F642\r\n";
		console.Write(utf16Message, (sizeof(utf16Message) / sizeof(CHAR16)) - 1);

		constexpr CHAR32 utf32Message[] = { U'U', U'T', U'F', U'-', U'3', U'2', U':', U' ', 0x03C0, U' ', 0x1F642 };
		console.Write(utf32Message, sizeof(utf32Message) / sizeof(CHAR32));

		const Kernel::Startup::StorageInitializationOutput storageOutput{
			&WriteDecimal
#if defined(KERNEL_ARCH_X64) && defined(_DEBUG)
			, &WriteDiagnosticResult
#endif
		};
		const auto storageInitializationResult = Kernel::Startup::InitializeStorage(
			bootInformation, console, storageOutput);
		if (storageInitializationResult.Status != Kernel::Startup::StorageInitializationStatus::ContinueStartup)
			return;
#if defined(_DEBUG) && (defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64))
		BOOLEAN commonDiagnosticsPassed = FALSE;
		if (virtualMemoryStatus == Kernel::Memory::VirtualMemoryStatus::Success)
		{
			g_partitionDiagnosticsPassed = Kernel::System::Diagnostics::RunPartitionDiagnostics(console);
			g_monitorContextDiagnosticsPassed =
				Kernel::System::Diagnostics::RunMonitorContextDiagnostics(console);
			g_f01StorageDiagnosticsPassed =
				Kernel::System::Diagnostics::RunF01StorageDiagnostics(console);
			g_fat12DiagnosticsPassed = Kernel::System::Diagnostics::RunFat12Diagnostics(console);
			g_extDiagnosticsPassed = Kernel::System::Diagnostics::RunExtDiagnostics(console);
			g_exFatDiagnosticsPassed = Kernel::System::Diagnostics::RunExFatDiagnostics(console);
			g_vfsDiagnosticsPassed = Kernel::System::Diagnostics::RunVfsDiagnostics(
				console, storageInitializationResult.MountedVolumes.Indices,
				storageInitializationResult.MountedVolumes.Count);
			WriteDiagnosticResult(console, u8"VFS diagnostics",
				g_vfsDiagnosticsPassed ? u8"PASS" : u8"FAIL");
			BOOLEAN threadExtendedStatePassed = FALSE;
			g_threadManagerDiagnosticsPassed = Kernel::System::Diagnostics::RunThreadManagerDiagnostics(
				console, diagnosticUserAddressBase, threadExtendedStatePassed);
#if defined(KERNEL_ARCH_X64)
			g_extendedStateDiagnosticsPassed = g_extendedStateDiagnosticsPassed && threadExtendedStatePassed;
#endif
			g_timedWaitDiagnosticsPassed = Kernel::System::Diagnostics::RunTimedWaitDiagnostics(console);
			g_executionContextDiagnosticsPassed =
				Kernel::System::Processes::ThreadManager::VerifyExecutionContextForTesting();
			WriteDiagnosticResult(console, u8"execution-context classification and dispatch restrictions",
				g_executionContextDiagnosticsPassed ? u8"PASS" : u8"FAIL");
			g_interruptRegistryDiagnosticsPassed =
				Kernel::System::Diagnostics::RunInterruptRegistryDiagnostics(console);
			WriteDiagnosticResult(console, u8"interrupt registry diagnostics",
				g_interruptRegistryDiagnosticsPassed ? u8"PASS" : u8"FAIL");
			g_exceptionDispatchDiagnosticsPassed =
				Kernel::System::Diagnostics::RunExceptionDispatchDiagnostics(console, bootInformation);
			g_serialReceiveDiagnosticsPassed =
				Kernel::System::Diagnostics::RunSerialReceiveDiagnostics(console, serialInitializationStatus);
#if defined(KERNEL_ARCH_X64)
			const BOOLEAN commonAddressSpaceDiagnosticsPassed = g_addressSpaceDiagnosticsPassed;
#else
			const BOOLEAN commonAddressSpaceDiagnosticsPassed = arm64VmmDiagnosticsPassed;
#endif
			commonDiagnosticsPassed = bootInformationValidationTestsPassed &&
				g_freestandingRuntimeDiagnosticsPassed && commonAddressSpaceDiagnosticsPassed &&
				g_kernelClockDiagnosticsPassed && g_capabilityDiagnosticsPassed &&
				g_partitionDiagnosticsPassed && g_f01StorageDiagnosticsPassed && g_fat12DiagnosticsPassed &&
				g_extDiagnosticsPassed && g_exFatDiagnosticsPassed && g_vfsDiagnosticsPassed &&
				g_threadManagerDiagnosticsPassed && g_timedWaitDiagnosticsPassed &&
				g_executionContextDiagnosticsPassed && g_interruptRegistryDiagnosticsPassed &&
				g_exceptionDispatchDiagnosticsPassed && g_serialReceiveDiagnosticsPassed;
			commonDiagnosticsPassed = commonDiagnosticsPassed && g_monitorContextDiagnosticsPassed;
			WriteDiagnosticResult(console, u8"common kernel diagnostic suite",
				commonDiagnosticsPassed ? u8"PASS" : u8"FAIL (see individual results)");
		}
#endif
#if defined(KERNEL_ARCH_ARM64) && defined(_DEBUG)
		if (virtualMemoryStatus == Kernel::Memory::VirtualMemoryStatus::Success)
		{
			const BOOLEAN arm64ContextPassed =
				Kernel::System::Diagnostics::RunArm64ContextSwitchDiagnostics(console);
			const BOOLEAN arm64ThreadPassed =
				Kernel::System::Diagnostics::RunArm64CooperativeThreadDiagnostics(console);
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
				Kernel::System::Diagnostics::RunArm64TimerPreemptionDiagnostics(
					console, g_arm64TimerInterruptDiagnosticPassed);
			const BOOLEAN arm64DeferredPreemptionPassed =
				Kernel::System::Diagnostics::RunArm64DeferredPreemptionDiagnostics(
					console, arm64TimerBackendPassed);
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
			WriteDiagnosticResult(console, u8"ARM64 deferred-reschedule diagnostics",
				arm64DeferredPreemptionPassed ? u8"PASS" :
				arm64TimerBackendPassed ? u8"FAIL (reschedule was not safely deferred)" :
				u8"SKIP (timer unavailable)");
			const BOOLEAN allArm64DiagnosticsPassed = commonDiagnosticsPassed &&
				arm64ContextThreadPassed && arm64InterruptBackendPassed && arm64TimerBackendPassed &&
				arm64TimerPreemptionPassed && arm64DeferredPreemptionPassed;
			WriteDiagnosticResult(console, u8"ARM64 kernel diagnostic suite",
				allArm64DiagnosticsPassed ? u8"PASS" : u8"FAIL (see individual results)");
			WriteDiagnosticResult(console, u8"ARM64 context and thread diagnostic coverage",
				arm64ContextThreadPassed && arm64TimerPreemptionPassed && arm64DeferredPreemptionPassed
				? u8"PASS (timer-preemptive, deferred-reschedule and cooperative coverage)" : u8"FAIL");
		}
		else
			WriteDiagnosticResult(console, u8"ARM64 kernel diagnostic suite", u8"FAIL (virtual memory unavailable)");
#endif
#if defined(KERNEL_ARCH_X64) && defined(_DEBUG)
		g_timerDiagnosticsPassed = Kernel::System::Diagnostics::RunX64LocalTimerDiagnostics(
			console, &g_interruptWaitDiagnosticsPassed);
		WriteDiagnosticResult(console, u8"local timer diagnostics",
			g_timerDiagnosticsPassed ? u8"PASS" : u8"FAIL");
		g_contextSwitchDiagnosticsPassed = Kernel::System::Diagnostics::RunX64CpuContextDiagnostics(console);
		WriteDiagnosticResult(console, u8"CPU context diagnostics",
			g_contextSwitchDiagnosticsPassed ? u8"PASS" : u8"FAIL");
		g_asyncPreemptionDiagnosticsPassed = Kernel::System::Diagnostics::RunX64AsyncPreemptionDiagnostics(console);
		g_syscallDiagnosticsPassed =
			Kernel::System::Diagnostics::RunSyscallSafetyDiagnostics(console);
		WriteDiagnosticResult(console, u8"syscall safety diagnostics",
			g_syscallDiagnosticsPassed ? u8"PASS" : u8"FAIL");
		const BOOLEAN allDiagnosticsPassed = commonDiagnosticsPassed && g_extendedStateDiagnosticsPassed &&
			g_cpuTopologyDiagnosticsPassed &&
			g_guardedEntryStackDiagnosticsPassed && g_kernelClockDiagnosticsPassed &&
			g_addressSpaceDiagnosticsPassed && g_capabilityDiagnosticsPassed &&
			g_timerDiagnosticsPassed && g_interruptWaitDiagnosticsPassed &&
			g_contextSwitchDiagnosticsPassed && g_interruptRegistryDiagnosticsPassed && g_syscallDiagnosticsPassed &&
			g_exceptionDispatchDiagnosticsPassed &&
			g_freestandingRuntimeDiagnosticsPassed &&
			storageInitializationResult.AhciInterruptDiagnosticPassed &&
			g_asyncPreemptionDiagnosticsPassed;
		const BOOLEAN serialAndKernelDiagnosticsPassed = allDiagnosticsPassed;
		const CHAR8* suiteResult = serialAndKernelDiagnosticsPassed
			? u8"PASS"
			: storageInitializationResult.AhciInterruptDiagnosticExecuted ? u8"FAIL (see individual results)"
			: u8"INCOMPLETE (AHCI MSI unavailable)";
		WriteDiagnosticResult(console, u8"x64 kernel diagnostic suite", suiteResult);
#endif
		const auto workQueueStatus = Kernel::System::Synchronization::KernelWorkQueue::Initialize();
		if (workQueueStatus != Kernel::System::Synchronization::KernelWorkQueueStatus::Success)
		{
			Kernel::Startup::WriteEarlyText(u8"[KERNEL] bounded work-queue initialization failed (status ");
			Kernel::Startup::WriteEarlyDecimal(static_cast<UINTN>(workQueueStatus));
			Kernel::Startup::WriteEarlyText(u8").\r\n");
#if defined(_DEBUG)
			WriteEarlyDiagnosticResult(u8"kernel work queue production initialization", u8"FAIL");
#endif
			for (;;)
				Kernel::System::Architecture::CpuArchitecture::Halt();
		}
		const auto workerStatus = Kernel::Startup::StartPersistentKernelWorker();
		if (workerStatus != Kernel::System::Processes::ThreadManagerStatus::Success)
		{
			Kernel::Startup::WriteEarlyText(u8"[KERNEL] persistent worker initialization failed (status ");
			Kernel::Startup::WriteEarlyDecimal(static_cast<UINTN>(workerStatus));
			Kernel::Startup::WriteEarlyText(u8").\r\n");
#if defined(_DEBUG)
			Kernel::Startup::WriteEarlyText(u8"[KTEST] persistent kernel idle and worker execution: FAIL\r\n");
#endif
			for (;;)
				Kernel::System::Architecture::CpuArchitecture::Halt();
		}
		const auto schedulerStatus = Kernel::System::Processes::ThreadManager::Run();
		Kernel::Startup::WriteEarlyText(u8"[KERNEL] persistent scheduler returned unexpectedly (status ");
		Kernel::Startup::WriteEarlyDecimal(static_cast<UINTN>(schedulerStatus));
		Kernel::Startup::WriteEarlyText(u8").\r\n");
#if defined(_DEBUG)
		Kernel::Startup::WriteEarlyText(u8"[KTEST] persistent kernel idle and worker execution: FAIL\r\n");
#endif

		for (;;)
			Kernel::System::Architecture::CpuArchitecture::Halt();
	}
}

#if defined(KERNEL_ARCH_ARM64)
extern "C" VOID KernelMainArm64(const Kernel::System::Boot::BootInformation* bootInformation)
{
	kernel::KrnlMain(bootInformation);
}
#endif
