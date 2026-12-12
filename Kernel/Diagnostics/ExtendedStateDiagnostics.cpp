#include "ExtendedStateDiagnostics.h"

#if defined(_DEBUG) && defined(KERNEL_ARCH_X64)
#include "../KTest/KTest.h"
#include <System/Interrupts/InterruptArchitecture.h>
#include <System/Interrupts/InterruptDispatcher.h>
#include <System/Processes/ThreadManager.h>

extern "C" UINT32 CDECL RunAsyncExtendedStateDiagnostic(VOID_PTR state, UINTN threadIndex);
extern "C" UINT32 CDECL RunKernelExtendedStateDiagnostic();
extern "C" UINT32 CDECL RunX64NonvolatileStatePattern(UINT32(CDECL* callback)());
extern "C" void CDECL ClobberKernelExtendedState();
extern "C" void CDECL RunInitialExtendedStateDiagnosticThread(VOID_PTR argument);

extern "C" UINT32 CDECL YieldForExtendedStateDiagnostic()
{
	return static_cast<UINT32>(Kernel::System::Processes::ThreadManager::Yield());
}

extern "C" UINT32 CDECL ClobberKernelExtendedStateDiagnosticCallback()
{
	ClobberKernelExtendedState();
	return 0;
}

namespace Kernel
{
	namespace System
	{
		namespace Diagnostics
		{
			namespace
			{
				constexpr UINTN ExtendedStateDiagnosticVector = 0xF1;
				volatile UINTN g_extendedStateInterruptCount = 0;

				struct ThreadExtendedStateDiagnosticState
				{
					UINT32 Results[2]{};
				};

				struct ThreadExtendedStateDiagnosticThreadArgument
				{
					ThreadExtendedStateDiagnosticState* State = nullptr;
					UINT32 Pattern = 0;
				};

				struct InitialExtendedStateDiagnosticState
				{
					volatile UINT64 ThreadZeroSeeded = 0;
					volatile UINT64 ThreadOneChecked = 0;
					UINT32 Results[2]{};
				};
				static_assert(__builtin_offsetof(InitialExtendedStateDiagnosticState, ThreadZeroSeeded) == 0);
				static_assert(__builtin_offsetof(InitialExtendedStateDiagnosticState, ThreadOneChecked) == 8);
				static_assert(__builtin_offsetof(InitialExtendedStateDiagnosticState, Results) == 16);
				static_assert(sizeof(UINT64) == 8);
				static_assert(sizeof(UINT32) == 4);
				static_assert(__builtin_offsetof(InitialExtendedStateDiagnosticState, Results) + sizeof(UINT32) == 20);
				static_assert(sizeof(InitialExtendedStateDiagnosticState) == 24);

				struct InitialExtendedStateDiagnosticThreadArgument
				{
					UINT64 StateAddress = 0;
					UINT64 ThreadIndex = 0;
				};
				static_assert(__builtin_offsetof(InitialExtendedStateDiagnosticThreadArgument, StateAddress) == 0);
				static_assert(__builtin_offsetof(InitialExtendedStateDiagnosticThreadArgument, ThreadIndex) == 8);
				static_assert(sizeof(InitialExtendedStateDiagnosticThreadArgument) == 16);

				constexpr UINT32 InitialX87SseResult = 1u;
				constexpr UINT32 InitialAvxResult = 2u;

				struct AsyncExtendedStateDiagnosticState
				{
					volatile UINT64 Progress[2]{};
					UINT64 PeerProgressAtFinish[2]{};
					volatile UINT64 Ready[2]{};
					volatile UINT64 Finished[2]{};
					UINT32 Results[2]{};
				};
				static_assert(__builtin_offsetof(AsyncExtendedStateDiagnosticState, Progress) == 0);
				static_assert(__builtin_offsetof(AsyncExtendedStateDiagnosticState, PeerProgressAtFinish) == 16);
				static_assert(__builtin_offsetof(AsyncExtendedStateDiagnosticState, Ready) == 32);
				static_assert(__builtin_offsetof(AsyncExtendedStateDiagnosticState, Finished) == 48);
				static_assert(__builtin_offsetof(AsyncExtendedStateDiagnosticState, Results) == 64);

				struct AsyncExtendedStateDiagnosticThreadArgument
				{
					AsyncExtendedStateDiagnosticState* State = nullptr;
					UINTN ThreadIndex = 0;
				};

				void ExtendedStateDiagnosticHandler(UINTN, VOID_PTR, VOID_PTR)
				{
					++g_extendedStateInterruptCount;
					ClobberKernelExtendedState();
				}

				void ThreadExtendedStateDiagnosticEntry(VOID_PTR argument)
				{
					auto* threadArgument = static_cast<ThreadExtendedStateDiagnosticThreadArgument*>(argument);
					if (threadArgument == nullptr || threadArgument->State == nullptr ||
						threadArgument->Pattern == 0 || threadArgument->Pattern > 2)
						return;
					threadArgument->State->Results[threadArgument->Pattern - 1] =
						RunX64NonvolatileStatePattern(&YieldForExtendedStateDiagnostic);
				}

				BOOLEAN RunInitialExtendedStateDiagnostics(Console& console)
				{
					using Kernel::System::Interrupts::ExtendedStateFeature;
					using Kernel::System::Interrupts::InterruptArchitecture;
					using Kernel::System::Processes::KernelThreadId;
					using Kernel::System::Processes::KernelThreadInformation;
					using Kernel::System::Processes::KernelThreadState;
					using Kernel::System::Processes::ThreadManager;
					using Kernel::System::Processes::ThreadManagerStatus;

					InitialExtendedStateDiagnosticState state{};
					const UINT64 stateAddress = static_cast<UINT64>(reinterpret_cast<UINTN>(&state));
					InitialExtendedStateDiagnosticThreadArgument arguments[2] =
					{
						{ stateAddress, 0 }, { stateAddress, 1 }
					};
					KernelThreadId threadIds[2]{};
					const ThreadManagerStatus createStatus = ThreadManager::CreateKernelThread(
						&RunInitialExtendedStateDiagnosticThread, &arguments[0], &threadIds[0]);
					const ThreadManagerStatus secondCreateStatus = createStatus == ThreadManagerStatus::Success
						? ThreadManager::CreateKernelThread(&RunInitialExtendedStateDiagnosticThread,
							&arguments[1], &threadIds[1]) : createStatus;
					const ThreadManagerStatus runStatus = createStatus == ThreadManagerStatus::Success
						? ThreadManager::Run() : createStatus;

					BOOLEAN releasePassed = TRUE;
					for (UINTN index = 0; index < 2; ++index)
					{
						KernelThreadInformation information{};
						const ThreadManagerStatus informationStatus = threadIds[index] != 0
							? ThreadManager::GetInformation(threadIds[index], &information)
							: ThreadManagerStatus::InvalidThread;
						const ThreadManagerStatus releaseStatus = informationStatus == ThreadManagerStatus::Success &&
							information.State == KernelThreadState::Terminated
							? ThreadManager::Release(threadIds[index]) : ThreadManagerStatus::InvalidState;
						releasePassed = releasePassed && releaseStatus == ThreadManagerStatus::Success;
					}

					const BOOLEAN threadsCreatedAndCleaned = createStatus == ThreadManagerStatus::Success &&
						secondCreateStatus == ThreadManagerStatus::Success &&
						runStatus == ThreadManagerStatus::Success && releasePassed;
					const BOOLEAN rendezvousPassed = state.ThreadZeroSeeded == 1 && state.ThreadOneChecked == 1;
					const BOOLEAN executionAndRendezvousPassed = threadsCreatedAndCleaned && rendezvousPassed;
					const BOOLEAN initialX87SsePassed = executionAndRendezvousPassed &&
						(state.Results[0] & InitialX87SseResult) != 0 &&
						(state.Results[1] & InitialX87SseResult) != 0;
					const UINT8 featureMask = InterruptArchitecture::GetExtendedStateFeatureMask();
					const BOOLEAN avxAvailable = (featureMask & static_cast<UINT8>(ExtendedStateFeature::Avx)) != 0;
					const BOOLEAN initialAvxPassed = !avxAvailable || (executionAndRendezvousPassed &&
						(state.Results[0] & InitialAvxResult) != 0 &&
						(state.Results[1] & InitialAvxResult) != 0);

					if (createStatus != ThreadManagerStatus::Success ||
						secondCreateStatus != ThreadManagerStatus::Success ||
						runStatus != ThreadManagerStatus::Success || !releasePassed)
						KTest::WriteSerialText(u8"[KTEST detail] fresh-thread extended-state creation, execution, termination, or cleanup failed.\r\n");
					if (!rendezvousPassed)
						KTest::WriteSerialText(u8"[KTEST detail] fresh-thread extended-state bounded seed/check rendezvous failed.\r\n");
					if ((state.Results[0] & InitialX87SseResult) == 0 ||
						(state.Results[1] & InitialX87SseResult) == 0)
						KTest::WriteSerialText(u8"[KTEST detail] fresh-thread initial x87/SSE state check failed for at least one thread.\r\n");
					if (avxAvailable && ((state.Results[0] & InitialAvxResult) == 0 ||
						(state.Results[1] & InitialAvxResult) == 0))
						KTest::WriteSerialText(u8"[KTEST detail] fresh-thread initial AVX/YMM state check failed for at least one thread.\r\n");
					KTest::WriteResult(console, u8"fresh-thread extended-state creation, bounded rendezvous, and cleanup",
						executionAndRendezvousPassed ? u8"PASS" : u8"FAIL");
					KTest::WriteResult(console, u8"new threads start with initialized x87 and SSE state",
						initialX87SsePassed ? u8"PASS" : u8"FAIL");
					KTest::WriteResult(console, u8"new threads start with initialized AVX upper state",
						!avxAvailable ? u8"SKIP (validated AVX extended-state capability unavailable)" :
						(initialAvxPassed ? u8"PASS" : u8"FAIL"));
					return initialX87SsePassed && initialAvxPassed;
				}

				void AsyncExtendedStateDiagnosticEntry(VOID_PTR argument)
				{
					auto* threadArgument = static_cast<AsyncExtendedStateDiagnosticThreadArgument*>(argument);
					if (threadArgument == nullptr || threadArgument->State == nullptr || threadArgument->ThreadIndex > 1)
						return;
					threadArgument->State->Results[threadArgument->ThreadIndex] =
						RunAsyncExtendedStateDiagnostic(threadArgument->State, threadArgument->ThreadIndex);
				}

				void WriteDiagnosticText(Console& console, const CHAR8* text)
				{
					console.Write(text);
				}

				void WriteDiagnosticHex64(Console& console, UINT64 value)
				{
					static constexpr CHAR8 digits[] = u8"0123456789ABCDEF";
					WriteDiagnosticText(console, u8"0x");
					for (INT32 shift = 60; shift >= 0; shift -= 4)
						console.Write(&digits[(value >> shift) & 0xF], 1);
				}
			}

			BOOLEAN RunInterruptExtendedStateDiagnostics(Console& console)
			{
				const BOOLEAN abiNonvolatileStatePassed =
					RunX64NonvolatileStatePattern(&ClobberKernelExtendedStateDiagnosticCallback) == 1;
				KTest::WriteResult(console, u8"ordinary ABI call preserves nonvolatile registers and control state",
					abiNonvolatileStatePassed ? u8"PASS" : u8"FAIL");

				g_extendedStateInterruptCount = 0;
				const auto registrationStatus = Interrupts::InterruptDispatcher::RegisterHandler(
					ExtendedStateDiagnosticVector, ExtendedStateDiagnosticHandler, nullptr);
				const BOOLEAN registered = registrationStatus == Interrupts::InterruptStatus::Success;
				const UINT32 stateResult = registered ? RunKernelExtendedStateDiagnostic() : 0;
				const UINT8 featureMask = Interrupts::InterruptArchitecture::GetExtendedStateFeatureMask();
				const BOOLEAN xsaveAvailable = (featureMask & static_cast<UINT8>(
					Interrupts::ExtendedStateFeature::Xsave)) != 0;
				const BOOLEAN avxAvailable = (featureMask & static_cast<UINT8>(
					Interrupts::ExtendedStateFeature::Avx)) != 0;
				const BOOLEAN x87StateRestored = registered && (stateResult & 1) != 0 &&
					g_extendedStateInterruptCount == 1;
				const BOOLEAN sseMxcsrStateRestored = registered && (stateResult & 2) != 0 &&
					g_extendedStateInterruptCount == 1;
				const BOOLEAN avxStateRestored = !avxAvailable || (stateResult & 4) != 0;
				const auto removalStatus = registered
					? Interrupts::InterruptDispatcher::UnregisterHandler(ExtendedStateDiagnosticVector)
					: Interrupts::InterruptStatus::HandlerNotRegistered;
				const BOOLEAN removed = removalStatus == Interrupts::InterruptStatus::Success;
				const BOOLEAN passed = abiNonvolatileStatePassed && x87StateRestored &&
					sseMxcsrStateRestored && avxStateRestored && removed;
				KTest::WriteResult(console, u8"x87 state survives interrupt-handler clobber",
					x87StateRestored ? u8"PASS" : u8"FAIL");
				KTest::WriteResult(console, u8"SSE and MXCSR state survive interrupt-handler clobber",
					sseMxcsrStateRestored ? u8"PASS" : u8"FAIL");
				KTest::WriteResult(console, u8"XSAVE state restoration",
					!xsaveAvailable ? u8"SKIP (FXSAVE fallback)" :
					(x87StateRestored && sseMxcsrStateRestored ? u8"PASS" : u8"FAIL"));
				KTest::WriteResult(console, u8"AVX YMM state survives interrupt-handler clobber",
					!avxAvailable ? u8"SKIP (CPU or bounded state unavailable)" :
					((stateResult & 4) != 0 ? u8"PASS" : u8"FAIL"));
				return passed;
			}

			BOOLEAN RunThreadExtendedStateDiagnostics(Console& console)
			{
				using Kernel::System::Processes::KernelThreadId;
				using Kernel::System::Processes::KernelThreadInformation;
				using Kernel::System::Processes::KernelThreadState;
				using Kernel::System::Processes::ThreadManager;
				using Kernel::System::Processes::ThreadManagerStatus;

				ThreadExtendedStateDiagnosticState extendedState{};
				ThreadExtendedStateDiagnosticThreadArgument extendedStateArguments[2] =
				{
					{ &extendedState, 1 }, { &extendedState, 2 }
				};
				KernelThreadId extendedStateThreadIds[2]{};
				const ThreadManagerStatus extendedStateCreateStatus = ThreadManager::CreateKernelThread(
					&ThreadExtendedStateDiagnosticEntry, &extendedStateArguments[0], &extendedStateThreadIds[0]);
				const ThreadManagerStatus extendedStateSecondCreateStatus =
					extendedStateCreateStatus == ThreadManagerStatus::Success
					? ThreadManager::CreateKernelThread(&ThreadExtendedStateDiagnosticEntry,
						&extendedStateArguments[1], &extendedStateThreadIds[1]) : extendedStateCreateStatus;
				const ThreadManagerStatus extendedStateRunStatus =
					extendedStateCreateStatus == ThreadManagerStatus::Success
					? ThreadManager::Run() : extendedStateCreateStatus;
				BOOLEAN extendedStateReleasePassed = TRUE;
				for (UINTN index = 0; index < 2; ++index)
				{
					KernelThreadInformation information{};
					const ThreadManagerStatus informationStatus = extendedStateThreadIds[index] != 0
						? ThreadManager::GetInformation(extendedStateThreadIds[index], &information)
						: ThreadManagerStatus::InvalidThread;
					const ThreadManagerStatus releaseStatus = informationStatus == ThreadManagerStatus::Success &&
						information.State == KernelThreadState::Terminated
						? ThreadManager::Release(extendedStateThreadIds[index]) : ThreadManagerStatus::InvalidState;
					extendedStateReleasePassed = extendedStateReleasePassed &&
						releaseStatus == ThreadManagerStatus::Success;
				}
				const BOOLEAN perThreadExtendedStatePassed =
					extendedStateCreateStatus == ThreadManagerStatus::Success &&
					extendedStateSecondCreateStatus == ThreadManagerStatus::Success &&
					extendedStateRunStatus == ThreadManagerStatus::Success &&
					extendedState.Results[0] == 1 && extendedState.Results[1] == 1 &&
					extendedStateReleasePassed;
				KTest::WriteResult(console, u8"Per-thread extended-state ownership across cooperative switches",
					perThreadExtendedStatePassed ? u8"PASS" : u8"FAIL");

				const BOOLEAN initialExtendedStatePassed = RunInitialExtendedStateDiagnostics(console);
				return perThreadExtendedStatePassed && initialExtendedStatePassed;
			}

			BOOLEAN RunAsyncExtendedStateDiagnostics(Console& console)
			{
				using Kernel::System::Processes::KernelThreadId;
				using Kernel::System::Processes::KernelThreadInformation;
				using Kernel::System::Processes::KernelThreadState;
				using Kernel::System::Processes::ThreadManager;
				using Kernel::System::Processes::ThreadManagerStatus;

				AsyncExtendedStateDiagnosticState extendedState{};
				AsyncExtendedStateDiagnosticThreadArgument extendedStateArguments[2] =
				{
					{ &extendedState, 0 }, { &extendedState, 1 }
				};
				KernelThreadId extendedStateThreadIds[2]{};
				const ThreadManagerStatus extendedStateCreateStatus = ThreadManager::CreateKernelThread(
					&AsyncExtendedStateDiagnosticEntry, &extendedStateArguments[0], &extendedStateThreadIds[0]);
				const ThreadManagerStatus extendedStateSecondCreateStatus =
					extendedStateCreateStatus == ThreadManagerStatus::Success
					? ThreadManager::CreateKernelThread(&AsyncExtendedStateDiagnosticEntry,
						&extendedStateArguments[1], &extendedStateThreadIds[1]) : extendedStateCreateStatus;
				const ThreadManagerStatus extendedStateRunStatus =
					extendedStateCreateStatus == ThreadManagerStatus::Success
					? ThreadManager::Run() : extendedStateCreateStatus;
				BOOLEAN extendedStateReleasePassed = TRUE;
				for (UINTN index = 0; index < 2; ++index)
				{
					KernelThreadInformation information{};
					const ThreadManagerStatus informationStatus = extendedStateThreadIds[index] != 0
						? ThreadManager::GetInformation(extendedStateThreadIds[index], &information)
						: ThreadManagerStatus::InvalidThread;
					const ThreadManagerStatus releaseStatus = informationStatus == ThreadManagerStatus::Success &&
						information.State == KernelThreadState::Terminated
						? ThreadManager::Release(extendedStateThreadIds[index]) : ThreadManagerStatus::InvalidState;
					extendedStateReleasePassed = extendedStateReleasePassed &&
						releaseStatus == ThreadManagerStatus::Success;
				}
				const UINT8 extendedStateFeatures =
					Interrupts::InterruptArchitecture::GetExtendedStateFeatureMask();
				const BOOLEAN avxAvailable = (extendedStateFeatures & static_cast<UINT8>(
					Interrupts::ExtendedStateFeature::Avx)) != 0;
				const BOOLEAN extendedStateExecutionPassed =
					extendedStateCreateStatus == ThreadManagerStatus::Success &&
					extendedStateSecondCreateStatus == ThreadManagerStatus::Success &&
					extendedStateRunStatus == ThreadManagerStatus::Success && extendedStateReleasePassed &&
					extendedState.Progress[0] != 0 && extendedState.Progress[1] != 0 &&
					extendedState.PeerProgressAtFinish[0] != 0 && extendedState.PeerProgressAtFinish[1] != 0 &&
					extendedState.Ready[0] == 1 && extendedState.Ready[1] == 1 &&
					extendedState.Finished[0] == 1 && extendedState.Finished[1] == 1;
				const BOOLEAN x87ResultsPassed = extendedStateExecutionPassed &&
					(extendedState.Results[0] & 0x1u) != 0 && (extendedState.Results[1] & 0x1u) != 0;
				const BOOLEAN sseResultsPassed = extendedStateExecutionPassed &&
					(extendedState.Results[0] & 0x2u) != 0 && (extendedState.Results[1] & 0x2u) != 0;
				const BOOLEAN avxResultsPassed = extendedStateExecutionPassed &&
					(extendedState.Results[0] & 0x4u) != 0 && (extendedState.Results[1] & 0x4u) != 0;
				const BOOLEAN extendedStateAvxPassed = !avxAvailable || avxResultsPassed;
				KTest::WriteResult(console, u8"x87 state survives asynchronous preemption",
					x87ResultsPassed ? u8"PASS" : u8"FAIL");
				KTest::WriteResult(console, u8"SSE and MXCSR state survive asynchronous preemption",
					sseResultsPassed ? u8"PASS" : u8"FAIL");
				if (!x87ResultsPassed || !sseResultsPassed || (avxAvailable && !avxResultsPassed))
				{
					WriteDiagnosticText(console, u8"[KTEST detail] async xstate run/status=");
					WriteDiagnosticHex64(console, static_cast<UINT64>(extendedStateRunStatus));
					WriteDiagnosticText(console, u8" results=");
					WriteDiagnosticHex64(console, extendedState.Results[0]);
					WriteDiagnosticText(console, u8"/");
					WriteDiagnosticHex64(console, extendedState.Results[1]);
					WriteDiagnosticText(console, u8" progress=");
					WriteDiagnosticHex64(console, extendedState.Progress[0]);
					WriteDiagnosticText(console, u8"/");
					WriteDiagnosticHex64(console, extendedState.Progress[1]);
					WriteDiagnosticText(console, u8" peers=");
					WriteDiagnosticHex64(console, extendedState.PeerProgressAtFinish[0]);
					WriteDiagnosticText(console, u8"/");
					WriteDiagnosticHex64(console, extendedState.PeerProgressAtFinish[1]);
					WriteDiagnosticText(console, u8"\r\n");
				}
				KTest::WriteResult(console, u8"AVX YMM state survives asynchronous preemption",
					!avxAvailable ? u8"SKIP (validated AVX extended-state capability unavailable)" :
					(avxResultsPassed ? u8"PASS" : u8"FAIL"));
				return x87ResultsPassed && sseResultsPassed && extendedStateAvxPassed;
			}
		}
	}
}
#endif
