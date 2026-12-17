#pragma once

#include <TypeDefs.h>

namespace Kernel::System::Architecture
{
	enum class CpuArchitectureStatus : UINT8
	{
		Success,
		UnsupportedArchitecture,
		InvalidParameters
	};

	struct CpuInterruptState
	{
		UINT32 Value = 0;
	};

#if defined(KERNEL_ARCH_X64)
	struct CpuUserReturnContextX64
	{
		UINT64 InstructionPointer = 0;
		UINT64 StackPointer = 0;
		UINT64 Rflags = 0;
		UINT16 CodeSelector = 0;
		UINT16 StackSelector = 0;
	};

	using CpuContextEntryX64 = void (*)(VOID_PTR argument);

	struct alignas(64) CpuContextX64
	{
		UINT64 StackPointer = 0;
		UINT64 InstructionPointer = 0;
		UINT64 Rbx = 0;
		UINT64 Rbp = 0;
		UINT64 Rsi = 0;
		UINT64 Rdi = 0;
		UINT64 R12 = 0;
		UINT64 R13 = 0;
		UINT64 R14 = 0;
		UINT64 R15 = 0;
		UINT64 Rflags = 0;
		CpuContextEntryX64 Entry = nullptr;
		VOID_PTR Argument = nullptr;
		CpuContextX64* ReturnContext = nullptr;
		alignas(64) UINT8 ExtendedState[832]{};
	};

	static_assert(__builtin_offsetof(CpuContextX64, StackPointer) == 0);
	static_assert(__builtin_offsetof(CpuContextX64, InstructionPointer) == 8);
	static_assert(__builtin_offsetof(CpuContextX64, Rbx) == 16);
	static_assert(__builtin_offsetof(CpuContextX64, Rbp) == 24);
	static_assert(__builtin_offsetof(CpuContextX64, Rsi) == 32);
	static_assert(__builtin_offsetof(CpuContextX64, Rdi) == 40);
	static_assert(__builtin_offsetof(CpuContextX64, R12) == 48);
	static_assert(__builtin_offsetof(CpuContextX64, R13) == 56);
	static_assert(__builtin_offsetof(CpuContextX64, R14) == 64);
	static_assert(__builtin_offsetof(CpuContextX64, R15) == 72);
	static_assert(__builtin_offsetof(CpuContextX64, Rflags) == 80);
	static_assert(__builtin_offsetof(CpuContextX64, Entry) == 88);
	static_assert(__builtin_offsetof(CpuContextX64, Argument) == 96);
	static_assert(__builtin_offsetof(CpuContextX64, ReturnContext) == 104);
	static_assert(__builtin_offsetof(CpuContextX64, ExtendedState) == 128);
	static_assert(sizeof(CpuContextX64) == 960);
#endif

#if defined(KERNEL_ARCH_ARM64)
	struct CpuUserReturnContextARM64
	{
		UINT64 ProgramCounter = 0;
		UINT64 StackPointer = 0;
		UINT64 Pstate = 0;
	};

	using CpuContextEntryARM64 = void (*)(VOID_PTR argument);

	struct alignas(64) CpuContextARM64
	{
		UINT64 StackPointer = 0;
		UINT64 ProgramCounter = 0;
		UINT64 X19 = 0;
		UINT64 X20 = 0;
		UINT64 X21 = 0;
		UINT64 X22 = 0;
		UINT64 X23 = 0;
		UINT64 X24 = 0;
		UINT64 X25 = 0;
		UINT64 X26 = 0;
		UINT64 X27 = 0;
		UINT64 X28 = 0;
		UINT64 X29 = 0;
		UINT64 X30 = 0;
		UINT64 Fpcr = 0;
		UINT64 Fpsr = 0;
		UINT64 Daif = 0;
		alignas(16) UINT8 VectorState[512]{};
		CpuContextEntryARM64 Entry = nullptr;
		VOID_PTR Argument = nullptr;
		CpuContextARM64* ReturnContext = nullptr;
	};

	static_assert(__builtin_offsetof(CpuContextARM64, StackPointer) == 0);
	static_assert(__builtin_offsetof(CpuContextARM64, ProgramCounter) == 8);
	static_assert(__builtin_offsetof(CpuContextARM64, X19) == 16);
	static_assert(__builtin_offsetof(CpuContextARM64, X30) == 104);
	static_assert(__builtin_offsetof(CpuContextARM64, Fpcr) == 112);
	static_assert(__builtin_offsetof(CpuContextARM64, Fpsr) == 120);
	static_assert(__builtin_offsetof(CpuContextARM64, Daif) == 128);
	static_assert(__builtin_offsetof(CpuContextARM64, VectorState) == 144);
	static_assert(__builtin_offsetof(CpuContextARM64, Entry) == 656);
	static_assert(__builtin_offsetof(CpuContextARM64, Argument) == 664);
	static_assert(__builtin_offsetof(CpuContextARM64, ReturnContext) == 672);
	static_assert(sizeof(CpuContextARM64) == 704);
#endif

	class CpuArchitecture
	{
	public:
		// The caller must handle the idle-condition/interrupt-enable race before waiting.
		static CpuArchitectureStatus InitializeBootstrapCpuLocal();
		static CpuArchitectureStatus SetKernelCpuLocalAnchor(VOID_PTR anchor);
		static CpuArchitectureStatus WaitForInterrupt();
		// x86/x64 only. Check the wake condition with IRQs disabled; this returns with IRQs enabled.
		static CpuArchitectureStatus EnableInterruptsAndWait();
		static CpuArchitectureStatus Halt();
		static CpuArchitectureStatus SaveAndDisableInterrupts(CpuInterruptState* state);
		static CpuArchitectureStatus RestoreInterrupts(CpuInterruptState state);
		static CpuArchitectureStatus ReadMonotonicTicks(UINT64* ticks);
		// Returns raw counter ticks and their frequency when the architecture can validate both.
		static CpuArchitectureStatus ReadMonotonicCounter(UINT64* ticks, UINT64* frequencyHz);
#if defined(KERNEL_ARCH_X64)
		static CpuArchitectureStatus InitializeUserReturnContext(CpuUserReturnContextX64* context,
			UINT64 instructionPointer, UINT64 stackPointer);
		static CpuArchitectureStatus InitializeContext(CpuContextX64* context, VOID_PTR stack,
			UINTN stackSize, CpuContextEntryX64 entry, VOID_PTR argument, CpuContextX64* returnContext);
		static CpuArchitectureStatus SwitchContext(CpuContextX64* outgoing, const CpuContextX64* incoming);
#endif
#if defined(KERNEL_ARCH_ARM64)
		static CpuArchitectureStatus InitializeUserReturnContext(CpuUserReturnContextARM64* context,
			UINT64 programCounter, UINT64 stackPointer);
		static CpuArchitectureStatus InitializeContext(CpuContextARM64* context, VOID_PTR stack,
			UINTN stackSize, CpuContextEntryARM64 entry, VOID_PTR argument, CpuContextARM64* returnContext);
		static CpuArchitectureStatus SwitchContext(CpuContextARM64* outgoing, const CpuContextARM64* incoming);
#endif
	};
}
