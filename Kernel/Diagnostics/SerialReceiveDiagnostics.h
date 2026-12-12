#pragma once

#include <System/IO/KernelSerial.h>
#include <System/KernelConsole.h>
#include <TypeDefs.h>

namespace Kernel::System::Diagnostics
{
#if defined(_DEBUG) && (defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64))
	BOOLEAN RunSerialReceiveDiagnostics(Console& console, Kernel::System::KernelSerialStatus serialInitializationStatus);
#endif
}