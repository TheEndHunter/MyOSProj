#pragma once

#include <TypeDefs.h>

#if defined(_MSC_VER) && (defined(_M_IX86) || defined(_M_X64) || defined(_M_ARM64))
extern "C" UINT32 PreemptionAtomicLoad32(const volatile long* value);
extern "C" long PreemptionAtomicCompareExchange32(volatile long* value, long replacement, long expected);
extern "C" long PreemptionAtomicExchange32(volatile long* value, long replacement);
extern "C" void PreemptionAtomicStore32(volatile long* value, long replacement);
extern "C" void PreemptionCpuRelax();
#if defined(_M_X64)
extern "C" UINT64 PreemptionReadGsQwordZero();
#endif
#endif

namespace Kernel::System::Synchronization::Preemption
{
	struct State
	{
		UINT32 DisableDepth = 0;
		UINT32 InterruptNesting = 0;
		BOOLEAN ReschedulePending = FALSE;
		BOOLEAN AccountingValid = TRUE;
	};

	struct PerCpuState
	{
		volatile long DisableDepth = 0;
		volatile long InterruptNesting = 0;
		volatile long ReschedulePending = 0;
		volatile long AccountingValid = 1;
	};

	struct CpuLocalAnchor
	{
		UINT64 Self = 0;
		PerCpuState State{};
	};

	inline PerCpuState BootstrapCpuState{};
	inline CpuLocalAnchor BootstrapCpuLocalAnchor{};

	inline CpuLocalAnchor* CurrentCpuLocalAnchor()
	{
#if defined(KERNEL_ARCH_X64) && defined(_MSC_VER) && defined(_M_X64)
		const UINT64 anchorAddress = PreemptionReadGsQwordZero();
		if (anchorAddress != 0)
			return reinterpret_cast<CpuLocalAnchor*>(static_cast<UINTN>(anchorAddress));
#endif
		return &BootstrapCpuLocalAnchor;
	}

	inline PerCpuState& CurrentCpuState()
	{
		return CurrentCpuLocalAnchor()->State;
	}

	inline UINT32 Load(const volatile long* value)
	{
#if defined(_MSC_VER) && (defined(_M_IX86) || defined(_M_X64) || defined(_M_ARM64))
		return PreemptionAtomicLoad32(value);
#else
		return static_cast<UINT32>(__atomic_load_n(value, __ATOMIC_ACQUIRE));
#endif
	}

	inline long CompareExchange(volatile long* value, long replacement, long expected)
	{
#if defined(_MSC_VER) && (defined(_M_IX86) || defined(_M_X64) || defined(_M_ARM64))
		return PreemptionAtomicCompareExchange32(value, replacement, expected);
#else
		__atomic_compare_exchange_n(value, &expected, replacement, FALSE, __ATOMIC_ACQ_REL,
			__ATOMIC_ACQUIRE);
		return expected;
#endif
	}

	inline void Store(volatile long* value, long replacement)
	{
#if defined(_MSC_VER) && (defined(_M_IX86) || defined(_M_X64) || defined(_M_ARM64))
		PreemptionAtomicStore32(value, replacement);
#else
		__atomic_store_n(value, replacement, __ATOMIC_RELEASE);
#endif
	}

	inline long Exchange(volatile long* value, long replacement)
	{
#if defined(_MSC_VER) && (defined(_M_IX86) || defined(_M_X64) || defined(_M_ARM64))
		return PreemptionAtomicExchange32(value, replacement);
#else
		return __atomic_exchange_n(value, replacement, __ATOMIC_ACQ_REL);
#endif
	}

	inline void CpuRelax()
	{
#if defined(_MSC_VER) && (defined(_M_IX86) || defined(_M_X64) || defined(_M_ARM64))
		PreemptionCpuRelax();
#elif defined(__i386__) || defined(__x86_64__)
		__builtin_ia32_pause();
#elif defined(__aarch64__)
		__asm__ __volatile__("yield" ::: "memory");
#endif
	}

	inline void Disable()
	{
		PerCpuState& cpu = CurrentCpuState();
		UINT32 depth = Load(&cpu.DisableDepth);
		while (depth != 0x7FFFFFFFU)
		{
			if (static_cast<UINT32>(CompareExchange(&cpu.DisableDepth,
				static_cast<long>(depth + 1), static_cast<long>(depth))) == depth)
				return;
			depth = Load(&cpu.DisableDepth);
		}
		Store(&cpu.AccountingValid, 0);
	}

	inline void Enable()
	{
		PerCpuState& cpu = CurrentCpuState();
		UINT32 depth = Load(&cpu.DisableDepth);
		while (depth != 0)
		{
			if (static_cast<UINT32>(CompareExchange(&cpu.DisableDepth,
				static_cast<long>(depth - 1), static_cast<long>(depth))) == depth)
				return;
			depth = Load(&cpu.DisableDepth);
		}
		Store(&cpu.AccountingValid, 0);
	}

	inline void RequestReschedule()
	{
		Store(&CurrentCpuState().ReschedulePending, 1);
	}

	inline void ClearRescheduleRequest()
	{
		Store(&CurrentCpuState().ReschedulePending, 0);
	}

	inline void EnterInterrupt()
	{
		PerCpuState& cpu = CurrentCpuState();
		UINT32 nesting = Load(&cpu.InterruptNesting);
		while (nesting != 0x7FFFFFFFU)
		{
			if (static_cast<UINT32>(CompareExchange(&cpu.InterruptNesting,
				static_cast<long>(nesting + 1), static_cast<long>(nesting))) == nesting)
				return;
			nesting = Load(&cpu.InterruptNesting);
		}
		Store(&cpu.AccountingValid, 0);
	}

	inline void ExitInterrupt()
	{
		PerCpuState& cpu = CurrentCpuState();
		UINT32 nesting = Load(&cpu.InterruptNesting);
		while (nesting != 0)
		{
			if (static_cast<UINT32>(CompareExchange(&cpu.InterruptNesting,
				static_cast<long>(nesting - 1), static_cast<long>(nesting))) == nesting)
				return;
			nesting = Load(&cpu.InterruptNesting);
		}
		Store(&cpu.AccountingValid, 0);
	}

	inline State GetState()
	{
		PerCpuState& cpu = CurrentCpuState();
		return {
			Load(&cpu.DisableDepth),
			Load(&cpu.InterruptNesting),
			Load(&cpu.ReschedulePending) != 0,
			Load(&cpu.AccountingValid) != 0
		};
	}

	inline BOOLEAN IsSchedulingAllowed()
	{
		const State state = GetState();
		return state.AccountingValid && state.DisableDepth == 0 && state.InterruptNesting == 0;
	}

	class InterruptScope
	{
	public:
		InterruptScope() { EnterInterrupt(); }
		~InterruptScope() { ExitInterrupt(); }
		InterruptScope(const InterruptScope&) = delete;
		InterruptScope& operator=(const InterruptScope&) = delete;
	};
}