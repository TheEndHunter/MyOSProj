#include <System/Interrupts/InterruptArchitecture.h>
#include <System/Interrupts/InterruptDispatcher.h>
#include <System/Processes/ThreadManager.h>
#include <System/Synchronization/Preemption.h>

#if defined(KERNEL_ARCH_ARM64)
#include <System/Boot/AcpiMadt.h>
#include <System/Boot/DeviceTree.h>
#include <System/IO/KernelSerial.h>
#include <System/Memory/VirtualMemoryManager.h>
extern "C" UINT32 CDECL SaveAndDisableCpuInterrupts();
extern "C" void CDECL RestoreCpuInterrupts(UINT32 flags);
extern "C" void CDECL Arm64EnableCpuInterrupts();
extern "C" UINT32 CDECL Arm64EnableGicSystemRegisters();
extern "C" UINT32 CDECL Arm64ReadIccIar1El1();
extern "C" UINT64 CDECL Arm64ReadMpidr();
extern "C" void CDECL Arm64SetIccPriorityMask(UINT64 mask);
extern "C" void CDECL Arm64EnableIccGroup1();
extern "C" void CDECL Arm64ProgramVirtualTimer(UINT64 counts);
extern "C" void CDECL VmmArm64DataMemoryBarrier();
extern "C" void CDECL Arm64DisableVirtualTimer();
extern "C" void CDECL Arm64WriteIccEoir1El1(UINT64 interruptId);
extern "C" void CDECL Arm64InstallExceptionVectorTable();
extern "C" void CDECL Arm64SetExceptionStackTop(UINT64 stackTop);
#endif

#if defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64)
extern "C" void CDECL LoadInterruptDescriptorTable(const void* idtr);
extern "C" UINT16 CDECL ReadCurrentCodeSegment();
extern "C" void CDECL MaskLegacyInterrupts();
extern "C" UINT64 CDECL ReadModelSpecificRegister(UINT32 registerIndex);
extern "C" void CDECL WriteModelSpecificRegister(UINT32 registerIndex, UINT64 value);
extern "C" void CDECL EnableCpuInterrupts();
extern "C" BOOLEAN CDECL HasApicAndFxSaveSupport();
extern "C" void CDECL EnableFxSaveSupport();
#if defined(KERNEL_ARCH_X64)
extern "C" UINT32 CDECL ConfigureXsaveState();
extern "C" BOOLEAN CDECL WaitForPitChannel0Expiration();
extern "C" UINT64 CDECL SaveAndDisableCpuInterrupts();
extern "C" void CDECL RestoreCpuInterrupts(UINT64 flags);
#endif
extern "C" void CDECL InterruptDefaultTrapStub();
extern "C" void CDECL InterruptSpuriousStub();
#if defined(KERNEL_ARCH_X64)
extern "C" UINTN InterruptStubTable[];
#else
extern "C" void CDECL InterruptVector32();
extern "C" void CDECL InterruptVector33();
extern "C" void CDECL InterruptVector34();
extern "C" void CDECL InterruptVector35();
extern "C" void CDECL InterruptVector36();
extern "C" void CDECL InterruptVector37();
extern "C" void CDECL InterruptVector38();
extern "C" void CDECL InterruptVector39();
extern "C" void CDECL InterruptVector40();
extern "C" void CDECL InterruptVector41();
extern "C" void CDECL InterruptVector42();
extern "C" void CDECL InterruptVector43();
extern "C" void CDECL InterruptVector44();
extern "C" void CDECL InterruptVector45();
extern "C" void CDECL InterruptVector46();
extern "C" void CDECL InterruptVector47();
extern "C" void CDECL InterruptVector48();
#endif

#pragma pack(push, 1)
#if defined(KERNEL_ARCH_X64)
	struct IdtGate
	{
		UINT16 OffsetLow;
		UINT16 Selector;
		UINT8 Ist;
		UINT8 Attributes;
		UINT16 OffsetMiddle;
		UINT32 OffsetHigh;
		UINT32 Reserved;
	};
	struct IdtRegister
	{
		UINT16 Limit;
		UINT64 Base;
	};
#else
	struct IdtGate
	{
		UINT16 OffsetLow;
		UINT16 Selector;
		UINT8 Reserved;
		UINT8 Attributes;
		UINT16 OffsetHigh;
	};
	struct IdtRegister
	{
		UINT16 Limit;
		UINT32 Base;
	};
#endif
#pragma pack(pop)

static_assert(sizeof(IdtGate) == (sizeof(VOID_PTR) == 8 ? 16 : 8));
static_assert(sizeof(IdtRegister) == (sizeof(VOID_PTR) == 8 ? 10 : 6));

namespace
{
	alignas(16) IdtGate Idt[Kernel::System::Interrupts::InterruptDispatcher::VectorCount]{};
	BOOLEAN Initialized = FALSE;
	volatile UINT32* LocalApic = nullptr;
	UINT32 LocalApicId = 0;
	BOOLEAN X2Apic = FALSE;
	UINT8 ExtendedStateFeatures = 0;
#if defined(KERNEL_ARCH_X64)
	constexpr UINTN LocalTimerVector =
		Kernel::System::Interrupts::LocalTimerInterruptVector;
	volatile UINT64 LocalTimerTicks = 0;
	BOOLEAN LocalTimerRunning = FALSE;
	Kernel::System::Interrupts::LocalTimerCallback TimerCallback = nullptr;
	VOID_PTR LocalTimerCallbackContext = nullptr;

	void LocalTimerInterruptHandler(UINTN, VOID_PTR, VOID_PTR)
	{
		LocalTimerTicks = LocalTimerTicks + 1;
		Kernel::System::Processes::ThreadManager::NotifyTimerInterrupt();
		Kernel::System::Synchronization::Preemption::RequestReschedule();
		if (TimerCallback != nullptr)
			TimerCallback(LocalTimerCallbackContext);
	}
#endif

	UINT32 ReadApicRegister(UINT32 offset)
	{
		return X2Apic
			? static_cast<UINT32>(ReadModelSpecificRegister(0x800 + offset / 16))
			: LocalApic[offset / sizeof(UINT32)];
	}

	void WriteApicRegister(UINT32 offset, UINT32 value)
	{
		if (X2Apic)
			WriteModelSpecificRegister(0x800 + offset / 16, value);
		else
			LocalApic[offset / sizeof(UINT32)] = value;
	}

	void SetGate(UINTN vector, UINTN address, UINT16 selector, UINT8 istIndex = 0,
		UINT8 descriptorPrivilegeLevel = 0)
	{
		IdtGate& gate = Idt[vector];
		gate = {};
		gate.OffsetLow = static_cast<UINT16>(address);
		gate.Selector = selector;
#if defined(KERNEL_ARCH_X64)
		gate.Ist = istIndex & 0x07;
#else
		(void)istIndex;
#endif
		gate.Attributes = static_cast<UINT8>(0x8E | ((descriptorPrivilegeLevel & 0x03) << 5));
#if defined(KERNEL_ARCH_X64)
		gate.OffsetMiddle = static_cast<UINT16>(address >> 16);
		gate.OffsetHigh = static_cast<UINT32>(address >> 32);
#else
		gate.OffsetHigh = static_cast<UINT16>(address >> 16);
#endif
	}
}
#endif

#if defined(KERNEL_ARCH_ARM64)
namespace
{
	constexpr UINT32 Arm64VirtualTimerPpi = 27;
	constexpr UINTN Arm64BspExceptionStackSize = 16 * 1024;
	constexpr UINT64 GicRedistributorFrameSize = 0x20000;
	constexpr UINT64 GicRedistributorWakerOffset = 0x14;
	constexpr UINT64 GicRedistributorSgiGroupOffset = 0x10080;
	constexpr UINT64 GicRedistributorSgiEnableOffset = 0x10100;
	constexpr UINT64 GicRedistributorSgiDisableOffset = 0x10180;
	constexpr UINT64 GicRedistributorSgiPendingClearOffset = 0x10280;
	constexpr UINT64 GicRedistributorSgiPriorityOffset = 0x10400;
	constexpr UINT64 GicRedistributorControlOffset = 0x0;
	constexpr UINT64 GicDistributorControlOffset = 0x0;
	constexpr UINT64 GicDistributorTypeOffset = 0x4;
	constexpr UINT64 GicDistributorDisableSpiOffset = 0x180;
	constexpr UINT64 GicDistributorPeripheralId2Offset = 0xFFE8;
	constexpr UINT64 GicV2DistributorGroupOffset = 0x80;
	constexpr UINT64 GicV2DistributorEnableOffset = 0x100;
	constexpr UINT64 GicV2DistributorDisableOffset = 0x180;
	constexpr UINT64 GicV2DistributorPendingClearOffset = 0x280;
	constexpr UINT64 GicV2DistributorPriorityOffset = 0x400;
	constexpr UINT64 GicDistributorConfigurationOffset = 0xC00;
	constexpr UINT64 GicV2CpuInterfaceControlOffset = 0x0;
	constexpr UINT32 GicV2CpuInterfaceAckControl = 1u << 2;
	constexpr UINT64 GicV2CpuInterfacePriorityMaskOffset = 0x4;
	constexpr UINT64 GicV2CpuInterfaceBinaryPointOffset = 0x8;
	constexpr UINT64 GicV2CpuInterfaceAcknowledgeOffset = 0xC;
	constexpr UINT64 GicV2CpuInterfaceEndOfInterruptOffset = 0x10;
	constexpr UINT32 GicDistributorEnableGroups = 0x7;
	constexpr UINT32 GicDistributorEnableGroup1NonSecure = 1u << 1;
	constexpr UINT32 GicDistributorAffinityRoutingNonSecure = 1u << 5;
	constexpr UINT32 GicDistributorRegisterWritePending = 1u << 31;
	constexpr UINT32 GicRedistributorRegisterWritePending = 1u << 3;
	constexpr UINT32 GicRedistributorProcessorSleep = 1u << 1;
	constexpr UINT32 GicRedistributorChildrenAsleep = 1u << 2;

	BOOLEAN Initialized = FALSE;
	volatile UINT32* GicDistributor = nullptr;
	volatile UINT32* GicRedistributor = nullptr;
	volatile UINT32* GicCpuInterface = nullptr;
	UINT32 GicInterruptCount = 0;
	Kernel::System::Interrupts::InterruptControllerType Arm64ControllerType =
		Kernel::System::Interrupts::InterruptControllerType::Unknown;
	Kernel::Memory::KernelStack Arm64BspExceptionStack;
	BOOLEAN Arm64BspExceptionStackReady = FALSE;
	volatile UINT64 LocalTimerTicks = 0;
	UINT64 LocalTimerIntervalCounts = 0;
	BOOLEAN LocalTimerRunning = FALSE;
	Kernel::System::Interrupts::LocalTimerCallback TimerCallback = nullptr;
	VOID_PTR LocalTimerCallbackContext = nullptr;

	struct Arm64GicRegion
	{
		Kernel::System::Interrupts::InterruptControllerType Type;
		UINT64 DistributorBase;
		UINT64 DistributorSize;
		UINT64 CpuInterfaceBase;
		UINT64 CpuInterfaceSize;
		UINT64 RedistributorBase;
		UINT64 RedistributorSize;
		const CHAR8* DiscoverySource;
	};

	extern "C" UINT64 CDECL CpuReadArm64CounterFrequency();

	void WriteArm64GicInitializationDiagnostic(const CHAR8* message)
	{
		UINTN length = 0;
		while (message[length] != '\0')
			++length;
		Kernel::System::KernelSerial::Write(message, length);
	}

	BOOLEAN IsIdentityMapped(UINT64 address)
	{
		UINT64 physicalAddress = 0;
		return address <= static_cast<UINT64>(static_cast<UINTN>(-1)) &&
			Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(address, &physicalAddress) ==
				Kernel::Memory::VirtualMemoryStatus::Success && physicalAddress == address;
	}

	BOOLEAN IsIdentityMappedRange(UINT64 baseAddress, UINT64 regionSize, UINT64 offset, UINT64 size)
	{
		if (size == 0 || offset > regionSize || size > regionSize - offset ||
			baseAddress > static_cast<UINT64>(-1) - offset)
			return FALSE;
		const UINT64 startAddress = baseAddress + offset;
		if (startAddress > static_cast<UINT64>(-1) - (size - 1))
			return FALSE;
		return IsIdentityMapped(startAddress) && IsIdentityMapped(startAddress + size - 1);
	}

	BOOLEAN ValidateBspExceptionStack()
	{
		if (!Arm64BspExceptionStack.IsAllocated() ||
			Arm64BspExceptionStack.GetMappedSize() != Arm64BspExceptionStackSize ||
			Arm64BspExceptionStack.GetExecutionContextReferenceCount() != 1 ||
			(Arm64BspExceptionStack.GetTopAddress() & 0xF) != 0)
			return FALSE;

		UINT64 translatedAddress = 0;
		if (Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(
			Arm64BspExceptionStack.GetLowerGuardAddress(), &translatedAddress) !=
				Kernel::Memory::VirtualMemoryStatus::AddressNotMapped ||
			Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(
				Arm64BspExceptionStack.GetUpperGuardAddress(), &translatedAddress) !=
				Kernel::Memory::VirtualMemoryStatus::AddressNotMapped)
			return FALSE;

		for (UINT64 address = Arm64BspExceptionStack.GetUsableBaseAddress();
			address < Arm64BspExceptionStack.GetTopAddress(); address +=
				Kernel::Memory::VirtualMemoryPageSize)
		{
			Kernel::Memory::PagePermissions permissions = Kernel::Memory::PagePermissions::None;
			if (Kernel::Memory::VirtualMemoryManager::GetKernelPagePermissions(address, &permissions) !=
				Kernel::Memory::VirtualMemoryStatus::Success ||
				permissions != Kernel::Memory::PagePermissions::Writable)
				return FALSE;
		}
		return TRUE;
	}

	BOOLEAN InitializeBspExceptionStack()
	{
		if (Arm64BspExceptionStackReady)
			return ValidateBspExceptionStack();
		if (Arm64BspExceptionStack.Allocate(Arm64BspExceptionStackSize, 16) !=
			Kernel::Memory::KernelStackStatus::Success)
			return FALSE;
		if (Arm64BspExceptionStack.RetainForExecutionContext() !=
			Kernel::Memory::KernelStackStatus::Success)
		{
			Arm64BspExceptionStack.Release();
			return FALSE;
		}
		if (!ValidateBspExceptionStack())
		{
			Arm64BspExceptionStack.ReleaseExecutionContextReference();
			Arm64BspExceptionStack.Release();
			return FALSE;
		}
		Arm64SetExceptionStackTop(Arm64BspExceptionStack.GetTopAddress());
		Arm64InstallExceptionVectorTable();
		Arm64BspExceptionStackReady = TRUE;
		return TRUE;
	}

	void Arm64LocalTimerInterruptHandler(UINTN, VOID_PTR, VOID_PTR)
	{
		LocalTimerTicks = LocalTimerTicks + 1;
		Kernel::System::Processes::ThreadManager::NotifyTimerInterrupt();
		Kernel::System::Synchronization::Preemption::RequestReschedule();
		Arm64ProgramVirtualTimer(LocalTimerIntervalCounts);
		if (TimerCallback != nullptr)
			TimerCallback(LocalTimerCallbackContext);
	}
}
#endif

namespace Kernel::System::Interrupts
{
	InterruptArchitectureStatus InterruptArchitecture::Initialize(
		const Kernel::System::Boot::BootInformation* bootInformation)
	{
#if defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64)
		(void)bootInformation;
		if (Initialized) return InterruptArchitectureStatus::AlreadyInitialized;

		const UINT16 codeSegment = ReadCurrentCodeSegment();
#if defined(KERNEL_ARCH_X64)
		for (UINTN vector = 0; vector < 0xFF; ++vector)
		{
			const UINT8 istIndex = vector == 8 ? 1 : vector == 2 ? 2 : vector == 18 ? 3 : vector == 14 ? 4 : 0;
			SetGate(vector, InterruptStubTable[vector], codeSegment, istIndex);
		}
#else
		const UINTN defaultStub = reinterpret_cast<UINTN>(&InterruptDefaultTrapStub);
		for (UINTN vector = 0; vector < InterruptDispatcher::VectorCount; ++vector)
			SetGate(vector, defaultStub, codeSegment);
		for (UINTN vector = 32; vector < 0xFF; ++vector)
			SetGate(vector, reinterpret_cast<UINTN>(&InterruptVector48), codeSegment);

		const UINTN interruptStubs[] =
		{
			reinterpret_cast<UINTN>(&InterruptVector32), reinterpret_cast<UINTN>(&InterruptVector33),
			reinterpret_cast<UINTN>(&InterruptVector34), reinterpret_cast<UINTN>(&InterruptVector35),
			reinterpret_cast<UINTN>(&InterruptVector36), reinterpret_cast<UINTN>(&InterruptVector37),
			reinterpret_cast<UINTN>(&InterruptVector38), reinterpret_cast<UINTN>(&InterruptVector39),
			reinterpret_cast<UINTN>(&InterruptVector40), reinterpret_cast<UINTN>(&InterruptVector41),
			reinterpret_cast<UINTN>(&InterruptVector42), reinterpret_cast<UINTN>(&InterruptVector43),
			reinterpret_cast<UINTN>(&InterruptVector44), reinterpret_cast<UINTN>(&InterruptVector45),
			reinterpret_cast<UINTN>(&InterruptVector46), reinterpret_cast<UINTN>(&InterruptVector47)
		};
		for (UINTN irq = 0; irq < sizeof(interruptStubs) / sizeof(interruptStubs[0]); ++irq)
			SetGate(32 + irq, interruptStubs[irq], codeSegment);
#endif
		SetGate(0xFF, reinterpret_cast<UINTN>(&InterruptSpuriousStub), codeSegment);

		if (!HasApicAndFxSaveSupport())
			return InterruptArchitectureStatus::UnsupportedArchitecture;
		EnableFxSaveSupport();
#if defined(KERNEL_ARCH_X64)
		ExtendedStateFeatures = static_cast<UINT8>(ExtendedStateFeature::X87) |
			static_cast<UINT8>(ExtendedStateFeature::Sse);
		const UINT32 xsaveFeatures = ConfigureXsaveState();
		if ((xsaveFeatures & 1U) != 0)
			ExtendedStateFeatures |= static_cast<UINT8>(ExtendedStateFeature::Xsave);
		if ((xsaveFeatures & 2U) != 0)
			ExtendedStateFeatures |= static_cast<UINT8>(ExtendedStateFeature::Avx);
#elif defined(KERNEL_ARCH_X86)
		ExtendedStateFeatures = static_cast<UINT8>(ExtendedStateFeature::X87) |
			static_cast<UINT8>(ExtendedStateFeature::Sse);
#endif
		MaskLegacyInterrupts();
		const UINT64 apicBase = ReadModelSpecificRegister(0x1B);
		X2Apic = (apicBase & (1ULL << 10)) != 0;
		WriteModelSpecificRegister(0x1B, apicBase | (1ULL << 11));
		if (X2Apic)
			LocalApicId = static_cast<UINT32>(ReadModelSpecificRegister(0x802));
		else
		{
			const UINT64 localApicAddress = apicBase & 0xFFFFFFFFFFFFF000ULL;
			if (localApicAddress == 0 || localApicAddress > static_cast<UINT64>(static_cast<UINTN>(-1)))
				return InterruptArchitectureStatus::LoadFailed;
			LocalApic = reinterpret_cast<volatile UINT32*>(static_cast<UINTN>(localApicAddress));
			LocalApicId = ReadApicRegister(0x20) >> 24;
		}
		WriteApicRegister(0x80, 0);
		WriteApicRegister(0x280, 0);
		WriteApicRegister(0x280, 0);
		WriteApicRegister(0x320, 1U << 16);
		WriteApicRegister(0x330, 1U << 16);
		WriteApicRegister(0x340, 1U << 16);
		WriteApicRegister(0x350, 1U << 16);
		WriteApicRegister(0x360, 1U << 16);
		WriteApicRegister(0x370, 1U << 16);
		WriteApicRegister(0xF0, (1U << 8) | 0xFF);
		WriteApicRegister(0xB0, 0);

		const IdtRegister idtr = { static_cast<UINT16>(sizeof(Idt) - 1), reinterpret_cast<UINTN>(Idt) };
		LoadInterruptDescriptorTable(&idtr);
		Initialized = TRUE;
		return InterruptArchitectureStatus::Success;
#elif defined(KERNEL_ARCH_ARM64)
		if (Initialized) return InterruptArchitectureStatus::AlreadyInitialized;
		if (bootInformation == nullptr)
			return InterruptArchitectureStatus::UnsupportedArchitecture;

		Kernel::System::Boot::DeviceTreeGicRegion fdtRegion{};
		const BOOLEAN foundFdtRegion = bootInformation->DeviceTreeAddress != 0 &&
			Kernel::System::Boot::FindDeviceTreeGicRegion(bootInformation->DeviceTreeAddress, &fdtRegion);
		Kernel::System::Boot::AcpiGicRegion acpiRegion{};
		const auto acpiStatus = Kernel::System::Boot::FindAcpiGicRegion(bootInformation, &acpiRegion);
		const BOOLEAN foundAcpiRegion = acpiStatus == Kernel::System::Boot::AcpiMadtStatus::Success;

		Arm64GicRegion gicV2Region{};
		Arm64GicRegion gicV3Region{};
		BOOLEAN foundGicV2 = FALSE;
		BOOLEAN foundGicV3 = FALSE;
		if (foundFdtRegion)
		{
			Arm64GicRegion candidate{ fdtRegion.Version == Kernel::System::Boot::DeviceTreeGicVersion::V2
				? InterruptControllerType::ArmGicV2 : InterruptControllerType::ArmGicV3,
				fdtRegion.DistributorBaseAddress, fdtRegion.DistributorSize,
				fdtRegion.CpuInterfaceBaseAddress, fdtRegion.CpuInterfaceSize,
				fdtRegion.RedistributorBaseAddress, fdtRegion.RedistributorSize, u8"FDT" };
			if (candidate.Type == InterruptControllerType::ArmGicV2)
			{
				gicV2Region = candidate;
				foundGicV2 = TRUE;
			}
			else
			{
				gicV3Region = candidate;
				foundGicV3 = TRUE;
			}
		}
		if (foundAcpiRegion)
		{
			Arm64GicRegion candidate{ acpiRegion.Version == Kernel::System::Boot::AcpiGicVersion::V2
				? InterruptControllerType::ArmGicV2 : InterruptControllerType::ArmGicV3,
				acpiRegion.DistributorBase, acpiRegion.DistributorSize,
				acpiRegion.CpuInterfaceBase, acpiRegion.CpuInterfaceSize,
				acpiRegion.RedistributorBase, acpiRegion.RedistributorSize, u8"ACPI MADT" };
			if (candidate.Type == InterruptControllerType::ArmGicV2)
			{
				if (!foundGicV2)
				{
					gicV2Region = candidate;
					foundGicV2 = TRUE;
				}
			}
			else if (!foundGicV3)
			{
				gicV3Region = candidate;
				foundGicV3 = TRUE;
			}
		}

		if (!foundGicV2 && !foundGicV3)
		{
			const CHAR8* diagnostic = acpiStatus == Kernel::System::Boot::AcpiMadtStatus::AcpiUnavailable
				? u8"[ARM64 GIC] no usable FDT controller and ACPI root unavailable\r\n"
				: acpiStatus == Kernel::System::Boot::AcpiMadtStatus::InvalidTable
				? u8"[ARM64 GIC] ACPI MADT validation failed and no usable FDT controller\r\n"
				: u8"[ARM64 GIC] supported GICv2/v3 firmware regions not found\r\n";
			WriteArm64GicInitializationDiagnostic(diagnostic);
			return InterruptArchitectureStatus::UnsupportedArchitecture;
		}

		Arm64GicRegion selectedRegion = foundGicV3 ? gicV3Region : gicV2Region;
		const UINT32 flags = SaveAndDisableCpuInterrupts();
		Arm64DisableVirtualTimer();
		if (!InitializeBspExceptionStack())
		{
			WriteArm64GicInitializationDiagnostic(u8"[ARM64 EXCEPTION] guarded BSP exception stack setup failed\r\n");
			RestoreCpuInterrupts(flags);
			return InterruptArchitectureStatus::LoadFailed;
		}

		if (selectedRegion.Type == InterruptControllerType::ArmGicV3)
		{
			if (!IsIdentityMappedRange(selectedRegion.DistributorBase, selectedRegion.DistributorSize,
				GicDistributorControlOffset, 0x10000) ||
				!IsIdentityMappedRange(selectedRegion.RedistributorBase, selectedRegion.RedistributorSize,
					0, GicRedistributorFrameSize))
			{
				RestoreCpuInterrupts(flags);
				return InterruptArchitectureStatus::LoadFailed;
			}
			GicDistributor = reinterpret_cast<volatile UINT32*>(static_cast<UINTN>(selectedRegion.DistributorBase));
			const UINT32 architectureRevision =
				(GicDistributor[GicDistributorPeripheralId2Offset / sizeof(UINT32)] >> 4) & 0xF;
			if ((architectureRevision != 3 && architectureRevision != 4) ||
				Arm64EnableGicSystemRegisters() == 0)
			{
				GicDistributor = nullptr;
				if (!foundGicV2)
				{
					WriteArm64GicInitializationDiagnostic(u8"[ARM64 GIC] GICv3 is unsupported and no GICv2 fallback is available\r\n");
					RestoreCpuInterrupts(flags);
					return InterruptArchitectureStatus::UnsupportedArchitecture;
				}
				WriteArm64GicInitializationDiagnostic(u8"[ARM64 GIC] GICv3 unsupported; selecting validated GICv2 fallback\r\n");
				selectedRegion = gicV2Region;
			}
		}

		GicDistributor = reinterpret_cast<volatile UINT32*>(static_cast<UINTN>(selectedRegion.DistributorBase));
		if (selectedRegion.Type == InterruptControllerType::ArmGicV2)
		{
			if (selectedRegion.CpuInterfaceBase == 0 ||
				!IsIdentityMappedRange(selectedRegion.DistributorBase, selectedRegion.DistributorSize,
					GicDistributorControlOffset, 0x10000) ||
				!IsIdentityMappedRange(selectedRegion.CpuInterfaceBase, selectedRegion.CpuInterfaceSize,
					GicV2CpuInterfaceEndOfInterruptOffset, sizeof(UINT32)))
			{
				WriteArm64GicInitializationDiagnostic(u8"[ARM64 GIC] validated GICv2 distributor or CPU interface is unavailable\r\n");
				GicDistributor = nullptr;
				RestoreCpuInterrupts(flags);
				return InterruptArchitectureStatus::LoadFailed;
			}
			GicCpuInterface = reinterpret_cast<volatile UINT32*>(
				static_cast<UINTN>(selectedRegion.CpuInterfaceBase));
			GicRedistributor = nullptr;
			const UINT32 distributorType = GicDistributor[GicDistributorTypeOffset / sizeof(UINT32)];
			const UINT32 distributorLineBlocks = (distributorType & 0x1F) + 1;
			if (distributorLineBlocks == 0 || distributorLineBlocks > 32)
			{
				GicDistributor = nullptr;
				GicCpuInterface = nullptr;
				RestoreCpuInterrupts(flags);
				return InterruptArchitectureStatus::UnsupportedArchitecture;
			}
			GicInterruptCount = distributorLineBlocks * 32;
			GicDistributor[GicDistributorControlOffset / sizeof(UINT32)] = 0;
			for (UINT32 block = 0; block < distributorLineBlocks; ++block)
				GicDistributor[(GicV2DistributorDisableOffset / sizeof(UINT32)) + block] = 0xFFFFFFFF;
			GicCpuInterface[GicV2CpuInterfaceControlOffset / sizeof(UINT32)] = 0;
			const UINT32 timerPpiMask = 1u << Arm64VirtualTimerPpi;
			const BOOLEAN hasSecurityExtensions = (distributorType & (1u << 10)) != 0;
			GicDistributor[GicV2DistributorGroupOffset / sizeof(UINT32)] |= timerPpiMask;
			*reinterpret_cast<volatile UINT8*>(static_cast<UINTN>(selectedRegion.DistributorBase +
				GicV2DistributorPriorityOffset + Arm64VirtualTimerPpi)) = 0x80;
			GicDistributor[(GicV2DistributorPendingClearOffset / sizeof(UINT32))] = timerPpiMask;
			GicDistributor[(GicV2DistributorEnableOffset / sizeof(UINT32))] = timerPpiMask;
			GicCpuInterface[GicV2CpuInterfacePriorityMaskOffset / sizeof(UINT32)] = 0xFF;
			GicCpuInterface[GicV2CpuInterfaceBinaryPointOffset / sizeof(UINT32)] = 0;
			const UINT32 group1EnableMask = hasSecurityExtensions ? 1u : (1u << 1);
			const UINT32 cpuInterfaceControlMask = group1EnableMask |
				(hasSecurityExtensions ? 0u : GicV2CpuInterfaceAckControl);
			GicDistributor[GicDistributorControlOffset / sizeof(UINT32)] = group1EnableMask;
			GicCpuInterface[GicV2CpuInterfaceControlOffset / sizeof(UINT32)] = cpuInterfaceControlMask;
			VmmArm64DataMemoryBarrier();
			if ((GicDistributor[GicDistributorControlOffset / sizeof(UINT32)] & group1EnableMask) == 0 ||
				(GicCpuInterface[GicV2CpuInterfaceControlOffset / sizeof(UINT32)] & cpuInterfaceControlMask) !=
					cpuInterfaceControlMask ||
				(GicDistributor[GicV2DistributorGroupOffset / sizeof(UINT32)] & timerPpiMask) == 0 ||
				(GicDistributor[GicV2DistributorEnableOffset / sizeof(UINT32)] & timerPpiMask) == 0)
			{
				WriteArm64GicInitializationDiagnostic(u8"[ARM64 GIC] GICv2 timer PPI configuration did not read back\r\n");
				GicDistributor = nullptr;
				GicCpuInterface = nullptr;
				RestoreCpuInterrupts(flags);
				return InterruptArchitectureStatus::LoadFailed;
			}
			Arm64ControllerType = InterruptControllerType::ArmGicV2;
		}
		else
		{
			const UINT32 architectureRevision =
				(GicDistributor[GicDistributorPeripheralId2Offset / sizeof(UINT32)] >> 4) & 0xF;
			if (architectureRevision != 3 && architectureRevision != 4)
			{
				WriteArm64GicInitializationDiagnostic(u8"[ARM64 GIC] selected GICv3 distributor revision changed during setup\r\n");
				GicDistributor = nullptr;
				RestoreCpuInterrupts(flags);
				return InterruptArchitectureStatus::UnsupportedArchitecture;
			}
			const UINT64 mpidr = Arm64ReadMpidr();
			const UINT32 processorAffinity = static_cast<UINT32>(
				(((mpidr >> 8) & 0xFF000000ULL) | (mpidr & 0x00FFFFFFULL)));
			UINT64 redistributorOffset = 0;
			BOOLEAN foundRedistributor = FALSE;
			while (redistributorOffset <= selectedRegion.RedistributorSize - GicRedistributorFrameSize)
			{
				if (!IsIdentityMappedRange(selectedRegion.RedistributorBase, selectedRegion.RedistributorSize,
					redistributorOffset + 8, sizeof(UINT64)))
				{
					GicDistributor = nullptr;
					RestoreCpuInterrupts(flags);
					return InterruptArchitectureStatus::LoadFailed;
				}
				const UINT64 redistributorAddress = selectedRegion.RedistributorBase + redistributorOffset;
				const UINT64 typer = *reinterpret_cast<volatile UINT64*>(
					static_cast<UINTN>(redistributorAddress + 8));
				if (static_cast<UINT32>(typer >> 32) == processorAffinity)
				{
					GicRedistributor = reinterpret_cast<volatile UINT32*>(static_cast<UINTN>(redistributorAddress));
					foundRedistributor = TRUE;
					break;
				}
				if ((typer & (1ULL << 4)) != 0)
					break;
				const UINT64 stride = (typer & (1ULL << 1)) != 0 ? 0x40000 : GicRedistributorFrameSize;
				if (redistributorOffset > static_cast<UINT64>(-1) - stride)
					break;
				redistributorOffset += stride;
			}
			if (!foundRedistributor ||
				!IsIdentityMappedRange(selectedRegion.RedistributorBase, selectedRegion.RedistributorSize,
					redistributorOffset, GicRedistributorFrameSize) ||
				!IsIdentityMappedRange(selectedRegion.RedistributorBase, selectedRegion.RedistributorSize,
					redistributorOffset + GicRedistributorWakerOffset, sizeof(UINT32)) ||
				!IsIdentityMappedRange(selectedRegion.RedistributorBase, selectedRegion.RedistributorSize,
					redistributorOffset + GicRedistributorSgiPriorityOffset + Arm64VirtualTimerPpi,
					sizeof(UINT8)))
			{
				GicDistributor = nullptr;
				GicRedistributor = nullptr;
				RestoreCpuInterrupts(flags);
				return InterruptArchitectureStatus::LoadFailed;
			}
			volatile UINT32* redistributorWaker = reinterpret_cast<volatile UINT32*>(
				static_cast<UINTN>(selectedRegion.RedistributorBase + redistributorOffset +
					GicRedistributorWakerOffset));
			*redistributorWaker &= ~GicRedistributorProcessorSleep;
			VmmArm64DataMemoryBarrier();
			UINT32 wakePolls = 0;
			while ((*redistributorWaker & GicRedistributorChildrenAsleep) != 0 && wakePolls < 1000000)
				++wakePolls;
			if ((*redistributorWaker & GicRedistributorChildrenAsleep) != 0)
			{
				GicDistributor = nullptr;
				GicRedistributor = nullptr;
				RestoreCpuInterrupts(flags);
				return InterruptArchitectureStatus::LoadFailed;
			}

			volatile UINT32* redistributorSgi = reinterpret_cast<volatile UINT32*>(
				static_cast<UINTN>(selectedRegion.RedistributorBase + redistributorOffset));
			const UINT32 timerPpiMask = 1u << Arm64VirtualTimerPpi;
			redistributorSgi[GicRedistributorSgiGroupOffset / sizeof(UINT32)] |= timerPpiMask;
			*reinterpret_cast<volatile UINT8*>(static_cast<UINTN>(selectedRegion.RedistributorBase +
				redistributorOffset + GicRedistributorSgiPriorityOffset + Arm64VirtualTimerPpi)) = 0x80;
			redistributorSgi[GicRedistributorSgiDisableOffset / sizeof(UINT32)] = 0xFFFFFFFF;
			redistributorSgi[GicRedistributorSgiPendingClearOffset / sizeof(UINT32)] = timerPpiMask;
			redistributorSgi[GicRedistributorSgiEnableOffset / sizeof(UINT32)] = timerPpiMask;
			VmmArm64DataMemoryBarrier();
			volatile UINT32* redistributorControl = reinterpret_cast<volatile UINT32*>(
				static_cast<UINTN>(selectedRegion.RedistributorBase + redistributorOffset +
					GicRedistributorControlOffset));
			UINT32 redistributorPolls = 0;
			while ((*redistributorControl & GicRedistributorRegisterWritePending) != 0 &&
				redistributorPolls < 1000000)
				++redistributorPolls;
			if ((*redistributorControl & GicRedistributorRegisterWritePending) != 0)
			{
				GicDistributor = nullptr;
				GicRedistributor = nullptr;
				RestoreCpuInterrupts(flags);
				return InterruptArchitectureStatus::LoadFailed;
			}

			const UINT32 distributorType = GicDistributor[GicDistributorTypeOffset / sizeof(UINT32)];
			const UINT32 distributorLineBlocks = (distributorType & 0x1F) + 1;
			if (distributorLineBlocks > 32)
			{
				WriteArm64GicInitializationDiagnostic(u8"[ARM64 GIC] unsupported distributor interrupt count\r\n");
				GicDistributor = nullptr;
				GicRedistributor = nullptr;
				RestoreCpuInterrupts(flags);
				return InterruptArchitectureStatus::UnsupportedArchitecture;
			}
			GicInterruptCount = distributorLineBlocks * 32;
			for (UINT32 block = 1; block < distributorLineBlocks; ++block)
				GicDistributor[(GicDistributorDisableSpiOffset / sizeof(UINT32)) + block] = 0xFFFFFFFF;

			UINT32 distributorControl = GicDistributor[GicDistributorControlOffset / sizeof(UINT32)];
			distributorControl &= ~GicDistributorEnableGroups;
			distributorControl |= GicDistributorAffinityRoutingNonSecure;
			GicDistributor[GicDistributorControlOffset / sizeof(UINT32)] = distributorControl;
			VmmArm64DataMemoryBarrier();
			UINT32 distributorPolls = 0;
			while ((GicDistributor[GicDistributorControlOffset / sizeof(UINT32)] &
				GicDistributorRegisterWritePending) != 0 && distributorPolls < 1000000)
				++distributorPolls;
			if ((GicDistributor[GicDistributorControlOffset / sizeof(UINT32)] &
				GicDistributorRegisterWritePending) != 0)
			{
				GicDistributor = nullptr;
				GicRedistributor = nullptr;
				RestoreCpuInterrupts(flags);
				return InterruptArchitectureStatus::LoadFailed;
			}
			GicDistributor[GicDistributorControlOffset / sizeof(UINT32)] =
				distributorControl | GicDistributorEnableGroup1NonSecure;
			VmmArm64DataMemoryBarrier();
			distributorPolls = 0;
			while ((GicDistributor[GicDistributorControlOffset / sizeof(UINT32)] &
				GicDistributorRegisterWritePending) != 0 && distributorPolls < 1000000)
				++distributorPolls;
			if ((GicDistributor[GicDistributorControlOffset / sizeof(UINT32)] &
				GicDistributorRegisterWritePending) != 0)
			{
				GicDistributor = nullptr;
				GicRedistributor = nullptr;
				RestoreCpuInterrupts(flags);
				return InterruptArchitectureStatus::LoadFailed;
			}
			Arm64SetIccPriorityMask(0xFF);
			Arm64EnableIccGroup1();
			VmmArm64DataMemoryBarrier();
			Arm64ControllerType = InterruptControllerType::ArmGicV3;
		}

		const CHAR8* selectedMessage = Arm64ControllerType == InterruptControllerType::ArmGicV2
			? u8"[ARM64 GIC] selected GICv2 backend via "
			: u8"[ARM64 GIC] selected GICv3 backend via ";
		WriteArm64GicInitializationDiagnostic(selectedMessage);
		WriteArm64GicInitializationDiagnostic(selectedRegion.DiscoverySource);
		WriteArm64GicInitializationDiagnostic(u8"\r\n");
		if (selectedRegion.DiscoverySource[0] == u8'A' && selectedRegion.Type == InterruptControllerType::ArmGicV3)
			WriteArm64GicInitializationDiagnostic(u8"[ARM64 GIC] using ACPI MADT GICD/GICR\r\n");
		Initialized = TRUE;
		// Keep IRQs masked until the caller registers its timer handler and enables them.
		return InterruptArchitectureStatus::Success;
#else
		return InterruptArchitectureStatus::UnsupportedArchitecture;
#endif
	}

	InterruptArchitectureStatus InterruptArchitecture::UnmaskInterruptSource(UINT32 interruptId)
	{
#if defined(KERNEL_ARCH_ARM64)
		if (!Initialized || GicDistributor == nullptr || interruptId >= GicInterruptCount ||
			interruptId == Arm64VirtualTimerPpi)
			return InterruptArchitectureStatus::InvalidParameters;
		const UINT32 registerIndex = interruptId / 32;
		const UINT32 bitMask = 1U << (interruptId % 32);
		if (Arm64ControllerType == InterruptControllerType::ArmGicV2)
			GicDistributor[(GicV2DistributorEnableOffset / sizeof(UINT32)) + registerIndex] = bitMask;
		else if (Arm64ControllerType == InterruptControllerType::ArmGicV3)
		{
			if (interruptId < 32)
			{
				if (GicRedistributor == nullptr)
					return InterruptArchitectureStatus::UnsupportedArchitecture;
				GicRedistributor[GicRedistributorSgiEnableOffset / sizeof(UINT32)] = bitMask;
			}
			else
				GicDistributor[(GicV2DistributorEnableOffset / sizeof(UINT32)) + registerIndex] = bitMask;
		}
		else
			return InterruptArchitectureStatus::UnsupportedArchitecture;
		VmmArm64DataMemoryBarrier();
		return InterruptArchitectureStatus::Success;
#else
		(void)interruptId;
		return InterruptArchitectureStatus::UnsupportedArchitecture;
#endif
	}

	InterruptArchitectureStatus InterruptArchitecture::ConfigureInterruptSource(
		const InterruptSourceDescriptor& source)
	{
#if defined(KERNEL_ARCH_ARM64)
		if (!Initialized || GicDistributor == nullptr || source.Controller != Arm64ControllerType ||
			source.HardwareId < 32 || source.HardwareId >= GicInterruptCount ||
			source.Polarity != InterruptPolarity::ActiveHigh)
			return InterruptArchitectureStatus::InvalidParameters;
		BOOLEAN enabled = FALSE;
		if (QueryInterruptSource(source.HardwareId, &enabled) != InterruptArchitectureStatus::Success || enabled)
			return InterruptArchitectureStatus::InvalidParameters;
		const UINT32 registerIndex = source.HardwareId / 16;
		const UINT32 shift = (source.HardwareId % 16) * 2 + 1;
		const UINT32 bitMask = 1U << shift;
		volatile UINT32& configuration = GicDistributor[
			(GicDistributorConfigurationOffset / sizeof(UINT32)) + registerIndex];
		const UINT32 current = configuration;
		configuration = source.Trigger == InterruptTriggerMode::Edge
			? current | bitMask
			: current & ~bitMask;
		VmmArm64DataMemoryBarrier();
		return InterruptArchitectureStatus::Success;
#else
		(void)source;
		return InterruptArchitectureStatus::UnsupportedArchitecture;
#endif
	}

	InterruptArchitectureStatus InterruptArchitecture::QueryInterruptSource(UINT32 interruptId,
		BOOLEAN* enabled)
	{
		if (enabled == nullptr)
			return InterruptArchitectureStatus::InvalidParameters;
#if defined(KERNEL_ARCH_ARM64)
		if (!Initialized || GicDistributor == nullptr || interruptId >= GicInterruptCount)
			return InterruptArchitectureStatus::InvalidParameters;
		const UINT32 registerIndex = interruptId / 32;
		const UINT32 bitMask = 1U << (interruptId % 32);
		if (Arm64ControllerType == InterruptControllerType::ArmGicV2)
			*enabled = (GicDistributor[(GicV2DistributorEnableOffset / sizeof(UINT32)) + registerIndex] &
				bitMask) != 0;
		else if (Arm64ControllerType == InterruptControllerType::ArmGicV3)
		{
			if (interruptId < 32)
			{
				if (GicRedistributor == nullptr)
					return InterruptArchitectureStatus::UnsupportedArchitecture;
				*enabled = (GicRedistributor[GicRedistributorSgiEnableOffset / sizeof(UINT32)] & bitMask) != 0;
			}
			else
				*enabled = (GicDistributor[(GicV2DistributorEnableOffset / sizeof(UINT32)) + registerIndex] &
					bitMask) != 0;
		}
		else
			return InterruptArchitectureStatus::UnsupportedArchitecture;
		return InterruptArchitectureStatus::Success;
#else
		(void)interruptId;
		(void)enabled;
		return InterruptArchitectureStatus::UnsupportedArchitecture;
#endif
	}

	BOOLEAN InterruptArchitecture::IsInterruptInService(UINT32 vector)
	{
#if defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64)
		if (!Initialized || vector >= InterruptDispatcher::VectorCount || (!X2Apic && LocalApic == nullptr))
			return FALSE;
		const UINT32 registerIndex = vector / 32;
		const UINT32 registerBit = vector % 32;
		const UINT32 inService = X2Apic
			? static_cast<UINT32>(ReadModelSpecificRegister(0x810 + registerIndex))
			: ReadApicRegister(0x100 + registerIndex * 0x10);
		return (inService & (1U << registerBit)) != 0;
#else
		(void)vector;
		return FALSE;
#endif
	}

	InterruptArchitectureStatus InterruptArchitecture::MaskInterruptSource(UINT32 interruptId)
	{
#if defined(KERNEL_ARCH_ARM64)
		if (!Initialized || GicDistributor == nullptr || interruptId >= GicInterruptCount ||
			interruptId == Arm64VirtualTimerPpi)
			return InterruptArchitectureStatus::InvalidParameters;
		const UINT32 registerIndex = interruptId / 32;
		const UINT32 bitMask = 1U << (interruptId % 32);
		if (Arm64ControllerType == InterruptControllerType::ArmGicV2)
			GicDistributor[(GicV2DistributorDisableOffset / sizeof(UINT32)) + registerIndex] = bitMask;
		else if (Arm64ControllerType == InterruptControllerType::ArmGicV3)
		{
			if (interruptId < 32)
			{
				if (GicRedistributor == nullptr)
					return InterruptArchitectureStatus::UnsupportedArchitecture;
				GicRedistributor[GicRedistributorSgiDisableOffset / sizeof(UINT32)] = bitMask;
			}
			else
				GicDistributor[(GicDistributorDisableSpiOffset / sizeof(UINT32)) + registerIndex] = bitMask;
		}
		else
			return InterruptArchitectureStatus::UnsupportedArchitecture;
		VmmArm64DataMemoryBarrier();
		return InterruptArchitectureStatus::Success;
#elif defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64)
		(void)interruptId;
		return InterruptArchitectureStatus::UnsupportedArchitecture;
#else
		(void)interruptId;
		return InterruptArchitectureStatus::UnsupportedArchitecture;
#endif
	}

	InterruptArchitectureStatus InterruptArchitecture::GetPciMsiMessage(
		UINT8 vector,
		UINT64* messageAddress,
		UINT32* messageData)
	{
		if (messageAddress == nullptr || messageData == nullptr || vector < 32 || vector > 47)
			return InterruptArchitectureStatus::InvalidParameters;
#if defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64)
		if (!Initialized || (!X2Apic && LocalApic == nullptr) || LocalApicId > 0xFF)
			return InterruptArchitectureStatus::UnsupportedArchitecture;
		*messageAddress = 0xFEE00000ULL | (static_cast<UINT64>(LocalApicId) << 12);
		*messageData = vector;
		return InterruptArchitectureStatus::Success;
#else
		return InterruptArchitectureStatus::UnsupportedArchitecture;
#endif
	}

	InterruptArchitectureStatus InterruptArchitecture::StartPeriodicLocalTimer(UINT32 frequencyHz)
	{
#if defined(KERNEL_ARCH_X64)
		if (!Initialized || (!X2Apic && LocalApic == nullptr))
			return InterruptArchitectureStatus::UnsupportedArchitecture;
		if (LocalTimerRunning)
			return InterruptArchitectureStatus::TimerAlreadyRunning;
		if (frequencyHz == 0 || frequencyHz > 1000)
			return InterruptArchitectureStatus::InvalidTimerFrequency;

		const UINT64 interruptFlags = SaveAndDisableCpuInterrupts();
		WriteApicRegister(0x320, (1U << 16) | static_cast<UINT32>(LocalTimerVector));
		WriteApicRegister(0x3E0, 0x3);
		WriteApicRegister(0x380, 0xFFFFFFFFU);
		if (!WaitForPitChannel0Expiration())
		{
			WriteApicRegister(0x380, 0);
			RestoreCpuInterrupts(interruptFlags);
			return InterruptArchitectureStatus::TimerCalibrationFailed;
		}

		const UINT32 remainingCount = ReadApicRegister(0x390);
		const UINT64 elapsedCounts = 0xFFFFFFFFULL - remainingCount;
		WriteApicRegister(0x380, 0);
		if (elapsedCounts == 0)
		{
			RestoreCpuInterrupts(interruptFlags);
			return InterruptArchitectureStatus::TimerCalibrationFailed;
		}

		const UINT64 countsPerSecond = (elapsedCounts * 1193182ULL) / 11932ULL;
		const UINT64 initialCount = countsPerSecond / frequencyHz;
		if (initialCount == 0 || initialCount > 0xFFFFFFFFULL)
		{
			RestoreCpuInterrupts(interruptFlags);
			return InterruptArchitectureStatus::InvalidTimerFrequency;
		}

		LocalTimerTicks = 0;
		WriteApicRegister(0x320, (1U << 16) | (1U << 17) | static_cast<UINT32>(LocalTimerVector));
		WriteApicRegister(0x380, static_cast<UINT32>(initialCount));
		LocalTimerRunning = TRUE;
		WriteApicRegister(0x320, (1U << 17) | static_cast<UINT32>(LocalTimerVector));
		RestoreCpuInterrupts(interruptFlags);
		return InterruptArchitectureStatus::Success;
#elif defined(KERNEL_ARCH_ARM64)
		if (!Initialized || (Arm64ControllerType == InterruptControllerType::ArmGicV2
			? GicCpuInterface == nullptr : GicRedistributor == nullptr))
			return InterruptArchitectureStatus::UnsupportedArchitecture;
		if (LocalTimerRunning)
			return InterruptArchitectureStatus::TimerAlreadyRunning;
		if (frequencyHz == 0 || frequencyHz > 1000)
			return InterruptArchitectureStatus::InvalidTimerFrequency;

		const UINT64 counterFrequency = CpuReadArm64CounterFrequency();
		const UINT64 intervalCounts = counterFrequency / frequencyHz;
		if (counterFrequency == 0 || intervalCounts == 0 || intervalCounts > 0x7FFFFFFFULL)
			return InterruptArchitectureStatus::TimerCalibrationFailed;

		const UINT32 interruptFlags = SaveAndDisableCpuInterrupts();
		LocalTimerTicks = 0;
		LocalTimerIntervalCounts = intervalCounts;
		LocalTimerRunning = TRUE;
		Arm64ProgramVirtualTimer(intervalCounts);
		RestoreCpuInterrupts(interruptFlags);
		return InterruptArchitectureStatus::Success;
#else
		(void)frequencyHz;
		return InterruptArchitectureStatus::UnsupportedArchitecture;
#endif
	}

	InterruptArchitectureStatus InterruptArchitecture::StopPeriodicLocalTimer()
	{
#if defined(KERNEL_ARCH_X64)
		if (!LocalTimerRunning)
			return InterruptArchitectureStatus::TimerNotRunning;
		const UINT64 interruptFlags = SaveAndDisableCpuInterrupts();
		TimerCallback = nullptr;
		LocalTimerCallbackContext = nullptr;
		WriteApicRegister(0x320, (1U << 16) | static_cast<UINT32>(LocalTimerVector));
		WriteApicRegister(0x380, 0);
		LocalTimerRunning = FALSE;
		RestoreCpuInterrupts(interruptFlags);
		return InterruptArchitectureStatus::Success;
#elif defined(KERNEL_ARCH_ARM64)
		if (!LocalTimerRunning)
			return InterruptArchitectureStatus::TimerNotRunning;
		const UINT32 interruptFlags = SaveAndDisableCpuInterrupts();
		Arm64DisableVirtualTimer();
		TimerCallback = nullptr;
		LocalTimerCallbackContext = nullptr;
		LocalTimerRunning = FALSE;
		LocalTimerIntervalCounts = 0;
		RestoreCpuInterrupts(interruptFlags);
		return InterruptArchitectureStatus::Success;
#else
		return InterruptArchitectureStatus::UnsupportedArchitecture;
#endif
	}

	BOOLEAN InterruptArchitecture::DispatchLocalTimerInterrupt()
	{
		if (!LocalTimerRunning)
			return FALSE;
#if defined(KERNEL_ARCH_X64)
		LocalTimerInterruptHandler(0, nullptr, nullptr);
		return TRUE;
#elif defined(KERNEL_ARCH_ARM64)
		Arm64LocalTimerInterruptHandler(0, nullptr, nullptr);
		return TRUE;
#else
		return FALSE;
#endif
	}

	InterruptArchitectureStatus InterruptArchitecture::RegisterLocalTimerCallback(
		LocalTimerCallback callback, VOID_PTR context)
	{
		if (callback == nullptr)
			return InterruptArchitectureStatus::InvalidParameters;
#if defined(KERNEL_ARCH_X64)
		if (!LocalTimerRunning)
			return InterruptArchitectureStatus::TimerNotRunning;
		const UINT64 interruptFlags = SaveAndDisableCpuInterrupts();
		if (TimerCallback != nullptr)
		{
			RestoreCpuInterrupts(interruptFlags);
			return InterruptArchitectureStatus::TimerCallbackAlreadyRegistered;
		}
		LocalTimerCallbackContext = context;
		TimerCallback = callback;
		RestoreCpuInterrupts(interruptFlags);
		return InterruptArchitectureStatus::Success;
#elif defined(KERNEL_ARCH_ARM64)
		if (!LocalTimerRunning)
			return InterruptArchitectureStatus::TimerNotRunning;
		const UINT32 interruptFlags = SaveAndDisableCpuInterrupts();
		if (TimerCallback != nullptr)
		{
			RestoreCpuInterrupts(interruptFlags);
			return InterruptArchitectureStatus::TimerCallbackAlreadyRegistered;
		}
		LocalTimerCallbackContext = context;
		TimerCallback = callback;
		RestoreCpuInterrupts(interruptFlags);
		return InterruptArchitectureStatus::Success;
#else
		(void)context;
		return InterruptArchitectureStatus::UnsupportedArchitecture;
#endif
	}

	InterruptArchitectureStatus InterruptArchitecture::UnregisterLocalTimerCallback()
	{
#if defined(KERNEL_ARCH_X64)
		const UINT64 interruptFlags = SaveAndDisableCpuInterrupts();
		if (TimerCallback == nullptr)
		{
			RestoreCpuInterrupts(interruptFlags);
			return InterruptArchitectureStatus::TimerCallbackNotRegistered;
		}
		TimerCallback = nullptr;
		LocalTimerCallbackContext = nullptr;
		RestoreCpuInterrupts(interruptFlags);
		return InterruptArchitectureStatus::Success;
#elif defined(KERNEL_ARCH_ARM64)
		const UINT32 interruptFlags = SaveAndDisableCpuInterrupts();
		if (TimerCallback == nullptr)
		{
			RestoreCpuInterrupts(interruptFlags);
			return InterruptArchitectureStatus::TimerCallbackNotRegistered;
		}
		TimerCallback = nullptr;
		LocalTimerCallbackContext = nullptr;
		RestoreCpuInterrupts(interruptFlags);
		return InterruptArchitectureStatus::Success;
#else
		return InterruptArchitectureStatus::UnsupportedArchitecture;
#endif
	}

	InterruptArchitectureStatus InterruptArchitecture::ReadLocalTimerTicks(UINT64* ticks)
	{
		if (ticks == nullptr)
			return InterruptArchitectureStatus::InvalidParameters;
#if defined(KERNEL_ARCH_X64)
		if (!LocalTimerRunning)
			return InterruptArchitectureStatus::TimerNotRunning;
		*ticks = LocalTimerTicks;
		return InterruptArchitectureStatus::Success;
#elif defined(KERNEL_ARCH_ARM64)
		if (!LocalTimerRunning)
			return InterruptArchitectureStatus::TimerNotRunning;
		*ticks = LocalTimerTicks;
		return InterruptArchitectureStatus::Success;
#else
		return InterruptArchitectureStatus::UnsupportedArchitecture;
#endif
	}

	VOID InterruptArchitecture::EnableInterrupts()
	{
#if defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64)
		if (Initialized) EnableCpuInterrupts();
#elif defined(KERNEL_ARCH_ARM64)
		if (Initialized) Arm64EnableCpuInterrupts();
#endif
	}

	BOOLEAN InterruptArchitecture::IsLocalTimerInterrupt(UINT32 interruptId)
	{
#if defined(KERNEL_ARCH_ARM64)
		return interruptId == Arm64VirtualTimerPpi;
#else
		(void)interruptId;
		return FALSE;
#endif
	}

	VOID InterruptArchitecture::AcknowledgeInterrupt(UINT32 interruptId, UINT32 acknowledgeToken)
	{
#if defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64)
		(void)interruptId;
		(void)acknowledgeToken;
		if (X2Apic) WriteModelSpecificRegister(0x80B, 0);
		else if (LocalApic != nullptr) LocalApic[0xB0 / sizeof(UINT32)] = 0;
#elif defined(KERNEL_ARCH_ARM64)
		if (Initialized && interruptId < 1020 &&
			Arm64ControllerType == InterruptControllerType::ArmGicV2 && GicCpuInterface != nullptr)
			GicCpuInterface[GicV2CpuInterfaceEndOfInterruptOffset / sizeof(UINT32)] = acknowledgeToken;
		else if (Initialized && interruptId < 1020 &&
			Arm64ControllerType == InterruptControllerType::ArmGicV3)
			Arm64WriteIccEoir1El1(acknowledgeToken);
#else
		(void)interruptId;
		(void)acknowledgeToken;
#endif
	}

	InterruptArchitectureStatus InterruptArchitecture::ReadPendingInterrupt(UINT32* interruptId,
		UINT32* acknowledgeToken)
	{
		if (interruptId == nullptr || acknowledgeToken == nullptr)
			return InterruptArchitectureStatus::InvalidParameters;
#if defined(KERNEL_ARCH_ARM64)
		if (!Initialized)
			return InterruptArchitectureStatus::UnsupportedArchitecture;
		if (Arm64ControllerType == InterruptControllerType::ArmGicV2 && GicCpuInterface != nullptr)
		{
			const UINT32 token = GicCpuInterface[
				GicV2CpuInterfaceAcknowledgeOffset / sizeof(UINT32)];
			*acknowledgeToken = token;
			*interruptId = token & 0x3FF;
			return InterruptArchitectureStatus::Success;
		}
		if (Arm64ControllerType == InterruptControllerType::ArmGicV3)
		{
			const UINT32 token = Arm64ReadIccIar1El1();
			*acknowledgeToken = token;
			*interruptId = token & 0xFFFFFF;
			return InterruptArchitectureStatus::Success;
		}
#endif
		return InterruptArchitectureStatus::UnsupportedArchitecture;
	}

	InterruptControllerType InterruptArchitecture::GetControllerType()
	{
#if defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64)
		return Initialized ? InterruptControllerType::Apic : InterruptControllerType::Unknown;
#elif defined(KERNEL_ARCH_ARM64)
		return Initialized ? Arm64ControllerType : InterruptControllerType::Unknown;
#else
		return InterruptControllerType::Unknown;
#endif
	}

	BOOLEAN InterruptArchitecture::VerifyBspExceptionStack()
	{
#if defined(KERNEL_ARCH_ARM64)
		return Arm64BspExceptionStackReady && ValidateBspExceptionStack();
#else
		return FALSE;
#endif
	}

	BOOLEAN InterruptArchitecture::IsInitialized()
	{
#if defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64)
		return Initialized;
#elif defined(KERNEL_ARCH_ARM64)
		return Initialized;
#else
		return FALSE;
#endif
	}

	UINT8 InterruptArchitecture::GetExtendedStateFeatureMask()
	{
#if defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64)
		return ExtendedStateFeatures;
#else
		return 0;
#endif
	}

	InterruptArchitectureStatus InterruptArchitecture::GetCurrentLocalApicId(UINT32* apicId)
	{
		if (apicId == nullptr)
			return InterruptArchitectureStatus::InvalidParameters;
		*apicId = 0;
#if defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64)
		if (!Initialized || (!X2Apic && LocalApic == nullptr))
			return InterruptArchitectureStatus::UnsupportedArchitecture;
		*apicId = X2Apic
			? static_cast<UINT32>(ReadModelSpecificRegister(0x802))
			: ReadApicRegister(0x20) >> 24;
		return InterruptArchitectureStatus::Success;
#else
		return InterruptArchitectureStatus::UnsupportedArchitecture;
#endif
	}
}
