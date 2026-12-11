#pragma once

#include <System/Interrupts/TrapFrameX64.h>

namespace Kernel::System::Interrupts
{
	[[noreturn]] void PanicException(const TrapFrameX64& frame, UINT64 faultAddress,
		BOOLEAN faultAddressValid);
	[[noreturn]] void PanicUnhandledInterrupt(UINTN vector);
}