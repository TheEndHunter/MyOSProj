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
extern "C" UINT64 CDECL Arm64ReadIccCtlrEl1();
extern "C" UINT64 CDECL Arm64ReadMpidr();
extern "C" void CDECL Arm64WriteIccSgi1rEl1(UINT64 value);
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
	constexpr UINT64 GicRedistributorVlpFrameSize = 0x40000;
	constexpr UINT64 GicRedistributorWakerOffset = 0x14;
	constexpr UINT64 GicRedistributorSgiGroupOffset = 0x10080;
	constexpr UINT64 GicRedistributorSgiEnableOffset = 0x10100;
	constexpr UINT64 GicRedistributorSgiDisableOffset = 0x10180;
	constexpr UINT64 GicRedistributorSgiPendingSetOffset = 0x10200;
	constexpr UINT64 GicRedistributorSgiPendingClearOffset = 0x10280;
	constexpr UINT64 GicRedistributorSgiActiveSetOffset = 0x10300;
	constexpr UINT64 GicRedistributorSgiPriorityOffset = 0x10400;
	constexpr UINT64 GicRedistributorControlOffset = 0x0;
	constexpr UINT64 GicDistributorControlOffset = 0x0;
	constexpr UINT64 GicDistributorTypeOffset = 0x4;
	constexpr UINT64 GicDistributorDisableSpiOffset = 0x180;
	constexpr UINT64 GicDistributorPeripheralId2Offset = 0xFFE8;
	constexpr UINT64 GicDistributorExtendedSpiGroupOffset = 0x1000;
	constexpr UINT64 GicDistributorExtendedSpiEnableOffset = 0x1200;
	constexpr UINT64 GicDistributorExtendedSpiDisableOffset = 0x1400;
	constexpr UINT64 GicDistributorExtendedSpiPriorityOffset = 0x2000;
	constexpr UINT64 GicDistributorExtendedSpiConfigurationOffset = 0x3000;
	constexpr UINT64 GicRedistributorExtendedPpiGroupOffset = 0x10080;
	constexpr UINT64 GicRedistributorExtendedPpiEnableOffset = 0x10100;
	constexpr UINT64 GicRedistributorExtendedPpiDisableOffset = 0x10180;
	constexpr UINT64 GicRedistributorExtendedPpiPriorityOffset = 0x10400;
	constexpr UINT64 GicRedistributorExtendedPpiConfigurationOffset = 0x10C00;
	constexpr UINT32 GicDistributorTypeExtendedSpi = 1u << 8;
	constexpr UINT32 GicDistributorTypeExtendedSpiRangeShift = 27;
	constexpr UINT32 GicRedistributorTypeVlpIs = 1u << 1;
	constexpr UINT32 GicRedistributorTypePpiNumberShift = 27;
	constexpr UINT32 GicStandardSpiFirst = 32;
	constexpr UINT32 GicStandardSpiLimitExclusive = 1020;
	constexpr UINT32 GicExtendedPpiFirst = 1056;
	constexpr UINT32 GicExtendedSpiFirst = 4096;
	constexpr UINT32 GicPhysicalIntidLimitExclusive = 5120;
	constexpr UINTN GicSupportedIntidBitmapSize = GicPhysicalIntidLimitExclusive / 8;
	constexpr UINT8 GicKernelPhysicalSourcePriority = 0x80;
	constexpr UINT64 GicV2DistributorGroupOffset = 0x80;
	constexpr UINT64 GicV2DistributorEnableOffset = 0x100;
	constexpr UINT64 GicV2DistributorDisableOffset = 0x180;
	constexpr UINT64 GicV2DistributorPendingSetOffset = 0x200;
	constexpr UINT64 GicV2DistributorPendingClearOffset = 0x280;
	constexpr UINT64 GicV2DistributorActiveSetOffset = 0x300;
	constexpr UINT64 GicV2DistributorPriorityOffset = 0x400;
	constexpr UINT64 GicDistributorConfigurationOffset = 0xC00;
	constexpr UINT64 GicV2DistributorSgiGenerateOffset = 0xF00;
	constexpr UINT32 GicV2SgiTargetListFilterSelf = 2U << 24;
	constexpr UINT64 GicV2CpuInterfaceControlOffset = 0x0;
	constexpr UINT32 GicV2CpuInterfaceAckControl = 1u << 2;
	constexpr UINT64 GicV2CpuInterfacePriorityMaskOffset = 0x4;
	constexpr UINT64 GicV2CpuInterfaceBinaryPointOffset = 0x8;
	constexpr UINT64 GicV2CpuInterfaceAcknowledgeOffset = 0xC;
	constexpr UINT64 GicV2CpuInterfaceEndOfInterruptOffset = 0x10;
	constexpr UINT32 GicDistributorEnableGroups = 0x7;
	constexpr UINT32 GicDistributorEnableGroup1NonSecure = 1u << 1;
		constexpr UINT32 GicDistributorDisableSecurity = 1u << 6;
		constexpr UINT32 GicDistributorAffinityRoutingSingleSecurityState = 1u << 4;
	constexpr UINT32 GicDistributorAffinityRoutingNonSecure = 1u << 5;
	constexpr UINT32 GicDistributorRegisterWritePending = 1u << 31;
	constexpr UINT32 GicRedistributorRegisterWritePending = 1u << 3;
	constexpr UINT32 GicRedistributorProcessorSleep = 1u << 1;
	constexpr UINT32 GicRedistributorChildrenAsleep = 1u << 2;

	BOOLEAN Initialized = FALSE;
	volatile UINT32* GicDistributor = nullptr;
	volatile UINT32* GicRedistributor = nullptr;
	volatile UINT32* GicCpuInterface = nullptr;
	UINT64 GicDistributorBaseAddress = 0;
	UINT64 GicDistributorRegionSize = 0;
	UINT64 GicRedistributorFrameBaseAddress = 0;
	UINT64 GicRedistributorFrameMappedSize = 0;
	UINT32 GicInterruptCount = 0;
	Kernel::System::Interrupts::Arm64GicCapabilities GicCapabilities{};
	UINT8 GicSupportedIntidBitmap[GicSupportedIntidBitmapSize]{};
	UINT8 GicConfiguredIntidBitmap[GicSupportedIntidBitmapSize]{};
	Kernel::System::Interrupts::InterruptControllerType Arm64ControllerType =
		Kernel::System::Interrupts::InterruptControllerType::Unknown;
	Kernel::Memory::KernelStack Arm64BspExceptionStack;
	BOOLEAN Arm64BspExceptionStackReady = FALSE;
	volatile UINT64 LocalTimerTicks = 0;
	#if defined(_DEBUG)
	volatile UINT32 GicSgiReadTokens[16]{};
	volatile UINT32 GicSgiCompletedTokens[16]{};
	volatile UINT64 GicSgiCompletionCounts[16]{};
	#endif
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
		Kernel::System::Boot::AcpiGicVersion FirmwareVersion =
			Kernel::System::Boot::AcpiGicVersion::Unknown;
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

	struct GicSourceRegisters
	{
		volatile UINT32* Group;
		volatile UINT32* Enable;
		volatile UINT32* Disable;
		volatile UINT32* Configuration;
		volatile UINT8* Priority;
		UINT32 BitMask;
		UINT32 ConfigurationEdgeMask;
	};

	enum class GicSourceProbeStatus : UINT8
	{
		Supported,
		Unsupported,
		MappingFailure
	};

	constexpr BOOLEAN CalculateGicRegisterOffset(UINT64 baseOffset, UINT64 index, UINT64 stride,
		UINT64* offset)
	{
		if (offset == nullptr || (stride != 0 && index >
			(static_cast<UINT64>(-1) - baseOffset) / stride))
			return FALSE;
		*offset = baseOffset + index * stride;
		return TRUE;
	}

	static_assert([]() constexpr
	{
		UINT64 offset = 0;
		return CalculateGicRegisterOffset(GicDistributorExtendedSpiEnableOffset, 31,
			sizeof(UINT32), &offset) && offset == 0x127C;
	}());
	static_assert([]() constexpr
	{
		UINT64 offset = 0;
		return CalculateGicRegisterOffset(GicDistributorExtendedSpiDisableOffset, 31,
			sizeof(UINT32), &offset) && offset == 0x147C;
	}());
	static_assert([]() constexpr
	{
		UINT64 offset = 0;
		return CalculateGicRegisterOffset(GicDistributorExtendedSpiConfigurationOffset, 63,
			sizeof(UINT32), &offset) && offset == 0x30FC;
	}());
	static_assert([]() constexpr
	{
		UINT64 offset = 0;
		return CalculateGicRegisterOffset(GicRedistributorExtendedPpiEnableOffset, 2,
			sizeof(UINT32), &offset) && offset == 0x10108;
	}());
	static_assert([]() constexpr
	{
		UINT64 offset = 0;
		return CalculateGicRegisterOffset(GicRedistributorExtendedPpiPriorityOffset, 95,
			sizeof(UINT8), &offset) && offset == 0x1045F;
	}());
	static_assert([]() constexpr
	{
		UINT64 offset = 0;
		return !CalculateGicRegisterOffset(static_cast<UINT64>(-1) - 2, 1,
			sizeof(UINT32), &offset);
	}());

	volatile UINT32* GetGicMmio32(BOOLEAN redistributor, UINT64 offset)
	{
		const UINT64 baseAddress = redistributor
			? GicRedistributorFrameBaseAddress : GicDistributorBaseAddress;
		const UINT64 regionSize = redistributor
			? GicRedistributorFrameMappedSize : GicDistributorRegionSize;
		if (!IsIdentityMappedRange(baseAddress, regionSize, offset, sizeof(UINT32)))
			return nullptr;
		return reinterpret_cast<volatile UINT32*>(static_cast<UINTN>(baseAddress + offset));
	}

	volatile UINT8* GetGicMmio8(BOOLEAN redistributor, UINT64 offset)
	{
		const UINT64 baseAddress = redistributor
			? GicRedistributorFrameBaseAddress : GicDistributorBaseAddress;
		const UINT64 regionSize = redistributor
			? GicRedistributorFrameMappedSize : GicDistributorRegionSize;
		if (!IsIdentityMappedRange(baseAddress, regionSize, offset, sizeof(UINT8)))
			return nullptr;
		return reinterpret_cast<volatile UINT8*>(static_cast<UINTN>(baseAddress + offset));
	}

	BOOLEAN TryGetGicSourceRegisters(UINT32 interruptId, GicSourceRegisters* registers)
	{
		if (registers == nullptr || interruptId < GicStandardSpiFirst ||
			!Kernel::System::Interrupts::IsValidGicPhysicalInterruptId(interruptId))
			return FALSE;

		BOOLEAN redistributor = FALSE;
		UINT32 relativeId = interruptId;
		UINT64 groupOffset = 0;
		UINT64 enableOffset = 0;
		UINT64 disableOffset = 0;
		UINT64 configurationOffset = 0;
		UINT64 priorityOffset = 0;
		UINT64 registerIndex = 0;
		UINT64 configurationIndex = 0;
		UINT64 priorityBase = 0;
		UINT32 configurationShift = 0;

		if (interruptId < GicStandardSpiLimitExclusive &&
			interruptId < GicCapabilities.StandardSpiLimitExclusive)
		{
			registerIndex = interruptId / 32;
			configurationIndex = interruptId / 16;
			configurationShift = (interruptId % 16) * 2 + 1;
			groupOffset = GicV2DistributorGroupOffset;
			enableOffset = GicV2DistributorEnableOffset;
			disableOffset = GicV2DistributorDisableOffset;
			configurationOffset = GicDistributorConfigurationOffset;
			priorityBase = GicV2DistributorPriorityOffset;
		}
		else if (interruptId >= GicExtendedPpiFirst &&
			interruptId < GicCapabilities.ExtendedPpiLimitExclusive)
		{
			redistributor = TRUE;
			relativeId = interruptId - 1024;
			registerIndex = relativeId / 32;
			configurationIndex = relativeId / 16;
			configurationShift = (relativeId % 16) * 2 + 1;
			groupOffset = GicRedistributorExtendedPpiGroupOffset;
			enableOffset = GicRedistributorExtendedPpiEnableOffset;
			disableOffset = GicRedistributorExtendedPpiDisableOffset;
			configurationOffset = GicRedistributorExtendedPpiConfigurationOffset;
			priorityBase = GicRedistributorExtendedPpiPriorityOffset;
		}
		else if (interruptId >= GicExtendedSpiFirst &&
			interruptId < GicCapabilities.ExtendedSpiLimitExclusive)
		{
			relativeId = interruptId - GicExtendedSpiFirst;
			registerIndex = relativeId / 32;
			configurationIndex = relativeId / 16;
			configurationShift = (relativeId % 16) * 2 + 1;
			groupOffset = GicDistributorExtendedSpiGroupOffset;
			enableOffset = GicDistributorExtendedSpiEnableOffset;
			disableOffset = GicDistributorExtendedSpiDisableOffset;
			configurationOffset = GicDistributorExtendedSpiConfigurationOffset;
			priorityBase = GicDistributorExtendedSpiPriorityOffset;
		}
		else
			return FALSE;

		UINT64 groupRegisterOffset = 0;
		UINT64 enableRegisterOffset = 0;
		UINT64 disableRegisterOffset = 0;
		UINT64 configurationRegisterOffset = 0;
		if (!CalculateGicRegisterOffset(groupOffset, registerIndex, sizeof(UINT32),
				&groupRegisterOffset) ||
			!CalculateGicRegisterOffset(enableOffset, registerIndex, sizeof(UINT32),
				&enableRegisterOffset) ||
			!CalculateGicRegisterOffset(disableOffset, registerIndex, sizeof(UINT32),
				&disableRegisterOffset) ||
			!CalculateGicRegisterOffset(configurationOffset, configurationIndex, sizeof(UINT32),
				&configurationRegisterOffset) ||
			!CalculateGicRegisterOffset(priorityBase, relativeId, sizeof(UINT8), &priorityOffset))
			return FALSE;

		registers->Group = GetGicMmio32(redistributor, groupRegisterOffset);
		registers->Enable = GetGicMmio32(redistributor, enableRegisterOffset);
		registers->Disable = GetGicMmio32(redistributor, disableRegisterOffset);
		registers->Configuration = GetGicMmio32(redistributor, configurationRegisterOffset);
		registers->Priority = GetGicMmio8(redistributor, priorityOffset);
		registers->BitMask = 1U << (relativeId % 32);
		registers->ConfigurationEdgeMask = 1U << configurationShift;
		return registers->Group != nullptr && registers->Enable != nullptr &&
			registers->Disable != nullptr && registers->Configuration != nullptr &&
			registers->Priority != nullptr;
	}

	GicSourceProbeStatus ProbeGicSource(UINT32 interruptId)
	{
		GicSourceRegisters registers{};
		if (!TryGetGicSourceRegisters(interruptId, &registers))
			return GicSourceProbeStatus::MappingFailure;

		const UINT8 priorityMask = static_cast<UINT8>(0xFFu <<
			(8 - GicCapabilities.PhysicalPriorityBits));
		const UINT32 originalGroup = *registers.Group;
		const UINT8 originalPriority = *registers.Priority & priorityMask;
		*registers.Disable = registers.BitMask;
		*registers.Group = originalGroup | registers.BitMask;
		*registers.Priority = GicKernelPhysicalSourcePriority;
		VmmArm64DataMemoryBarrier();
		const BOOLEAN supported = (*registers.Group & registers.BitMask) != 0 &&
			(*registers.Priority & priorityMask) ==
				(GicKernelPhysicalSourcePriority & priorityMask);

		const UINT32 currentGroup = *registers.Group;
		*registers.Group = (originalGroup & registers.BitMask) != 0
			? currentGroup | registers.BitMask : currentGroup & ~registers.BitMask;
		*registers.Priority = originalPriority;
		VmmArm64DataMemoryBarrier();
		if ((*registers.Group & registers.BitMask) != (originalGroup & registers.BitMask) ||
			(*registers.Priority & priorityMask) != originalPriority)
			return GicSourceProbeStatus::MappingFailure;
		return supported ? GicSourceProbeStatus::Supported : GicSourceProbeStatus::Unsupported;
	}

	void MarkGicSourceSupported(UINT32 interruptId)
	{
		GicSupportedIntidBitmap[interruptId / 8] |= static_cast<UINT8>(1U << (interruptId % 8));
	}

	void MarkGicSourceConfigured(UINT32 interruptId)
	{
		GicConfiguredIntidBitmap[interruptId / 8] |= static_cast<UINT8>(1U << (interruptId % 8));
	}

	BOOLEAN IsGicSourceMarkedSupported(UINT32 interruptId)
	{
		return interruptId < GicPhysicalIntidLimitExclusive &&
			(GicSupportedIntidBitmap[interruptId / 8] &
				static_cast<UINT8>(1U << (interruptId % 8))) != 0;
	}

	BOOLEAN IsGicSourceMarkedConfigured(UINT32 interruptId)
	{
		return interruptId < GicPhysicalIntidLimitExclusive &&
			(GicConfiguredIntidBitmap[interruptId / 8] &
				static_cast<UINT8>(1U << (interruptId % 8))) != 0;
	}

	BOOLEAN ProbeGicSourceRange(UINT32 firstId, UINT32 limitExclusive, UINT32* supportedCount)
	{
		if (supportedCount == nullptr)
			return FALSE;
		for (UINT32 interruptId = firstId; interruptId < limitExclusive; ++interruptId)
		{
			const GicSourceProbeStatus status = ProbeGicSource(interruptId);
			if (status == GicSourceProbeStatus::MappingFailure)
				return FALSE;
			if (status == GicSourceProbeStatus::Supported)
			{
				MarkGicSourceSupported(interruptId);
				++*supportedCount;
			}
		}
		return TRUE;
	}

	BOOLEAN DiscoverImplementedGicSources()
	{
		for (UINTN index = 0; index < GicSupportedIntidBitmapSize; ++index)
		{
			GicSupportedIntidBitmap[index] = 0;
			GicConfiguredIntidBitmap[index] = 0;
		}
		UINT32 supportedCount = 0;
		if (!ProbeGicSourceRange(GicStandardSpiFirst,
			GicCapabilities.StandardSpiLimitExclusive, &supportedCount))
			return FALSE;
		UINT32 extendedPpiCount = 0;
		if (GicCapabilities.ExtendedPpiAdvertised &&
			!ProbeGicSourceRange(GicExtendedPpiFirst,
				GicCapabilities.ExtendedPpiLimitExclusive, &extendedPpiCount))
			return FALSE;
		UINT32 extendedSpiCount = 0;
		if (GicCapabilities.ExtendedSpiAdvertised &&
			!ProbeGicSourceRange(GicExtendedSpiFirst,
				GicCapabilities.ExtendedSpiLimitExclusive, &extendedSpiCount))
			return FALSE;
		GicCapabilities.ExtendedPpiAccessible = extendedPpiCount != 0;
		GicCapabilities.ExtendedSpiAccessible = extendedSpiCount != 0;
		return TRUE;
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
		GicDistributor = nullptr;
		GicRedistributor = nullptr;
		GicCpuInterface = nullptr;
		GicDistributorBaseAddress = 0;
		GicDistributorRegionSize = 0;
		GicRedistributorFrameBaseAddress = 0;
		GicRedistributorFrameMappedSize = 0;
		GicInterruptCount = 0;
		GicCapabilities = {};
		for (UINTN index = 0; index < GicSupportedIntidBitmapSize; ++index)
		{
			GicSupportedIntidBitmap[index] = 0;
			GicConfiguredIntidBitmap[index] = 0;
		}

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
				fdtRegion.RedistributorBaseAddress, fdtRegion.RedistributorSize, u8"FDT",
				fdtRegion.Version == Kernel::System::Boot::DeviceTreeGicVersion::V2
					? Kernel::System::Boot::AcpiGicVersion::V2 : Kernel::System::Boot::AcpiGicVersion::V3 };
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
				acpiRegion.RedistributorBase, acpiRegion.RedistributorSize, u8"ACPI MADT",
				acpiRegion.Version };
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
			const UINT32 systemRegisterInterfaceEnabled = Arm64EnableGicSystemRegisters();
			if ((architectureRevision != 3 && architectureRevision != 4) ||
				systemRegisterInterfaceEnabled == 0)
			{
				GicDistributor = nullptr;
				GicCapabilities = {};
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
		GicDistributorBaseAddress = selectedRegion.DistributorBase;
		GicDistributorRegionSize = selectedRegion.DistributorSize;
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
			GicCapabilities.ArchitectureRevision = 2;
			GicCapabilities.FirmwareReportedVersion =
				static_cast<UINT8>(selectedRegion.FirmwareVersion);
			GicCapabilities.SecurityExtensionsEnabled = (distributorType & (1u << 10)) != 0;
			GicCapabilities.StandardSpiLimitExclusive = GicInterruptCount <
				GicStandardSpiLimitExclusive ? GicInterruptCount : GicStandardSpiLimitExclusive;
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
			GicCapabilities.NonSecureGroup1Enabled = TRUE;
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
			GicCapabilities.ArchitectureRevision = static_cast<UINT8>(architectureRevision);
			GicCapabilities.FirmwareReportedVersion =
				static_cast<UINT8>(selectedRegion.FirmwareVersion);
			GicCapabilities.SystemRegisterInterfaceEnabled = TRUE;
			const UINT64 cpuInterfaceControl = Arm64ReadIccCtlrEl1();
			GicCapabilities.PhysicalPriorityBits = static_cast<UINT8>(
				((cpuInterfaceControl >> 8) & 0x7) + 1);
			if (GicCapabilities.PhysicalPriorityBits < 4 ||
				GicCapabilities.PhysicalPriorityBits > 8)
			{
				WriteArm64GicInitializationDiagnostic(u8"[ARM64 GIC] unsupported physical priority width\r\n");
				GicDistributor = nullptr;
				GicCapabilities = {};
				RestoreCpuInterrupts(flags);
				return InterruptArchitectureStatus::UnsupportedArchitecture;
			}
			GicCapabilities.SecurityExtensionsEnabled =
			(GicDistributor[GicDistributorControlOffset / sizeof(UINT32)] &
				GicDistributorDisableSecurity) == 0;
			const UINT64 mpidr = Arm64ReadMpidr();
			const UINT32 processorAffinity = static_cast<UINT32>(
				(((mpidr >> 8) & 0xFF000000ULL) | (mpidr & 0x00FFFFFFULL)));
			UINT64 redistributorOffset = 0;
			UINT64 selectedRedistributorTyper = 0;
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
					selectedRedistributorTyper = typer;
					foundRedistributor = TRUE;
					break;
				}
				if ((typer & (1ULL << 4)) != 0)
					break;
				const UINT64 stride = (typer & GicRedistributorTypeVlpIs) != 0
					? GicRedistributorVlpFrameSize : GicRedistributorFrameSize;
				if (redistributorOffset > static_cast<UINT64>(-1) - stride)
					break;
				redistributorOffset += stride;
			}
			const UINT64 redistributorFrameSize =
				(selectedRedistributorTyper & GicRedistributorTypeVlpIs) != 0
					? GicRedistributorVlpFrameSize : GicRedistributorFrameSize;
			const UINT32 ppiNumber = static_cast<UINT32>(
				(selectedRedistributorTyper >> GicRedistributorTypePpiNumberShift) & 0x1F);
			if (ppiNumber == 1 || ppiNumber == 2)
			{
				GicCapabilities.ExtendedPpiAdvertised = TRUE;
				GicCapabilities.ExtendedPpiLimitExclusive = ppiNumber == 1 ? 1088 : 1120;
			}
			else if (ppiNumber > 2)
				WriteArm64GicInitializationDiagnostic(u8"[ARM64 GIC] reserved PPInum encoding; EPPIs disabled\r\n");
			UINT64 redistributorWakerOffset = 0;
			UINT64 timerPriorityOffset = 0;
			const BOOLEAN redistributorOffsetsValid =
				CalculateGicRegisterOffset(redistributorOffset, GicRedistributorWakerOffset, 1,
					&redistributorWakerOffset) &&
				CalculateGicRegisterOffset(redistributorOffset,
					GicRedistributorSgiPriorityOffset + Arm64VirtualTimerPpi, 1, &timerPriorityOffset);
			if (!foundRedistributor || !redistributorOffsetsValid ||
				!IsIdentityMappedRange(selectedRegion.RedistributorBase, selectedRegion.RedistributorSize,
					redistributorOffset, redistributorFrameSize) ||
				!IsIdentityMappedRange(selectedRegion.RedistributorBase, selectedRegion.RedistributorSize,
					redistributorWakerOffset, sizeof(UINT32)) ||
				!IsIdentityMappedRange(selectedRegion.RedistributorBase, selectedRegion.RedistributorSize,
					timerPriorityOffset, sizeof(UINT8)))
			{
				GicDistributor = nullptr;
				GicRedistributor = nullptr;
				RestoreCpuInterrupts(flags);
				return InterruptArchitectureStatus::LoadFailed;
			}
			GicRedistributorFrameBaseAddress = selectedRegion.RedistributorBase + redistributorOffset;
			GicRedistributorFrameMappedSize = redistributorFrameSize;
			GicCapabilities.ExtendedPpiAccessible = GicCapabilities.ExtendedPpiAdvertised;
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
			GicCapabilities.StandardSpiLimitExclusive = GicInterruptCount <
				GicStandardSpiLimitExclusive ? GicInterruptCount : GicStandardSpiLimitExclusive;
			GicCapabilities.ExtendedSpiAdvertised =
				(distributorType & GicDistributorTypeExtendedSpi) != 0;
			if (GicCapabilities.ExtendedSpiAdvertised)
			{
				const UINT32 extendedSpiRangeBlocks =
					((distributorType >> GicDistributorTypeExtendedSpiRangeShift) & 0x1F) + 1;
				UINT64 extendedSpiLimit = 0;
				if (!CalculateGicRegisterOffset(GicExtendedSpiFirst, extendedSpiRangeBlocks,
						32, &extendedSpiLimit) || extendedSpiLimit > GicPhysicalIntidLimitExclusive)
				{
					WriteArm64GicInitializationDiagnostic(u8"[ARM64 GIC] invalid ESPI range encoding\r\n");
					GicDistributor = nullptr;
					GicRedistributor = nullptr;
					RestoreCpuInterrupts(flags);
					return InterruptArchitectureStatus::UnsupportedArchitecture;
				}
				GicCapabilities.ExtendedSpiLimitExclusive = static_cast<UINT32>(extendedSpiLimit);
			}
			for (UINT32 block = 1; block < distributorLineBlocks; ++block)
				GicDistributor[(GicDistributorDisableSpiOffset / sizeof(UINT32)) + block] = 0xFFFFFFFF;

			UINT32 distributorControl = GicDistributor[GicDistributorControlOffset / sizeof(UINT32)];
			const UINT32 affinityRoutingMask = GicCapabilities.SecurityExtensionsEnabled
				? GicDistributorAffinityRoutingNonSecure
				: GicDistributorAffinityRoutingSingleSecurityState;
			distributorControl &= ~GicDistributorEnableGroups;
			distributorControl |= affinityRoutingMask;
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
			if ((GicDistributor[GicDistributorControlOffset / sizeof(UINT32)] &
				affinityRoutingMask) == 0)
			{
				WriteArm64GicInitializationDiagnostic(u8"[ARM64 GIC] affinity routing did not read back\r\n");
				GicDistributor = nullptr;
				GicRedistributor = nullptr;
				RestoreCpuInterrupts(flags);
				return InterruptArchitectureStatus::LoadFailed;
			}
			if (!DiscoverImplementedGicSources())
			{
				WriteArm64GicInitializationDiagnostic(u8"[ARM64 GIC] source capability probing failed\r\n");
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
			const UINT32 enabledDistributorControl =
				GicDistributor[GicDistributorControlOffset / sizeof(UINT32)];
			if ((enabledDistributorControl & GicDistributorRegisterWritePending) != 0 ||
				(enabledDistributorControl & GicDistributorEnableGroup1NonSecure) == 0)
			{
				GicDistributor = nullptr;
				GicRedistributor = nullptr;
				RestoreCpuInterrupts(flags);
				return InterruptArchitectureStatus::LoadFailed;
			}
			GicCapabilities.NonSecureGroup1Enabled = TRUE;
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
		if (selectedRegion.FirmwareVersion == Kernel::System::Boot::AcpiGicVersion::V4)
			WriteArm64GicInitializationDiagnostic(
				u8"[ARM64 GIC] ACPI MADT declares GICv4; using shared GICv3 physical path\r\n");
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
		if (!Initialized || GicDistributor == nullptr ||
			!IsValidGicPhysicalInterruptId(interruptId) || interruptId == Arm64VirtualTimerPpi)
			return InterruptArchitectureStatus::InvalidParameters;
		if (Arm64ControllerType == InterruptControllerType::ArmGicV2)
		{
			if (interruptId >= GicInterruptCount)
				return InterruptArchitectureStatus::InvalidParameters;
			const UINT32 registerIndex = interruptId / 32;
			GicDistributor[(GicV2DistributorEnableOffset / sizeof(UINT32)) + registerIndex] =
				1U << (interruptId % 32);
		}
		else if (Arm64ControllerType == InterruptControllerType::ArmGicV3)
		{
			if (interruptId < 32)
			{
				if (GicRedistributor == nullptr)
					return InterruptArchitectureStatus::UnsupportedArchitecture;
				GicRedistributor[GicRedistributorSgiEnableOffset / sizeof(UINT32)] =
					1U << (interruptId % 32);
			}
			else
			{
				if (!IsGicSourceMarkedConfigured(interruptId))
					return InterruptArchitectureStatus::UnsupportedArchitecture;
				GicSourceRegisters registers{};
				if (!TryGetGicSourceRegisters(interruptId, &registers))
					return InterruptArchitectureStatus::UnsupportedArchitecture;
				*registers.Enable = registers.BitMask;
			}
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
			!IsValidGicPhysicalInterruptId(source.HardwareId) ||
			source.Polarity != InterruptPolarity::ActiveHigh ||
			(source.Trigger != InterruptTriggerMode::Edge &&
				source.Trigger != InterruptTriggerMode::Level))
			return InterruptArchitectureStatus::InvalidParameters;
		if (source.HardwareId < 16)
		{
			if (source.Delivery != InterruptDeliveryType::GicSgi ||
				source.Trigger != InterruptTriggerMode::Edge)
				return InterruptArchitectureStatus::InvalidParameters;
			const BOOLEAN redistributor = Arm64ControllerType == InterruptControllerType::ArmGicV3;
			if (redistributor && GicRedistributor == nullptr)
				return InterruptArchitectureStatus::UnsupportedArchitecture;

			const UINT32 bitMask = 1U << source.HardwareId;
			const UINT64 pendingOffset = redistributor ? GicRedistributorSgiPendingSetOffset
				: GicV2DistributorPendingSetOffset;
			const UINT64 activeOffset = redistributor ? GicRedistributorSgiActiveSetOffset
				: GicV2DistributorActiveSetOffset;
			volatile UINT32* pending = GetGicMmio32(redistributor, pendingOffset);
			volatile UINT32* active = GetGicMmio32(redistributor, activeOffset);
			if (pending == nullptr || active == nullptr)
				return InterruptArchitectureStatus::UnsupportedArchitecture;
			if (((*pending & bitMask) != 0) || ((*active & bitMask) != 0))
				return InterruptArchitectureStatus::InvalidParameters;

			volatile UINT32* group = nullptr;
			volatile UINT8* priority = nullptr;
			BOOLEAN group1 = TRUE;
			if (Arm64ControllerType == InterruptControllerType::ArmGicV2)
			{
				group = GetGicMmio32(FALSE, GicV2DistributorGroupOffset);
				priority = GetGicMmio8(FALSE, GicV2DistributorPriorityOffset + source.HardwareId);
				group1 = (GicDistributor[GicDistributorControlOffset / sizeof(UINT32)] &
					GicDistributorEnableGroup1NonSecure) != 0;
			}
			else if (redistributor)
			{
				group = GetGicMmio32(TRUE, GicRedistributorSgiGroupOffset);
				priority = GetGicMmio8(TRUE, GicRedistributorSgiPriorityOffset + source.HardwareId);
			}
			else
				return InterruptArchitectureStatus::UnsupportedArchitecture;
			if (group == nullptr || priority == nullptr)
				return InterruptArchitectureStatus::UnsupportedArchitecture;

			const UINT32 originalGroup = *group;
			const UINT8 originalPriority = *priority;
			*group = group1 ? originalGroup | bitMask : originalGroup & ~bitMask;
			*priority = GicKernelPhysicalSourcePriority;
			VmmArm64DataMemoryBarrier();
			const BOOLEAN configured = ((*group & bitMask) != 0) == group1 &&
				*priority == GicKernelPhysicalSourcePriority;
			if (!configured)
			{
				*group = originalGroup;
				*priority = originalPriority;
				VmmArm64DataMemoryBarrier();
				return InterruptArchitectureStatus::UnsupportedArchitecture;
			}
			return InterruptArchitectureStatus::Success;
		}
		if (source.HardwareId < 32 || source.Delivery == InterruptDeliveryType::GicSgi)
			return InterruptArchitectureStatus::InvalidParameters;
		if (Arm64ControllerType == InterruptControllerType::ArmGicV2)
		{
			if (source.HardwareId >= GicInterruptCount)
				return InterruptArchitectureStatus::InvalidParameters;
			BOOLEAN enabled = FALSE;
			const auto queryStatus = QueryInterruptSource(source.HardwareId, &enabled);
			if (queryStatus != InterruptArchitectureStatus::Success)
				return queryStatus;
			if (enabled)
				return InterruptArchitectureStatus::InvalidParameters;
			const UINT32 registerIndex = source.HardwareId / 16;
			const UINT32 shift = (source.HardwareId % 16) * 2 + 1;
			const UINT32 bitMask = 1U << shift;
			volatile UINT32& configuration = GicDistributor[
				(GicDistributorConfigurationOffset / sizeof(UINT32)) + registerIndex];
			volatile UINT32& group = GicDistributor[
				(GicV2DistributorGroupOffset / sizeof(UINT32)) + source.HardwareId / 32];
			volatile UINT8* priority = GetGicMmio8(FALSE,
				GicV2DistributorPriorityOffset + source.HardwareId);
			if (priority == nullptr)
				return InterruptArchitectureStatus::UnsupportedArchitecture;
			const UINT32 originalConfiguration = configuration;
			const UINT32 originalGroup = group;
			const UINT8 originalPriority = *priority;
			const UINT32 configurationValue = source.Trigger == InterruptTriggerMode::Edge
				? originalConfiguration | bitMask : originalConfiguration & ~bitMask;
			const UINT32 sourceMask = 1U << (source.HardwareId % 32);
			const BOOLEAN group1 = (GicDistributor[GicDistributorControlOffset / sizeof(UINT32)] &
				GicDistributorEnableGroup1NonSecure) != 0;
			configuration = configurationValue;
			group = group1 ? originalGroup | sourceMask : originalGroup & ~sourceMask;
			*priority = GicKernelPhysicalSourcePriority;
			VmmArm64DataMemoryBarrier();
			const BOOLEAN configured =
				((group & sourceMask) != 0) == group1 &&
				((*priority) == GicKernelPhysicalSourcePriority) &&
				((configuration & bitMask) != 0) == (source.Trigger == InterruptTriggerMode::Edge);
			if (!configured)
			{
				configuration = originalConfiguration;
				group = originalGroup;
				*priority = originalPriority;
				VmmArm64DataMemoryBarrier();
				return InterruptArchitectureStatus::UnsupportedArchitecture;
			}
			return InterruptArchitectureStatus::Success;
		}
		if (Arm64ControllerType != InterruptControllerType::ArmGicV3)
			return InterruptArchitectureStatus::UnsupportedArchitecture;
		if (!IsGicSourceMarkedSupported(source.HardwareId))
			return InterruptArchitectureStatus::UnsupportedArchitecture;
		GicSourceRegisters registers{};
		if (!TryGetGicSourceRegisters(source.HardwareId, &registers))
			return InterruptArchitectureStatus::UnsupportedArchitecture;
		if ((*registers.Enable & registers.BitMask) != 0)
			return InterruptArchitectureStatus::InvalidParameters;

		const UINT32 originalGroup = *registers.Group;
		const UINT32 originalConfiguration = *registers.Configuration;
		const UINT8 priorityMask = static_cast<UINT8>(0xFFu <<
			(8 - GicCapabilities.PhysicalPriorityBits));
		const UINT8 originalPriority = *registers.Priority;
		const UINT32 configuration = source.Trigger == InterruptTriggerMode::Edge
			? originalConfiguration | registers.ConfigurationEdgeMask
			: originalConfiguration & ~registers.ConfigurationEdgeMask;
		*registers.Group = originalGroup | registers.BitMask;
		*registers.Configuration = configuration;
		*registers.Priority = GicKernelPhysicalSourcePriority;
		VmmArm64DataMemoryBarrier();
		const BOOLEAN configured = (*registers.Group & registers.BitMask) != 0 &&
			((*registers.Configuration & registers.ConfigurationEdgeMask) != 0) ==
				(source.Trigger == InterruptTriggerMode::Edge) &&
			(*registers.Priority & priorityMask) ==
				(GicKernelPhysicalSourcePriority & priorityMask);
		if (!configured)
		{
			*registers.Group = originalGroup;
			*registers.Configuration = originalConfiguration;
			*registers.Priority = originalPriority;
			VmmArm64DataMemoryBarrier();
			return InterruptArchitectureStatus::UnsupportedArchitecture;
		}
		MarkGicSourceConfigured(source.HardwareId);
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
		if (!Initialized)
			return InterruptArchitectureStatus::UnsupportedArchitecture;
		if (!IsValidGicPhysicalInterruptId(interruptId))
			return InterruptArchitectureStatus::InvalidParameters;
		if (Arm64ControllerType == InterruptControllerType::ArmGicV2)
		{
			if (interruptId >= GicInterruptCount ||
				interruptId >= GicCapabilities.StandardSpiLimitExclusive)
				return InterruptArchitectureStatus::UnsupportedArchitecture;
			volatile UINT32* enable = GetGicMmio32(FALSE,
				GicV2DistributorEnableOffset + (interruptId / 32) * sizeof(UINT32));
			if (enable == nullptr)
				return InterruptArchitectureStatus::UnsupportedArchitecture;
			*enabled = (*enable & (1U << (interruptId % 32))) != 0;
			return InterruptArchitectureStatus::Success;
		}
		if (Arm64ControllerType == InterruptControllerType::ArmGicV3)
		{
			if (interruptId < 32)
			{
				if (GicRedistributor == nullptr)
					return InterruptArchitectureStatus::UnsupportedArchitecture;
				volatile UINT32* enable = GetGicMmio32(TRUE, GicRedistributorSgiEnableOffset);
				if (enable == nullptr)
					return InterruptArchitectureStatus::UnsupportedArchitecture;
				*enabled = (*enable & (1U << interruptId)) != 0;
				return InterruptArchitectureStatus::Success;
			}
			if (!IsGicSourceMarkedSupported(interruptId))
				return InterruptArchitectureStatus::UnsupportedArchitecture;
			GicSourceRegisters registers{};
			if (!TryGetGicSourceRegisters(interruptId, &registers))
				return InterruptArchitectureStatus::UnsupportedArchitecture;
			*enabled = (*registers.Enable & registers.BitMask) != 0;
			return InterruptArchitectureStatus::Success;
		}
#endif
		return InterruptArchitectureStatus::UnsupportedArchitecture;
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
		if (!Initialized || GicDistributor == nullptr ||
			!IsValidGicPhysicalInterruptId(interruptId) || interruptId == Arm64VirtualTimerPpi)
			return InterruptArchitectureStatus::InvalidParameters;
		if (Arm64ControllerType == InterruptControllerType::ArmGicV2)
		{
			if (interruptId >= GicInterruptCount)
				return InterruptArchitectureStatus::InvalidParameters;
			const UINT32 registerIndex = interruptId / 32;
			GicDistributor[(GicV2DistributorDisableOffset / sizeof(UINT32)) + registerIndex] =
				1U << (interruptId % 32);
		}
		else if (Arm64ControllerType == InterruptControllerType::ArmGicV3)
		{
			if (interruptId < 32)
			{
				if (GicRedistributor == nullptr)
					return InterruptArchitectureStatus::UnsupportedArchitecture;
				GicRedistributor[GicRedistributorSgiDisableOffset / sizeof(UINT32)] =
					1U << (interruptId % 32);
			}
			else
			{
				if (!IsGicSourceMarkedSupported(interruptId))
					return InterruptArchitectureStatus::UnsupportedArchitecture;
				GicSourceRegisters registers{};
				if (!TryGetGicSourceRegisters(interruptId, &registers))
					return InterruptArchitectureStatus::UnsupportedArchitecture;
				*registers.Disable = registers.BitMask;
			}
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

	InterruptArchitectureStatus InterruptArchitecture::GetArm64GicCapabilities(
		Arm64GicCapabilities* capabilities)
	{
		if (capabilities == nullptr)
			return InterruptArchitectureStatus::InvalidParameters;
#if defined(KERNEL_ARCH_ARM64)
		if (!Initialized || (Arm64ControllerType != InterruptControllerType::ArmGicV2 &&
			Arm64ControllerType != InterruptControllerType::ArmGicV3))
			return InterruptArchitectureStatus::UnsupportedArchitecture;
		*capabilities = GicCapabilities;
		return InterruptArchitectureStatus::Success;
#else
		(void)capabilities;
		return InterruptArchitectureStatus::UnsupportedArchitecture;
#endif
	}

	InterruptArchitectureStatus InterruptArchitecture::IsInterruptSourceSupported(UINT32 interruptId)
	{
#if defined(KERNEL_ARCH_ARM64)
		if (!Initialized || GicDistributor == nullptr)
			return InterruptArchitectureStatus::UnsupportedArchitecture;
		if (!IsValidGicPhysicalInterruptId(interruptId))
			return InterruptArchitectureStatus::InvalidParameters;
		if (interruptId < GicStandardSpiFirst)
			return InterruptArchitectureStatus::Success;
		if (Arm64ControllerType == InterruptControllerType::ArmGicV2)
			return interruptId < GicCapabilities.StandardSpiLimitExclusive
				? InterruptArchitectureStatus::Success
				: InterruptArchitectureStatus::UnsupportedArchitecture;
		if (Arm64ControllerType == InterruptControllerType::ArmGicV3)
			return IsGicSourceMarkedSupported(interruptId)
				? InterruptArchitectureStatus::Success
				: InterruptArchitectureStatus::UnsupportedArchitecture;
		return InterruptArchitectureStatus::UnsupportedArchitecture;
#else
		(void)interruptId;
		return InterruptArchitectureStatus::UnsupportedArchitecture;
#endif
	}

	InterruptArchitectureStatus InterruptArchitecture::GenerateSelfDirectedSgi(UINT32 interruptId)
	{
#if defined(KERNEL_ARCH_ARM64)
		if (!Initialized || interruptId >= 16 ||
			(Arm64ControllerType != InterruptControllerType::ArmGicV2 &&
				Arm64ControllerType != InterruptControllerType::ArmGicV3))
			return InterruptArchitectureStatus::InvalidParameters;

		UINTN vector = 0;
		InterruptSourceDescriptor source{};
		if (!InterruptDispatcher::FindVectorForHardwareSource(interruptId, &vector) ||
			!InterruptDispatcher::GetSourceDescriptor(vector, &source) ||
			source.Delivery != InterruptDeliveryType::GicSgi || source.HardwareId != interruptId)
			return InterruptArchitectureStatus::InvalidParameters;
		if (Arm64ControllerType == InterruptControllerType::ArmGicV2)
		{
			volatile UINT32* generate = GetGicMmio32(FALSE, GicV2DistributorSgiGenerateOffset);
			if (generate == nullptr || interruptId >= GicInterruptCount)
				return InterruptArchitectureStatus::UnsupportedArchitecture;
			*generate = GicV2SgiTargetListFilterSelf | interruptId;
			VmmArm64DataMemoryBarrier();
			return InterruptArchitectureStatus::Success;
		}

		if (GicRedistributor == nullptr || !GicCapabilities.SystemRegisterInterfaceEnabled)
			return InterruptArchitectureStatus::UnsupportedArchitecture;
		const UINT64 mpidr = Arm64ReadMpidr();
		const UINT64 aff0 = mpidr & 0xFF;
		const UINT64 sgi1r =
			(((mpidr >> 32) & 0xFF) << 48) |
			((aff0 >> 4) << 44) |
			(((mpidr >> 16) & 0xFF) << 32) |
			(static_cast<UINT64>(interruptId) << 24) |
			(((mpidr >> 8) & 0xFF) << 16) |
			(1ULL << (aff0 & 0xF));
		Arm64WriteIccSgi1rEl1(sgi1r);
		return InterruptArchitectureStatus::Success;
#else
		(void)interruptId;
		return InterruptArchitectureStatus::UnsupportedArchitecture;
#endif
	}

#if defined(_DEBUG) && defined(KERNEL_ARCH_ARM64)
	InterruptArchitectureStatus InterruptArchitecture::CaptureGicInterruptSourceStateForTesting(
		UINT32 hardwareId, Arm64GicInterruptSourceState* state)
	{
		if (state == nullptr || !Initialized || GicDistributor == nullptr ||
			(hardwareId >= 16 && (hardwareId < GicStandardSpiFirst || hardwareId >= GicStandardSpiLimitExclusive)) ||
			!IsValidGicPhysicalInterruptId(hardwareId))
			return InterruptArchitectureStatus::InvalidParameters;
		if (Arm64ControllerType == InterruptControllerType::ArmGicV2 &&
			(hardwareId >= GicInterruptCount || hardwareId >= GicCapabilities.StandardSpiLimitExclusive))
			return InterruptArchitectureStatus::UnsupportedArchitecture;
		if (Arm64ControllerType == InterruptControllerType::ArmGicV3 &&
			hardwareId >= GicStandardSpiFirst && !IsGicSourceMarkedSupported(hardwareId))
			return InterruptArchitectureStatus::UnsupportedArchitecture;

		const BOOLEAN redistributor = hardwareId < 16 &&
			Arm64ControllerType == InterruptControllerType::ArmGicV3;
		if (redistributor && GicRedistributor == nullptr)
			return InterruptArchitectureStatus::UnsupportedArchitecture;
		const UINT64 groupOffset = redistributor ? GicRedistributorSgiGroupOffset
			: GicV2DistributorGroupOffset;
		const UINT64 enableOffset = redistributor ? GicRedistributorSgiEnableOffset
			: GicV2DistributorEnableOffset;
		const UINT64 pendingOffset = redistributor ? GicRedistributorSgiPendingSetOffset : 0x200;
		const UINT64 activeOffset = redistributor ? GicRedistributorSgiActiveSetOffset : 0x300;
		const UINT64 priorityOffset = redistributor ? GicRedistributorSgiPriorityOffset
			: GicV2DistributorPriorityOffset;
		const UINT32 registerIndex = hardwareId / 32;
		volatile UINT32* group = GetGicMmio32(redistributor,
			groupOffset + registerIndex * sizeof(UINT32));
		volatile UINT32* enable = GetGicMmio32(redistributor,
			enableOffset + registerIndex * sizeof(UINT32));
		volatile UINT32* pending = GetGicMmio32(redistributor,
			pendingOffset + registerIndex * sizeof(UINT32));
		volatile UINT32* active = GetGicMmio32(redistributor,
			activeOffset + registerIndex * sizeof(UINT32));
		volatile UINT8* priority = GetGicMmio8(redistributor, priorityOffset + hardwareId);
		volatile UINT32* configuration = nullptr;
		if (hardwareId >= GicStandardSpiFirst)
			configuration = GetGicMmio32(FALSE, GicDistributorConfigurationOffset +
				(hardwareId / 16) * sizeof(UINT32));
		if (group == nullptr || enable == nullptr || pending == nullptr || active == nullptr ||
			priority == nullptr || (hardwareId >= GicStandardSpiFirst && configuration == nullptr))
			return InterruptArchitectureStatus::UnsupportedArchitecture;

		const UINT32 mask = 1U << (hardwareId % 32);
		state->HardwareId = hardwareId;
		state->GroupRegister = *group;
		state->ConfigurationRegister = configuration == nullptr ? 0 : *configuration;
		state->Priority = *priority;
		state->Enabled = (*enable & mask) != 0;
		state->Pending = (*pending & mask) != 0;
		state->Active = (*active & mask) != 0;
		return InterruptArchitectureStatus::Success;
	}

	InterruptArchitectureStatus InterruptArchitecture::RestoreGicInterruptSourceStateForTesting(
		const Arm64GicInterruptSourceState& state)
	{
		if (state.Active)
			return InterruptArchitectureStatus::InvalidParameters;
		Arm64GicInterruptSourceState current{};
		const auto captureStatus = CaptureGicInterruptSourceStateForTesting(state.HardwareId, &current);
		if (captureStatus != InterruptArchitectureStatus::Success)
			return captureStatus;
		if (current.Active)
			return InterruptArchitectureStatus::InvalidParameters;
		const auto maskStatus = MaskInterruptSource(state.HardwareId);
		if (maskStatus != InterruptArchitectureStatus::Success)
			return maskStatus;

		const BOOLEAN redistributor = state.HardwareId < 16 &&
			Arm64ControllerType == InterruptControllerType::ArmGicV3;
		const UINT64 groupOffset = redistributor ? GicRedistributorSgiGroupOffset
			: GicV2DistributorGroupOffset;
		const UINT64 priorityOffset = redistributor ? GicRedistributorSgiPriorityOffset
			: GicV2DistributorPriorityOffset;
		const UINT64 pendingSetOffset = redistributor ? GicRedistributorSgiPendingSetOffset : 0x200;
		const UINT64 pendingClearOffset = redistributor ? GicRedistributorSgiPendingClearOffset
			: GicV2DistributorPendingClearOffset;
		const UINT32 registerIndex = state.HardwareId / 32;
		volatile UINT32* group = GetGicMmio32(redistributor,
			groupOffset + registerIndex * sizeof(UINT32));
		volatile UINT8* priority = GetGicMmio8(redistributor, priorityOffset + state.HardwareId);
		volatile UINT32* pendingSet = GetGicMmio32(redistributor,
			pendingSetOffset + registerIndex * sizeof(UINT32));
		volatile UINT32* pendingClear = GetGicMmio32(redistributor,
			pendingClearOffset + registerIndex * sizeof(UINT32));
		volatile UINT32* configuration = nullptr;
		if (state.HardwareId >= GicStandardSpiFirst)
			configuration = GetGicMmio32(FALSE, GicDistributorConfigurationOffset +
				(state.HardwareId / 16) * sizeof(UINT32));
		if (group == nullptr || priority == nullptr || pendingSet == nullptr || pendingClear == nullptr ||
			(state.HardwareId >= GicStandardSpiFirst && configuration == nullptr))
			return InterruptArchitectureStatus::UnsupportedArchitecture;

		const UINT32 bit = 1U << (state.HardwareId % 32);
		*group = (state.GroupRegister & bit) != 0 ? *group | bit : *group & ~bit;
		*priority = state.Priority;
		if (configuration != nullptr)
		{
			const UINT32 shift = (state.HardwareId % 16) * 2;
			const UINT32 fieldMask = 3U << shift;
			*configuration = (*configuration & ~fieldMask) |
				(state.ConfigurationRegister & fieldMask);
		}
		if (state.Pending)
			*pendingSet = bit;
		else
			*pendingClear = bit;
		VmmArm64DataMemoryBarrier();
		if (state.Enabled)
		{
			const auto unmaskStatus = UnmaskInterruptSource(state.HardwareId);
			if (unmaskStatus != InterruptArchitectureStatus::Success)
				return unmaskStatus;
		}
		Arm64GicInterruptSourceState restored{};
		const auto verifyStatus = CaptureGicInterruptSourceStateForTesting(state.HardwareId, &restored);
		if (verifyStatus != InterruptArchitectureStatus::Success || restored.Active != state.Active ||
			restored.Pending != state.Pending || restored.Enabled != state.Enabled ||
			((restored.GroupRegister ^ state.GroupRegister) & bit) != 0 ||
			restored.Priority != state.Priority ||
			(state.HardwareId >= GicStandardSpiFirst &&
				((restored.ConfigurationRegister ^ state.ConfigurationRegister) &
					(3U << ((state.HardwareId % 16) * 2))) != 0))
			return InterruptArchitectureStatus::UnsupportedArchitecture;
		return InterruptArchitectureStatus::Success;
	}

	BOOLEAN InterruptArchitecture::GetGicSgiCompletionEvidenceForTesting(UINT32 interruptId,
		Arm64GicSgiCompletionEvidence* evidence)
	{
		if (interruptId >= 16 || evidence == nullptr || !Initialized)
			return FALSE;
		evidence->ReadToken = GicSgiReadTokens[interruptId];
		evidence->CompletedToken = GicSgiCompletedTokens[interruptId];
		evidence->CompletionCount = GicSgiCompletionCounts[interruptId];
		return TRUE;
	}
#endif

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
		if (Initialized && IsValidGicPhysicalInterruptId(interruptId) &&
			Arm64ControllerType == InterruptControllerType::ArmGicV2 && GicCpuInterface != nullptr)
		{
			GicCpuInterface[GicV2CpuInterfaceEndOfInterruptOffset / sizeof(UINT32)] = acknowledgeToken;
		#if defined(_DEBUG)
			if (interruptId < 16)
			{
				GicSgiCompletedTokens[interruptId] = acknowledgeToken;
				GicSgiCompletionCounts[interruptId] = GicSgiCompletionCounts[interruptId] + 1;
			}
		#endif
		}
		else if (Initialized && IsValidGicPhysicalInterruptId(interruptId) &&
			Arm64ControllerType == InterruptControllerType::ArmGicV3)
		{
			Arm64WriteIccEoir1El1(acknowledgeToken);
		#if defined(_DEBUG)
			if (interruptId < 16)
			{
				GicSgiCompletedTokens[interruptId] = acknowledgeToken;
				GicSgiCompletionCounts[interruptId] = GicSgiCompletionCounts[interruptId] + 1;
			}
		#endif
		}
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
		#if defined(_DEBUG)
			if (*interruptId < 16)
				GicSgiReadTokens[*interruptId] = token;
		#endif
			return InterruptArchitectureStatus::Success;
		}
		if (Arm64ControllerType == InterruptControllerType::ArmGicV3)
		{
			const UINT32 token = Arm64ReadIccIar1El1();
			*acknowledgeToken = token;
			*interruptId = token & 0xFFFFFF;
		#if defined(_DEBUG)
			if (*interruptId < 16)
				GicSgiReadTokens[*interruptId] = token;
		#endif
			return InterruptArchitectureStatus::Success;
		}
#endif
		return InterruptArchitectureStatus::UnsupportedArchitecture;
	}

	InterruptControllerType InterruptArchitecture::GetControllerType()
	{
#if defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64)
		return Initialized ? (X2Apic ? InterruptControllerType::X2Apic :
			InterruptControllerType::XApic) : InterruptControllerType::Unknown;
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
