#include "PersistentKernelExecution.h"

#include "EarlyBootServices.h"
#include "../KTest/KTest.h"
#include <System/Architecture/CpuArchitecture.h>
#include <System/IO/KernelSerial.h>

namespace
{
	void PersistentKernelWorkerEntry(VOID_PTR)
	{
		UINTN timerWakeups = 0;
		const BOOLEAN receiveServiceEnabled = Kernel::System::KernelSerial::IsReceiveServiceEnabled();
		BOOLEAN receiveServiceDiagnosticReported = FALSE;
		BOOLEAN receiveServiceFailureReported = FALSE;
		for (;;)
		{
			UINTN receivedBytes = 0;
			if (receiveServiceEnabled)
			{
				const auto receiveStatus = Kernel::System::KernelSerial::ServiceReceive(&receivedBytes);
				const BOOLEAN receiveServicePassed =
					receiveStatus == Kernel::System::KernelSerialStatus::Success ||
					receiveStatus == Kernel::System::KernelSerialStatus::ReceiveBufferEmpty ||
					receiveStatus == Kernel::System::KernelSerialStatus::ReceiveError;
				if (!receiveServiceDiagnosticReported ||
					(!receiveServicePassed && !receiveServiceFailureReported))
				{
#if defined(_DEBUG)
					Kernel::System::KTest::WriteEarlyResult(
						u8"persistent serial receive service",
						receiveServicePassed ? u8"PASS" : u8"FAIL");
#endif
					receiveServiceDiagnosticReported = TRUE;
					if (!receiveServicePassed)
					{
						receiveServiceFailureReported = TRUE;
						Kernel::Startup::WriteEarlyText(u8"[KERNEL] serial receive polling failed (status ");
						Kernel::Startup::WriteEarlyDecimal(static_cast<UINTN>(receiveStatus));
						Kernel::Startup::WriteEarlyText(u8").\r\n");
					}
				}
			}
			else if (!receiveServiceDiagnosticReported)
			{
#if defined(_DEBUG)
				Kernel::System::KTest::WriteEarlyResult(
					u8"persistent serial receive service", u8"SKIP (UART unavailable)");
#endif
				receiveServiceDiagnosticReported = TRUE;
			}

			const auto waitStatus = Kernel::System::Processes::ThreadManager::SleepForMilliseconds(
				receivedBytes == 0 ? 10 : 1);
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
