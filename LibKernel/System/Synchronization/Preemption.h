#pragma once

#include <TypeDefs.h>

#if defined(_MSC_VER)
#include <intrin.h>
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

	inline PerCpuState BootstrapCpuState{};

	inline PerCpuState& CurrentCpuState()
	{
		return BootstrapCpuState;
	}

	inline UINT32 Load(const volatile long* value)
	{
#if defined(_MSC_VER)
		return static_cast<UINT32>(_InterlockedCompareExchange(const_cast<volatile long*>(value), 0, 0));
#else
		return static_cast<UINT32>(__atomic_load_n(value, __ATOMIC_ACQUIRE));
#endif
	}

	inline long CompareExchange(volatile long* value, long replacement, long expected)
	{
#if defined(_MSC_VER)
		return _InterlockedCompareExchange(value, replacement, expected);
#else
		__atomic_compare_exchange_n(value, &expected, replacement, FALSE, __ATOMIC_ACQ_REL,
			__ATOMIC_ACQUIRE);
		return expected;
#endif
	}

	inline void Store(volatile long* value, long replacement)
	{
#if defined(_MSC_VER)
		_InterlockedExchange(value, replacement);
#else
		__atomic_store_n(value, replacement, __ATOMIC_RELEASE);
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