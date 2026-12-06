#include <System/Interrupts/InterruptArchitecture.h>
#include <System/Interrupts/InterruptDispatcher.h>
#include <System/Processes/ThreadManager.h>
#include <System/Synchronization/Preemption.h>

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

namespace Kernel::System::Interrupts
{
	InterruptArchitectureStatus InterruptArchitecture::Initialize()
	{
#if defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64)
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
#else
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

		if (InterruptDispatcher::RegisterHandler(LocalTimerVector, LocalTimerInterruptHandler, nullptr) !=
			InterruptStatus::Success)
		{
			RestoreCpuInterrupts(interruptFlags);
			return InterruptArchitectureStatus::LoadFailed;
		}

		LocalTimerTicks = 0;
		WriteApicRegister(0x320, (1U << 16) | (1U << 17) | static_cast<UINT32>(LocalTimerVector));
		WriteApicRegister(0x380, static_cast<UINT32>(initialCount));
		LocalTimerRunning = TRUE;
		WriteApicRegister(0x320, (1U << 17) | static_cast<UINT32>(LocalTimerVector));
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
		const InterruptStatus status = InterruptDispatcher::UnregisterHandler(LocalTimerVector);
		LocalTimerRunning = FALSE;
		RestoreCpuInterrupts(interruptFlags);
		return status == InterruptStatus::Success
			? InterruptArchitectureStatus::Success
			: InterruptArchitectureStatus::LoadFailed;
#else
		return InterruptArchitectureStatus::UnsupportedArchitecture;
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
#else
		return InterruptArchitectureStatus::UnsupportedArchitecture;
#endif
	}

	VOID InterruptArchitecture::EnableInterrupts()
	{
#if defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64)
		if (Initialized) EnableCpuInterrupts();
#endif
	}

	VOID InterruptArchitecture::AcknowledgeInterrupt()
	{
#if defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64)
		if (X2Apic) WriteModelSpecificRegister(0x80B, 0);
		else if (LocalApic != nullptr) LocalApic[0xB0 / sizeof(UINT32)] = 0;
#endif
	}

	BOOLEAN InterruptArchitecture::IsInitialized()
	{
#if defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64)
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
