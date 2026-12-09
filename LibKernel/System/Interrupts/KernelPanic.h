#pragma once

#include <System/Interrupts/TrapFrameX64.h>

namespace Kernel::System::Interrupts
{
	[[noreturn]] void PanicException(const TrapFrameX64& frame);
	[[noreturn]] void PanicUnhandledInterrupt(UINTN vector);
}