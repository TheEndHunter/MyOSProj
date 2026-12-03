#pragma once
#include <TypeDefs.h>

#if defined(_MSC_VER)
#include <intrin.h>
#endif

namespace Kernel::System::Synchronization
{
    class SpinLock
    {
    private:
        volatile long LockState = 0;

    public:
        void Acquire()
        {
#if defined(_MSC_VER)
            while (_InterlockedExchange(&LockState, 1) != 0)
            {
                // Emit CPU pause hint to reduce bus contention in spin loops
                _mm_pause();
            }
#else
            while (__atomic_exchange_n(&LockState, 1, __ATOMIC_ACQUIRE) != 0)
            {
                __builtin_ia32_pause();
            }
#endif
        }

        void Release()
        {
#if defined(_MSC_VER)
            _InterlockedExchange(&LockState, 0);
#else
            __atomic_store_n(&LockState, 0, __ATOMIC_RELEASE);
#endif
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