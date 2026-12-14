#include "InterruptTimeInitialization.h"

namespace Kernel::Startup
{
	Kernel::System::Interrupts::InterruptStatus InitializeCommonInterruptDispatcher()
	{
		return Kernel::System::Interrupts::InterruptDispatcher::Initialize();
	}

	Kernel::System::Interrupts::InterruptArchitectureStatus InitializeInterruptArchitecture(
		const Kernel::System::Boot::BootInformation* bootInformation)
	{
		return Kernel::System::Interrupts::InterruptArchitecture::Initialize(bootInformation);
	}

	Kernel::System::Time::MonotonicClockStatus InitializeKernelClock(
		const Kernel::System::Boot::BootInformation* bootInformation)
	{
		return Kernel::System::Time::KernelClock::Initialize(bootInformation);
	}

	Kernel::System::Interrupts::InterruptArchitectureStatus StartPeriodicLocalTimer(UINT32 frequencyHz)
	{
		return Kernel::System::Interrupts::InterruptArchitecture::StartPeriodicLocalTimer(frequencyHz);
	}

	Kernel::System::Processes::ProcessStatus InitializeProcessManager()
	{
		return Kernel::System::Processes::ProcessManager::Initialize();
	}

	Kernel::System::Processes::ThreadManagerStatus InitializeThreadManager()
	{
		return Kernel::System::Processes::ThreadManager::Initialize();
	}

#if defined(KERNEL_ARCH_X64)
	Kernel::System::Processes::SyscallStatus InitializeX64SyscallDispatcher()
	{
		return Kernel::System::Processes::SyscallDispatcher::Initialize();
	}
#endif
}