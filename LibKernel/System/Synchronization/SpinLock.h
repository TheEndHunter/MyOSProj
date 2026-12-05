#pragma once
#include <TypeDefs.h>
#include <System/Synchronization/Preemption.h>

#if defined(_MSC_VER)
#include <intrin.h>
#endif

namespace Kernel::System::Synchronization
{
    class SpinLock
    {
    private:
        volatile long LockState = 0;

        static void CpuRelax()
        {
#if defined(_MSC_VER) && (defined(_M_IX86) || defined(_M_X64))
            _mm_pause();
#elif defined(_MSC_VER) && (defined(_M_ARM) || defined(_M_ARM64))
            __yield();
#elif !defined(_MSC_VER) && (defined(__i386__) || defined(__x86_64__))
            __builtin_ia32_pause();
#elif !defined(_MSC_VER) && defined(__aarch64__)
            __asm__ __volatile__("yield" ::: "memory");
#endif
        }

    public:
        void Acquire()
        {
            Preemption::Disable();
#if defined(_MSC_VER)
#if defined(_M_ARM64)
            while (_InterlockedExchange_acq(&LockState, 1) != 0)
                CpuRelax();
#else
            while (_InterlockedExchange(&LockState, 1) != 0)
                CpuRelax();
#endif
#else
            while (__atomic_exchange_n(&LockState, 1, __ATOMIC_ACQUIRE) != 0)
                CpuRelax();
#endif
        }

        void Release()
        {
#if defined(_MSC_VER)
#if defined(_M_ARM64)
            _InterlockedExchange_rel(&LockState, 0);
#else
            _InterlockedExchange(&LockState, 0);
#endif
#else
            __atomic_store_n(&LockState, 0, __ATOMIC_RELEASE);
#endif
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