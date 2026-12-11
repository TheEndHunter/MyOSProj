#include <System/Interrupts/KernelPanic.h>
#include <System/IO/KernelSerial.h>

#if defined(KERNEL_ARCH_X64)
extern "C" [[noreturn]] void CDECL CpuHaltForever();

namespace
{
	const CHAR* GetExceptionName(UINT64 vector)
	{
		switch (vector)
		{
		case 0: return "Divide error";
		case 1: return "Debug exception";
		case 2: return "Non-maskable interrupt";
		case 3: return "Breakpoint";
		case 4: return "Overflow";
		case 5: return "Bound range exceeded";
		case 6: return "Invalid opcode";
		case 7: return "Device unavailable";
		case 8: return "Double fault";
		case 10: return "Invalid TSS";
		case 11: return "Segment not present";
		case 12: return "Stack-segment fault";
		case 13: return "General protection fault";
		case 14: return "Page fault";
		case 16: return "x87 floating-point exception";
		case 17: return "Alignment check";
		case 18: return "Machine check";
		case 19: return "SIMD floating-point exception";
		case 20: return "Virtualization exception";
		case 21: return "Control-protection exception";
		case 29: return "VMM communication exception";
		case 30: return "Security exception";
		default: return "Reserved or unsupported exception";
		}
	}

	void WritePanicText(const CHAR* text)
	{
		while (*text != '\0')
		{
			const CHAR8 byte = static_cast<CHAR8>(*text++);
			Kernel::System::KernelSerial::Write(&byte, 1);
		}
	}

	void WritePanicHex(UINT64 value)
	{
		static constexpr CHAR Digits[] = "0123456789ABCDEF";
		for (INT32 shift = 60; shift >= 0; shift -= 4)
		{
			const CHAR8 digit = static_cast<CHAR8>(Digits[(value >> shift) & 0xF]);
			Kernel::System::KernelSerial::Write(&digit, 1);
		}
	}
}

namespace Kernel::System::Interrupts
{
	[[noreturn]] void PanicException(const TrapFrameX64& frame, UINT64 faultAddress,
		BOOLEAN faultAddressValid)
	{
		if (!Kernel::System::KernelSerial::IsInitialized())
			Kernel::System::KernelSerial::Initialize(nullptr);
		WritePanicText("\r\nMYOS KERNEL EXCEPTION: ");
		WritePanicText(GetExceptionName(frame.Vector));
		WritePanicText("\r\nVector: 0x");
		WritePanicHex(frame.Vector);
		WritePanicText(" Error: 0x");
		WritePanicHex(frame.ErrorCode);
		if (frame.Vector == 14 && faultAddressValid)
		{
			WritePanicText(" CR2: 0x");
			WritePanicHex(faultAddress);
		}
		WritePanicText(" RIP: 0x");
		WritePanicHex(frame.InstructionPointer);
		WritePanicText(" CS: 0x");
		WritePanicHex(frame.CodeSegment);
		WritePanicText(" RFLAGS: 0x");
		WritePanicHex(frame.Flags);
		WritePanicText("\r\nRAX: 0x");
		WritePanicHex(frame.Rax);
		WritePanicText(" RBX: 0x");
		WritePanicHex(frame.Rbx);
		WritePanicText(" RCX: 0x");
		WritePanicHex(frame.Rcx);
		WritePanicText(" RDX: 0x");
		WritePanicHex(frame.Rdx);
		WritePanicText("\r\nRSI: 0x");
		WritePanicHex(frame.Rsi);
		WritePanicText(" RDI: 0x");
		WritePanicHex(frame.Rdi);
		WritePanicText(" RBP: 0x");
		WritePanicHex(frame.Rbp);
		WritePanicText(" RSP: 0x");
		WritePanicHex(reinterpret_cast<UINTN>(&frame) + sizeof(frame));
		WritePanicText("\r\n");
		CpuHaltForever();
	}

	[[noreturn]] void PanicUnhandledInterrupt(UINTN vector)
	{
		if (!Kernel::System::KernelSerial::IsInitialized())
			Kernel::System::KernelSerial::Initialize(nullptr);
		WritePanicText("\r\nMYOS UNHANDLED INTERRUPT: vector 0x");
		WritePanicHex(static_cast<UINT64>(vector));
		WritePanicText("\r\n");
		CpuHaltForever();
	}
}
#endif
