#pragma once

#include <System/Architecture/CpuManager.h>
#include <System/Boot/BootInformation.h>
#include <System/KernelConsole.h>
#include <TypeDefs.h>

namespace Kernel::System::Diagnostics
{
#if defined(KERNEL_ARCH_X64) && defined(_DEBUG)
	BOOLEAN RunX64CpuDiagnostics(Console& console, const Boot::BootInformation* bootInformation,
		Architecture::CpuManagerStatus cpuManagerStatus, BOOLEAN perCpuGdtStatesReady);
#endif
}