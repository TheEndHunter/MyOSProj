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
	enum class ExecutionContext : UINT8
	{
		PassiveThread,
		Syscall,
		MaskableInterrupt,
		SynchronousFault,
		Emergency
	};

	struct State
	{
		UINT32 DisableDepth = 0;
		UINT32 InterruptNesting = 0;
		BOOLEAN ReschedulePending = FALSE;
		BOOLEAN AccountingValid = TRUE;
		ExecutionContext Context = ExecutionContext::PassiveThread;
		UINT32 ContextNesting = 0;
		UINT64 OriginalInterruptState = 0;
	};

	struct PerCpuState
	{
		volatile long DisableDepth = 0;
		volatile long InterruptNesting = 0;
		volatile long ReschedulePending = 0;
		volatile long AccountingValid = 1;
		volatile long ContextNesting = 0;
		volatile long Context = static_cast<long>(ExecutionContext::PassiveThread);
		volatile long OriginalInterruptStateLow = 0;
		volatile long OriginalInterruptStateHigh = 0;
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

	inline UINT32 Load(const volatile long* value);
	inline long CompareExchange(volatile long* value, long replacement, long expected);
	inline void Store(volatile long* value, long replacement);

	namespace Detail
	{
		inline UINT64 ReadOriginalInterruptState(const PerCpuState& cpu)
		{
			const UINT64 low = Load(&cpu.OriginalInterruptStateLow);
			const UINT64 high = Load(&cpu.OriginalInterruptStateHigh);
			return low | (high << 32);
		}

		inline void WriteOriginalInterruptState(PerCpuState& cpu, UINT64 value)
		{
			Store(&cpu.OriginalInterruptStateLow, static_cast<long>(value & 0xFFFFFFFFULL));
			Store(&cpu.OriginalInterruptStateHigh, static_cast<long>(value >> 32));
		}

		inline void Invalidate(PerCpuState& cpu)
		{
			Store(&cpu.AccountingValid, 0);
			Store(&cpu.Context, static_cast<long>(ExecutionContext::Emergency));
		}

		inline BOOLEAN IsValidTransition(ExecutionContext previousContext, ExecutionContext context)
		{
			switch (previousContext)
			{
			case ExecutionContext::PassiveThread:
				return context != ExecutionContext::PassiveThread;
			case ExecutionContext::Syscall:
				return context == ExecutionContext::MaskableInterrupt ||
					context == ExecutionContext::SynchronousFault || context == ExecutionContext::Emergency;
			case ExecutionContext::MaskableInterrupt:
				return context == ExecutionContext::SynchronousFault || context == ExecutionContext::Emergency;
			case ExecutionContext::SynchronousFault:
				return context == ExecutionContext::Emergency;
			case ExecutionContext::Emergency:
			default:
				return FALSE;
			}
		}

		inline void CopyState(PerCpuState& destination, const PerCpuState& source)
		{
			Store(&destination.DisableDepth, static_cast<long>(Load(&source.DisableDepth)));
			Store(&destination.InterruptNesting, static_cast<long>(Load(&source.InterruptNesting)));
			Store(&destination.ReschedulePending, static_cast<long>(Load(&source.ReschedulePending)));
			Store(&destination.AccountingValid, static_cast<long>(Load(&source.AccountingValid)));
			Store(&destination.ContextNesting, static_cast<long>(Load(&source.ContextNesting)));
			Store(&destination.Context, static_cast<long>(Load(&source.Context)));
			WriteOriginalInterruptState(destination, ReadOriginalInterruptState(source));
		}

		inline BOOLEAN EnterExecutionContext(PerCpuState& cpu, ExecutionContext context,
			UINT64 originalInterruptState, ExecutionContext* previousContext,
			UINT64* previousInterruptState)
		{
			if (previousContext == nullptr || previousInterruptState == nullptr ||
				context == ExecutionContext::PassiveThread ||
				static_cast<UINTN>(context) > static_cast<UINTN>(ExecutionContext::Emergency) ||
				Load(&cpu.AccountingValid) == 0)
			{
				Invalidate(cpu);
				return FALSE;
			}

			const long previousContextValue = static_cast<long>(Load(&cpu.Context));
			if (previousContextValue < static_cast<long>(ExecutionContext::PassiveThread) ||
				previousContextValue > static_cast<long>(ExecutionContext::Emergency) ||
				!IsValidTransition(static_cast<ExecutionContext>(previousContextValue), context))
			{
				Invalidate(cpu);
				return FALSE;
			}

			UINT32 nesting = Load(&cpu.ContextNesting);
			while (nesting != 0x7FFFFFFFU)
			{
				if (static_cast<UINT32>(CompareExchange(&cpu.ContextNesting,
					static_cast<long>(nesting + 1), static_cast<long>(nesting))) == nesting)
				{
					*previousContext = static_cast<ExecutionContext>(previousContextValue);
					*previousInterruptState = ReadOriginalInterruptState(cpu);
					WriteOriginalInterruptState(cpu, originalInterruptState);
					Store(&cpu.Context, static_cast<long>(context));
					return TRUE;
				}
				nesting = Load(&cpu.ContextNesting);
			}

			Invalidate(cpu);
			return FALSE;
		}

		inline void ExitExecutionContext(PerCpuState& cpu, ExecutionContext context,
			ExecutionContext previousContext, UINT64 previousInterruptState)
		{
			UINT32 nesting = Load(&cpu.ContextNesting);
			while (nesting != 0)
			{
				if (static_cast<UINT32>(CompareExchange(&cpu.ContextNesting,
					static_cast<long>(nesting - 1), static_cast<long>(nesting))) == nesting)
				{
					if (Load(&cpu.AccountingValid) == 0 ||
						Load(&cpu.Context) != static_cast<UINT32>(context))
					{
						Invalidate(cpu);
						return;
					}
					WriteOriginalInterruptState(cpu, previousInterruptState);
					Store(&cpu.Context, static_cast<long>(previousContext));
					return;
				}
				nesting = Load(&cpu.ContextNesting);
			}
			Invalidate(cpu);
		}

#if defined(_DEBUG)
		inline BOOLEAN VerifyInvalidTransitionsForTesting()
		{
			PerCpuState overflowState{};
			Store(&overflowState.ContextNesting, 0x7FFFFFFF);
			ExecutionContext previousContext = ExecutionContext::PassiveThread;
			UINT64 previousInterruptState = 0;
			const BOOLEAN overflowRejected = !EnterExecutionContext(overflowState,
				ExecutionContext::MaskableInterrupt, 0, &previousContext, &previousInterruptState) &&
				Load(&overflowState.AccountingValid) == 0;

			PerCpuState underflowState{};
			ExitExecutionContext(underflowState, ExecutionContext::MaskableInterrupt,
				ExecutionContext::PassiveThread, 0);
			const BOOLEAN underflowRejected = Load(&underflowState.AccountingValid) == 0;

			PerCpuState transitionState{};
			ExecutionContext transitionPreviousContext = ExecutionContext::PassiveThread;
			UINT64 transitionPreviousInterruptState = 0;
			const BOOLEAN initialEntry = EnterExecutionContext(transitionState,
				ExecutionContext::MaskableInterrupt, 0, &transitionPreviousContext,
				&transitionPreviousInterruptState);
			const BOOLEAN invalidTransitionRejected = initialEntry &&
				!EnterExecutionContext(transitionState, ExecutionContext::Syscall, 0,
					&transitionPreviousContext, &transitionPreviousInterruptState) &&
				Load(&transitionState.AccountingValid) == 0;
			return overflowRejected && underflowRejected && invalidTransitionRejected;
		}
#endif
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

	inline State GetState(PerCpuState& cpu)
	{
		State state{};
		state.DisableDepth = Load(&cpu.DisableDepth);
		state.InterruptNesting = Load(&cpu.InterruptNesting);
		state.ReschedulePending = Load(&cpu.ReschedulePending) != 0;
		state.AccountingValid = Load(&cpu.AccountingValid) != 0;
		state.Context = static_cast<ExecutionContext>(Load(&cpu.Context));
		state.ContextNesting = Load(&cpu.ContextNesting);
		state.OriginalInterruptState = Detail::ReadOriginalInterruptState(cpu);
		return state;
	}

	inline State GetState()
	{
		return GetState(CurrentCpuState());
	}

	inline BOOLEAN CanBlock(const State& state)
	{
		return state.AccountingValid && state.DisableDepth == 0 && state.InterruptNesting == 0 &&
			state.Context == ExecutionContext::PassiveThread;
	}

	inline BOOLEAN CanBlock()
	{
		return CanBlock(GetState());
	}

	inline BOOLEAN CanAllocate(const State& state)
	{
		return state.AccountingValid && state.DisableDepth == 0 && state.InterruptNesting == 0 &&
			(state.Context == ExecutionContext::PassiveThread || state.Context == ExecutionContext::Syscall);
	}

	inline BOOLEAN CanAllocate()
	{
		return CanAllocate(GetState());
	}

	inline BOOLEAN CanSchedule(const State& state)
	{
		return state.AccountingValid && state.DisableDepth == 0 && state.InterruptNesting == 0 &&
			state.Context == ExecutionContext::PassiveThread;
	}

	inline BOOLEAN CanSchedule()
	{
		return CanSchedule(GetState());
	}

	inline BOOLEAN IsSchedulingAllowed()
	{
		return CanSchedule();
	}

	class ExecutionContextScope
	{
		PerCpuState* Cpu = nullptr;
		ExecutionContext Context = ExecutionContext::PassiveThread;
		ExecutionContext PreviousContext = ExecutionContext::PassiveThread;
		UINT64 PreviousInterruptState = 0;
		BOOLEAN IsActive = FALSE;

	public:
		ExecutionContextScope(ExecutionContext context, UINT64 originalInterruptState)
			: ExecutionContextScope(context, originalInterruptState, CurrentCpuState())
		{
		}

		ExecutionContextScope(ExecutionContext context, UINT64 originalInterruptState,
			PerCpuState& cpu) : Cpu(&cpu), Context(context)
		{
			IsActive = Detail::EnterExecutionContext(cpu, context, originalInterruptState,
				&PreviousContext, &PreviousInterruptState);
		}

		~ExecutionContextScope()
		{
			if (IsActive && Cpu != nullptr)
				Detail::ExitExecutionContext(*Cpu, Context, PreviousContext, PreviousInterruptState);
		}

		BOOLEAN Active() const { return IsActive; }
		ExecutionContextScope(const ExecutionContextScope&) = delete;
		ExecutionContextScope& operator=(const ExecutionContextScope&) = delete;
	};

	class InterruptScope
	{
	public:
		InterruptScope() { EnterInterrupt(); }
		~InterruptScope() { ExitInterrupt(); }
		InterruptScope(const InterruptScope&) = delete;
		InterruptScope& operator=(const InterruptScope&) = delete;
	};
}