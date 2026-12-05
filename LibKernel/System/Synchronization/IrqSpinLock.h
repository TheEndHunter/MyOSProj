#pragma once

#include <System/Architecture/CpuArchitecture.h>
#include <System/Synchronization/SpinLock.h>

namespace Kernel::System::Synchronization
{
	class ScopedIrqSpinLock
	{
		SpinLock& Lock;
		Kernel::System::Architecture::CpuInterruptState PreviousInterruptState{};
		Kernel::System::Architecture::CpuArchitectureStatus LockStatus =
			Kernel::System::Architecture::CpuArchitectureStatus::UnsupportedArchitecture;
		BOOLEAN IsHeld = FALSE;

	public:
		explicit ScopedIrqSpinLock(SpinLock& lock) : Lock(lock)
		{
			LockStatus = Kernel::System::Architecture::CpuArchitecture::SaveAndDisableInterrupts(
				&PreviousInterruptState);
			if (LockStatus == Kernel::System::Architecture::CpuArchitectureStatus::Success)
			{
				Lock.Acquire();
				IsHeld = TRUE;
			}
		}

		~ScopedIrqSpinLock()
		{
			if (IsHeld)
			{
				Lock.Release();
				Kernel::System::Architecture::CpuArchitecture::RestoreInterrupts(PreviousInterruptState);
			}
		}

		BOOLEAN Acquired() const { return IsHeld; }
		Kernel::System::Architecture::CpuArchitectureStatus Status() const { return LockStatus; }
		ScopedIrqSpinLock(const ScopedIrqSpinLock&) = delete;
		ScopedIrqSpinLock& operator=(const ScopedIrqSpinLock&) = delete;
	};
}
