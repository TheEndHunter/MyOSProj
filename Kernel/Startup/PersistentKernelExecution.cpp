#include "PersistentKernelExecution.h"

#include "EarlyBootServices.h"
#include "../KTest/KTest.h"
#include <System/Architecture/CpuArchitecture.h>

namespace
{
	void PersistentKernelWorkerEntry(VOID_PTR)
	{
		UINTN timerWakeups = 0;
		for (;;)
		{
			const auto waitStatus = Kernel::System::Processes::ThreadManager::SleepForMilliseconds(1000);
			if (waitStatus != Kernel::System::Processes::ThreadManagerStatus::Success)
			{
				Kernel::Startup::WriteEarlyText(u8"[KERNEL] persistent worker timer wait failed (status ");
				Kernel::Startup::WriteEarlyDecimal(static_cast<UINTN>(waitStatus));
				Kernel::Startup::WriteEarlyText(u8").\r\n");
#if defined(_DEBUG)
				Kernel::System::KTest::WriteEarlyResult(
					u8"persistent kernel idle and worker execution", u8"FAIL");
#endif
				for (;;)
					Kernel::System::Architecture::CpuArchitecture::Halt();
			}

			if (timerWakeups < 2 && ++timerWakeups == 2)
			{
#if defined(_DEBUG)
				Kernel::System::KTest::WriteEarlyResult(
					u8"persistent kernel idle and worker execution", u8"PASS");
#else
				Kernel::Startup::WriteEarlyText(u8"[KINFO] persistent kernel worker started and timer-woken.\r\n");
#endif
			}
		}
	}
}

namespace Kernel::Startup
{
	Kernel::System::Processes::ThreadManagerStatus StartPersistentKernelWorker()
	{
		Kernel::System::Processes::KernelThreadId persistentWorkerId = 0;
		return Kernel::System::Processes::ThreadManager::CreateKernelThread(
			&PersistentKernelWorkerEntry, nullptr, &persistentWorkerId);
	}
}
