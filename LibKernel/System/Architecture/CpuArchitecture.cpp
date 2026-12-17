#include <System\Architecture\CpuArchitecture.h>
#include <System\Synchronization\Preemption.h>
#if defined(KERNEL_ARCH_X64)
#include <System\MemoryManagement\GDT\GDT.h>
#endif

#if defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64)
#include <intrin.h>
#endif

#if defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
extern "C" VOID CDECL CpuWaitForInterrupt();
extern "C" [[noreturn]] VOID CDECL CpuHaltForever();
#endif
#if defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
extern "C" UINT32 CDECL SaveAndDisableCpuInterrupts();
extern "C" void CDECL RestoreCpuInterrupts(UINT32 flags);
#endif
#if defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64)
extern "C" void CDECL CpuEnableInterruptsAndWait();
#endif
#if defined(KERNEL_ARCH_X64)
extern "C" UINT64 CDECL ReadCpuFlagsX64();
extern "C" UINT64 CDECL CalibrateInvariantTscFrequency();
extern "C" void CDECL SwitchCpuContextX64(Kernel::System::Architecture::CpuContextX64* outgoing,
	const Kernel::System::Architecture::CpuContextX64* incoming);
extern "C" void CDECL CpuContextEntryTrampolineX64();
extern "C" [[noreturn]] void CDECL CpuContextReturnTrapX64();
#endif
#if defined(KERNEL_ARCH_ARM64)
extern "C" UINT32 CDECL CpuEnableArm64ContextState();
extern "C" UINT64 CDECL CpuReadArm64Daif();
extern "C" UINT64 CDECL CpuReadArm64Counter();
extern "C" UINT64 CDECL CpuReadArm64CounterFrequency();
extern "C" void CDECL SwitchCpuContextARM64(
	Kernel::System::Architecture::CpuContextARM64* outgoing,
	const Kernel::System::Architecture::CpuContextARM64* incoming);
extern "C" void CDECL CpuContextEntryTrampolineARM64();
extern "C" [[noreturn]] void CDECL CpuContextReturnTrapARM64();
#endif

namespace
{
#if defined(KERNEL_ARCH_X64)
	UINT64 ValidatedTscFrequencyHz = 0;
	BOOLEAN TscFrequencyValidationComplete = FALSE;
	BOOLEAN BootstrapCpuLocalInitialized = FALSE;
#endif
}

namespace Kernel::System::Architecture
{
	CpuArchitectureStatus CpuArchitecture::InitializeBootstrapCpuLocal()
	{
#if defined(KERNEL_ARCH_X64) && defined(_MSC_VER) && defined(_M_X64)
		if (BootstrapCpuLocalInitialized)
			return CpuArchitectureStatus::Success;

		auto& anchor = Kernel::System::Synchronization::Preemption::BootstrapCpuLocalAnchor;
		auto& source = Kernel::System::Synchronization::Preemption::BootstrapCpuState;
		const UINTN anchorAddress = reinterpret_cast<UINTN>(&anchor);
		anchor.Self = static_cast<UINT64>(anchorAddress);
		Kernel::System::Synchronization::Preemption::Detail::CopyState(anchor.State, source);
		const CpuArchitectureStatus status = SetKernelCpuLocalAnchor(&anchor);
		if (status == CpuArchitectureStatus::Success)
			BootstrapCpuLocalInitialized = TRUE;
		return status;
#else
		return CpuArchitectureStatus::UnsupportedArchitecture;
#endif
	}

	CpuArchitectureStatus CpuArchitecture::SetKernelCpuLocalAnchor(VOID_PTR anchor)
	{
#if defined(KERNEL_ARCH_X64) && defined(_MSC_VER) && defined(_M_X64)
		if (anchor == nullptr || (reinterpret_cast<UINTN>(anchor) & 0x07) != 0)
			return CpuArchitectureStatus::InvalidParameters;
		const UINTN anchorAddress = reinterpret_cast<UINTN>(anchor);
		if (static_cast<Kernel::System::Synchronization::Preemption::CpuLocalAnchor*>(anchor)->Self !=
			static_cast<UINT64>(anchorAddress))
			return CpuArchitectureStatus::InvalidParameters;
		__writemsr(0xC0000101, static_cast<UINT64>(anchorAddress));
		return CpuArchitectureStatus::Success;
#else
		(void)anchor;
		return CpuArchitectureStatus::UnsupportedArchitecture;
#endif
	}

	CpuArchitectureStatus CpuArchitecture::WaitForInterrupt()
	{
#if defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
		CpuWaitForInterrupt();
		return CpuArchitectureStatus::Success;
#else
		return CpuArchitectureStatus::UnsupportedArchitecture;
#endif
	}

	CpuArchitectureStatus CpuArchitecture::ReadMonotonicTicks(UINT64* ticks)
	{
		if (ticks == nullptr)
			return CpuArchitectureStatus::InvalidParameters;
		*ticks = 0;

#if defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64)
		int registers[4]{};
		__cpuid(registers, static_cast<int>(0x80000000));
		if (static_cast<UINT32>(registers[0]) < 0x80000007)
			return CpuArchitectureStatus::UnsupportedArchitecture;
		__cpuid(registers, static_cast<int>(0x80000007));
		if ((static_cast<UINT32>(registers[3]) & (1u << 8)) == 0)
			return CpuArchitectureStatus::UnsupportedArchitecture;
		*ticks = __rdtsc();
		return CpuArchitectureStatus::Success;
#elif defined(KERNEL_ARCH_ARM64)
		if (CpuReadArm64CounterFrequency() == 0)
			return CpuArchitectureStatus::UnsupportedArchitecture;
		*ticks = CpuReadArm64Counter();
		return CpuArchitectureStatus::Success;
#else
		return CpuArchitectureStatus::UnsupportedArchitecture;
#endif
	}

	CpuArchitectureStatus CpuArchitecture::ReadMonotonicCounter(UINT64* ticks, UINT64* frequencyHz)
	{
		if (ticks == nullptr || frequencyHz == nullptr)
			return CpuArchitectureStatus::InvalidParameters;
		*ticks = 0;
		*frequencyHz = 0;

		const CpuArchitectureStatus tickStatus = ReadMonotonicTicks(ticks);
		if (tickStatus != CpuArchitectureStatus::Success)
			return tickStatus;

#if defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64)
	#if defined(KERNEL_ARCH_X64)
		if (TscFrequencyValidationComplete)
		{
			if (ValidatedTscFrequencyHz == 0)
			{
				*ticks = 0;
				return CpuArchitectureStatus::UnsupportedArchitecture;
			}
			*frequencyHz = ValidatedTscFrequencyHz;
			return CpuArchitectureStatus::Success;
		}
	#endif
		int registers[4]{};
		__cpuid(registers, 0);
		const UINT32 maximumBasicLeaf = static_cast<UINT32>(registers[0]);
		UINT64 counterFrequency = 0;
		if (maximumBasicLeaf >= 0x15)
		{
			__cpuidex(registers, 0x15, 0);
			const UINT32 denominator = static_cast<UINT32>(registers[0]);
			const UINT32 numerator = static_cast<UINT32>(registers[1]);
			const UINT32 crystalFrequency = static_cast<UINT32>(registers[2]);
			if (denominator != 0 && numerator != 0 && crystalFrequency != 0)
				counterFrequency = static_cast<UINT64>(crystalFrequency) * numerator / denominator;
		}
		if (counterFrequency < 1000000ULL || counterFrequency > 10000000000ULL)
			counterFrequency = 0;
#if defined(KERNEL_ARCH_X64)
		if (counterFrequency == 0)
			counterFrequency = CalibrateInvariantTscFrequency();
		TscFrequencyValidationComplete = TRUE;
		ValidatedTscFrequencyHz = counterFrequency;
#endif
		if (counterFrequency < 1000000ULL || counterFrequency > 10000000000ULL)
		{
			*ticks = 0;
			return CpuArchitectureStatus::UnsupportedArchitecture;
		}
		*frequencyHz = counterFrequency;
		return CpuArchitectureStatus::Success;
#elif defined(KERNEL_ARCH_ARM64)
		const UINT64 counterFrequency = CpuReadArm64CounterFrequency();
		if (counterFrequency == 0)
		{
			*ticks = 0;
			return CpuArchitectureStatus::UnsupportedArchitecture;
		}
		*frequencyHz = counterFrequency;
		return CpuArchitectureStatus::Success;
#else
		*ticks = 0;
		return CpuArchitectureStatus::UnsupportedArchitecture;
#endif
	}

	CpuArchitectureStatus CpuArchitecture::EnableInterruptsAndWait()
	{
#if defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64)
		CpuEnableInterruptsAndWait();
		return CpuArchitectureStatus::Success;
#else
		return CpuArchitectureStatus::UnsupportedArchitecture;
#endif
	}

	CpuArchitectureStatus CpuArchitecture::Halt()
	{
#if defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
		CpuHaltForever();
#else
		return CpuArchitectureStatus::UnsupportedArchitecture;
#endif
	}

	CpuArchitectureStatus CpuArchitecture::SaveAndDisableInterrupts(CpuInterruptState* state)
	{
		if (state == nullptr)
			return CpuArchitectureStatus::InvalidParameters;

#if defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
		state->Value = SaveAndDisableCpuInterrupts();
		return CpuArchitectureStatus::Success;
#else
		return CpuArchitectureStatus::UnsupportedArchitecture;
#endif
	}

	CpuArchitectureStatus CpuArchitecture::RestoreInterrupts(CpuInterruptState state)
	{
#if defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
		RestoreCpuInterrupts(state.Value);
		return CpuArchitectureStatus::Success;
#else
		(void)state;
		return CpuArchitectureStatus::UnsupportedArchitecture;
#endif
	}

#if defined(KERNEL_ARCH_X64)
	CpuArchitectureStatus CpuArchitecture::InitializeUserReturnContext(CpuUserReturnContextX64* context,
		UINT64 instructionPointer, UINT64 stackPointer)
	{
		if (context == nullptr || instructionPointer == 0 || stackPointer == 0 ||
			(stackPointer & 0xF) != 0)
			return CpuArchitectureStatus::InvalidParameters;

		*context = { instructionPointer, stackPointer, 0x2,
			Kernel::System::MemoryManagement::GDT::UserCodeSelector,
			Kernel::System::MemoryManagement::GDT::UserDataSelector };
		return CpuArchitectureStatus::Success;
	}

	CpuArchitectureStatus CpuArchitecture::InitializeContext(CpuContextX64* context, VOID_PTR stack,
		UINTN stackSize, CpuContextEntryX64 entry, VOID_PTR argument, CpuContextX64* returnContext)
	{
		if (context == nullptr || stack == nullptr || entry == nullptr || returnContext == nullptr ||
			context == returnContext || stackSize < 1024 ||
			(reinterpret_cast<UINTN>(context) & (alignof(CpuContextX64) - 1)) != 0 ||
			(reinterpret_cast<UINTN>(returnContext) & (alignof(CpuContextX64) - 1)) != 0)
			return CpuArchitectureStatus::InvalidParameters;

		const UINTN stackStart = reinterpret_cast<UINTN>(stack);
		const UINTN contextStart = reinterpret_cast<UINTN>(context);
		const UINTN returnContextStart = reinterpret_cast<UINTN>(returnContext);
		const UINTN addressMaximum = static_cast<UINTN>(-1);
		if (stackStart > addressMaximum - stackSize ||
			contextStart > addressMaximum - sizeof(CpuContextX64) ||
			returnContextStart > addressMaximum - sizeof(CpuContextX64))
			return CpuArchitectureStatus::InvalidParameters;

		const UINTN stackLimit = stackStart + stackSize;
		const UINTN contextLimit = contextStart + sizeof(CpuContextX64);
		const UINTN returnContextLimit = returnContextStart + sizeof(CpuContextX64);
		if ((contextStart < returnContextLimit && returnContextStart < contextLimit) ||
			(stackStart < contextLimit && contextStart < stackLimit) ||
			(stackStart < returnContextLimit && returnContextStart < stackLimit))
			return CpuArchitectureStatus::InvalidParameters;

		const UINTN stackEnd = stackLimit & ~static_cast<UINTN>(0xF);
		if (stackEnd < stackStart || stackEnd - stackStart < 40)
			return CpuArchitectureStatus::InvalidParameters;

		CpuContextX64 initialContext{};
		initialContext.StackPointer = stackEnd - 40;
		initialContext.InstructionPointer = reinterpret_cast<UINTN>(&CpuContextEntryTrampolineX64);
		initialContext.R12 = reinterpret_cast<UINTN>(context);
		initialContext.Rflags = (ReadCpuFlagsX64() & 0x200) | 0x2;
		initialContext.Entry = entry;
		initialContext.Argument = argument;
		initialContext.ReturnContext = returnContext;
		initialContext.ExtendedState[0] = 0x7F;
		initialContext.ExtendedState[1] = 0x03;
		initialContext.ExtendedState[24] = 0x80;
		initialContext.ExtendedState[25] = 0x1F;
		initialContext.ExtendedState[28] = 0xFF;
		initialContext.ExtendedState[29] = 0xFF;
		*reinterpret_cast<UINTN*>(initialContext.StackPointer) =
			reinterpret_cast<UINTN>(&CpuContextReturnTrapX64);
		*context = initialContext;
		return CpuArchitectureStatus::Success;
	}

	CpuArchitectureStatus CpuArchitecture::SwitchContext(CpuContextX64* outgoing, const CpuContextX64* incoming)
	{
		if (outgoing == nullptr || incoming == nullptr || outgoing == incoming ||
			(reinterpret_cast<UINTN>(outgoing) & (alignof(CpuContextX64) - 1)) != 0 ||
			(reinterpret_cast<UINTN>(incoming) & (alignof(CpuContextX64) - 1)) != 0 ||
			incoming->StackPointer == 0 || incoming->InstructionPointer == 0)
			return CpuArchitectureStatus::InvalidParameters;

		SwitchCpuContextX64(outgoing, incoming);
		return CpuArchitectureStatus::Success;
	}
#endif

#if defined(KERNEL_ARCH_ARM64)
	CpuArchitectureStatus CpuArchitecture::InitializeUserReturnContext(CpuUserReturnContextARM64* context,
		UINT64 programCounter, UINT64 stackPointer)
	{
		if (context == nullptr || programCounter == 0 || (programCounter & 0x3) != 0 ||
			stackPointer == 0 || (stackPointer & 0xF) != 0)
			return CpuArchitectureStatus::InvalidParameters;

		constexpr UINT64 El0tWithDaifMasked = 0x3C0;
		*context = { programCounter, stackPointer, El0tWithDaifMasked };
		return CpuArchitectureStatus::Success;
	}

	CpuArchitectureStatus CpuArchitecture::InitializeContext(CpuContextARM64* context, VOID_PTR stack,
		UINTN stackSize, CpuContextEntryARM64 entry, VOID_PTR argument, CpuContextARM64* returnContext)
	{
		if (context == nullptr || stack == nullptr || entry == nullptr || returnContext == nullptr ||
			context == returnContext || stackSize < 1024 ||
			(reinterpret_cast<UINTN>(context) & (alignof(CpuContextARM64) - 1)) != 0 ||
			(reinterpret_cast<UINTN>(returnContext) & (alignof(CpuContextARM64) - 1)) != 0)
			return CpuArchitectureStatus::InvalidParameters;

		const UINTN stackStart = reinterpret_cast<UINTN>(stack);
		const UINTN contextStart = reinterpret_cast<UINTN>(context);
		const UINTN returnContextStart = reinterpret_cast<UINTN>(returnContext);
		const UINTN addressMaximum = static_cast<UINTN>(-1);
		if (stackStart > addressMaximum - stackSize ||
			contextStart > addressMaximum - sizeof(CpuContextARM64) ||
			returnContextStart > addressMaximum - sizeof(CpuContextARM64))
			return CpuArchitectureStatus::InvalidParameters;

		const UINTN stackLimit = stackStart + stackSize;
		const UINTN contextLimit = contextStart + sizeof(CpuContextARM64);
		const UINTN returnContextLimit = returnContextStart + sizeof(CpuContextARM64);
		if ((contextStart < returnContextLimit && returnContextStart < contextLimit) ||
			(stackStart < contextLimit && contextStart < stackLimit) ||
			(stackStart < returnContextLimit && returnContextStart < stackLimit))
			return CpuArchitectureStatus::InvalidParameters;

		const UINTN stackEnd = stackLimit & ~static_cast<UINTN>(0xF);
		if (stackEnd < stackStart || stackEnd - stackStart < 256)
			return CpuArchitectureStatus::InvalidParameters;
		if (CpuEnableArm64ContextState() == 0)
			return CpuArchitectureStatus::UnsupportedArchitecture;

		CpuContextARM64 initialContext{};
		initialContext.StackPointer = stackEnd;
		initialContext.ProgramCounter = reinterpret_cast<UINTN>(&CpuContextEntryTrampolineARM64);
		initialContext.X19 = reinterpret_cast<UINTN>(context);
		initialContext.X30 = reinterpret_cast<UINTN>(&CpuContextReturnTrapARM64);
		initialContext.Daif = CpuReadArm64Daif();
		initialContext.Entry = entry;
		initialContext.Argument = argument;
		initialContext.ReturnContext = returnContext;
		*context = initialContext;
		return CpuArchitectureStatus::Success;
	}

	CpuArchitectureStatus CpuArchitecture::SwitchContext(CpuContextARM64* outgoing,
		const CpuContextARM64* incoming)
	{
		if (outgoing == nullptr || incoming == nullptr || outgoing == incoming ||
			(reinterpret_cast<UINTN>(outgoing) & (alignof(CpuContextARM64) - 1)) != 0 ||
			(reinterpret_cast<UINTN>(incoming) & (alignof(CpuContextARM64) - 1)) != 0 ||
			incoming->StackPointer == 0 || (incoming->StackPointer & 0xF) != 0 ||
			incoming->ProgramCounter == 0 || (incoming->ProgramCounter & 0x3) != 0)
			return CpuArchitectureStatus::InvalidParameters;
		if (CpuEnableArm64ContextState() == 0)
			return CpuArchitectureStatus::UnsupportedArchitecture;

		SwitchCpuContextARM64(outgoing, incoming);
		return CpuArchitectureStatus::Success;
	}
#endif
}
