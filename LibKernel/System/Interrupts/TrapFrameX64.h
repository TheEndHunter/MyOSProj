#pragma once

#include <stddef.h>
#include <TypeDefs.h>

namespace Kernel::System::Interrupts
{
	struct TrapFrameX64
	{
		UINT64 R15;
		UINT64 R14;
		UINT64 R13;
		UINT64 R12;
		UINT64 R11;
		UINT64 R10;
		UINT64 R9;
		UINT64 R8;
		UINT64 Rdi;
		UINT64 Rsi;
		UINT64 Rbp;
		UINT64 Rbx;
		UINT64 Rdx;
		UINT64 Rcx;
		UINT64 Rax;
		UINT64 Vector;
		UINT64 ErrorCode;
		UINT64 InstructionPointer;
		UINT64 CodeSegment;
		UINT64 Flags;
		UINT64 UserStackPointer;
		UINT64 UserStackSegment;
	};

	static_assert(offsetof(TrapFrameX64, R15) == 0);
	static_assert(offsetof(TrapFrameX64, Rax) == 112);
	static_assert(offsetof(TrapFrameX64, Vector) == 120);
	static_assert(offsetof(TrapFrameX64, ErrorCode) == 128);
	static_assert(offsetof(TrapFrameX64, InstructionPointer) == 136);
	static_assert(offsetof(TrapFrameX64, CodeSegment) == 144);
	static_assert(offsetof(TrapFrameX64, Flags) == 152);
	static_assert(offsetof(TrapFrameX64, UserStackPointer) == 160);
	static_assert(offsetof(TrapFrameX64, UserStackSegment) == 168);
	static_assert(sizeof(TrapFrameX64) == 176);
}