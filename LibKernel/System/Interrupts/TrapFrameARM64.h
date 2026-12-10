#pragma once

#include <TypeDefs.h>
#include <stddef.h>

namespace Kernel::System::Interrupts
{
	struct alignas(16) TrapFrameARM64
	{
		UINT64 X[31];
		UINT64 StackPointer;
		UINT64 ExceptionLinkRegister;
		UINT64 SavedProgramStatus;
		UINT64 ExceptionSyndrome;
		UINT64 FaultAddress;
		UINT64 ExceptionVector;
		UINT64 FloatingPointControl;
		UINT64 FloatingPointStatus;
		UINT64 Reserved;
		UINT64 VectorState[64];
	};

	static_assert(offsetof(TrapFrameARM64, StackPointer) == 248);
	static_assert(offsetof(TrapFrameARM64, ExceptionLinkRegister) == 256);
	static_assert(offsetof(TrapFrameARM64, ExceptionVector) == 288);
	static_assert(offsetof(TrapFrameARM64, VectorState) == 320);
	static_assert(sizeof(TrapFrameARM64) == 832);

	BOOLEAN ValidateArm64DiagnosticFrame(const TrapFrameARM64& frame);
}