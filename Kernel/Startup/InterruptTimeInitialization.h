#pragma once

#include <System/Boot/BootInformation.h>
#include <System/Interrupts/InterruptArchitecture.h>
#include <System/Interrupts/InterruptDispatcher.h>
#include <System/Processes/ProcessManager.h>
#include <System/Processes/ThreadManager.h>
#include <System/Time/KernelClock.h>
#include <TypeDefs.h>

#if defined(KERNEL_ARCH_X64)
#include <System/Processes/SyscallDispatcher.h>
#endif

namespace Kernel::Startup
{
	Kernel::System::Interrupts::InterruptStatus InitializeCommonInterruptDispatcher();
	Kernel::System::Interrupts::InterruptArchitectureStatus InitializeInterruptArchitecture(
		const Kernel::System::Boot::BootInformation* bootInformation);
	Kernel::System::Time::MonotonicClockStatus InitializeKernelClock(
		const Kernel::System::Boot::BootInformation* bootInformation);
	Kernel::System::Interrupts::InterruptArchitectureStatus StartPeriodicLocalTimer(UINT32 frequencyHz);
	Kernel::System::Processes::ProcessStatus InitializeProcessManager();
	Kernel::System::Processes::ThreadManagerStatus InitializeThreadManager();
#if defined(KERNEL_ARCH_X64)
	Kernel::System::Processes::SyscallStatus InitializeX64SyscallDispatcher();
#endif
}