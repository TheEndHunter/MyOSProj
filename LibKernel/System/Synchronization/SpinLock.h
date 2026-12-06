#pragma once
#include <TypeDefs.h>
#include <System/Synchronization/Preemption.h>

namespace Kernel::System::Synchronization
{
    class SpinLock
    {
    private:
        volatile long LockState = 0;

    public:
        void Acquire()
        {
            Preemption::Disable();
            while (Preemption::Exchange(&LockState, 1) != 0)
                Preemption::CpuRelax();
        }

        void Release()
        {
            Preemption::Store(&LockState, 0);
            Preemption::Enable();
        }
    };

    class ScopedLock
    {
        SpinLock& Lock;
    public:
        explicit ScopedLock(SpinLock& lock) : Lock(lock) { Lock.Acquire(); }
        ~ScopedLock() { Lock.Release(); }
        ScopedLock(const ScopedLock&) = delete;
        ScopedLock& operator=(const ScopedLock&) = delete;
    };

}