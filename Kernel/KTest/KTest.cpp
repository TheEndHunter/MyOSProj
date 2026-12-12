
#include "KTest.h"

#include <LibCommon/CheckedArithmetic.h>
#include <System/Boot/BootInformation.h>
#include <System/Interrupts/InterruptDispatcher.h>
#include <System/Interrupts/InterruptArchitecture.h>
#include <System/Interrupts/ExceptionDispatcher.h>
#include <Graphics/RenderContext.h>
#include <System/KernelConsole.h>
#include <System/IO/KernelSerial.h>
#include <System/MemoryManagement/Allocator.h>
#include <System/MemoryManagement/MemFuncs.h>
#include <System/Memory/VirtualMemoryManager.h>
#include <System/MemoryManagement/GDT/GDT.h>
#include <System/Processes/ProcessManager.h>
#include <System/Processes/ThreadManager.h>
#include <System/Processes/SyscallDispatcher.h>
#include <System/Processes/SecurityManager.h>
#include <System/Architecture/CpuArchitecture.h>
#include <System/Architecture/CpuManager.h>
#include <System/Synchronization/Preemption.h>
#include <System/Time/KernelClock.h>
#include <System/IO/PciEcam.h>
#include <System/IO/Drivers/Ahci.h>
#include <System/IO/Drivers/AtaPio.h>

namespace Kernel
{
	namespace System
	{
		namespace KTest
		{
#if defined(_DEBUG)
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

#endif

			void WriteSerialText(const CHAR8* text)
			{
				if (text == nullptr || !KernelSerial::IsInitialized())
					return;

				UINTN length = 0;
				while (text[length] != u8'\0')
					++length;
				KernelSerial::Write(text, length);
			}

			const CHAR8* GetResultColor(const CHAR8* result)
			{
				if (result == nullptr)
					return nullptr;
				if (result[0] == u8'P' && result[1] == u8'A' && result[2] == u8'S' && result[3] == u8'S')
					return u8"\x1B[32m";
				if (result[0] == u8'S' && result[1] == u8'K' && result[2] == u8'I' && result[3] == u8'P')
					return u8"\x1B[33m";
				return u8"\x1B[31m";
			}

			ConsoleColour GetResultConsoleColour(const CHAR8* result)
			{
				if (result != nullptr && result[0] == u8'P' && result[1] == u8'A' && result[2] == u8'S' && result[3] == u8'S')
					return ConsoleColour::LightGreen;
				if (result != nullptr && result[0] == u8'S' && result[1] == u8'K' && result[2] == u8'I' && result[3] == u8'P')
					return ConsoleColour::LightBrown;

				return ConsoleColour::LightRed;
			}

			void WriteResult(Console& console, const CHAR8* name, const CHAR8* result)
			{
				const CHAR8* color = GetResultColor(result);
				if (color != nullptr)
					WriteSerialText(color);
				const BOOLEAN consoleColorSet = color != nullptr &&
					console.SetConsoleForeground(GetResultConsoleColour(result)) == Console::Status::Success;
				console.Write(u8"[KTEST] ");
				console.Write(name);
				console.Write(u8": ");
				console.Write(result);
				if (color != nullptr)
				{
					if (consoleColorSet)
						console.ResetConsoleColour();
					WriteSerialText(u8"\x1B[0m");
				}
				console.Write(u8"\r\n");
			}

			void WriteEarlyResult(const CHAR8* name, const CHAR8* result)
			{
				const CHAR8* color = GetResultColor(result);
				if (color != nullptr)
					WriteSerialText(color);
				WriteSerialText(u8"[KTEST] ");
				WriteSerialText(name);
				WriteSerialText(u8": ");
				WriteSerialText(result);
				if (color != nullptr)
					WriteSerialText(u8"\x1B[0m");
				WriteSerialText(u8"\r\n");
			}

#if defined(_DEBUG)
			namespace
			{
#if defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
				BOOLEAN HasSupervisorWritableNxKernelStack(UINT64 baseAddress, UINT64 topAddress);
				BOOLEAN GuardedStackReservationsAreDisjoint(UINT64 firstLowerGuard, UINT64 firstUpperGuard,
					UINT64 secondLowerGuard, UINT64 secondUpperGuard);
#endif
				struct TimedEventSignalDiagnosticState
				{
					Kernel::System::Processes::KernelEvent* Event = nullptr;
					UINT64 DelayMilliseconds = 0;
					Kernel::System::Processes::ThreadManagerStatus SleepStatus =
						Kernel::System::Processes::ThreadManagerStatus::InvalidState;
					Kernel::System::Processes::ThreadManagerStatus SignalStatus =
						Kernel::System::Processes::ThreadManagerStatus::InvalidState;
				};

				struct TimedWaitWorkerDiagnosticState
				{
					Kernel::System::Processes::KernelEvent* Event = nullptr;
					Kernel::System::Processes::KernelThreadId ThreadId = 0;
					UINT64 DurationMilliseconds = 0;
					Kernel::System::Processes::ThreadManagerStatus WaitStatus =
						Kernel::System::Processes::ThreadManagerStatus::InvalidState;
					Kernel::System::Processes::ThreadManagerStatus SleepStatus =
						Kernel::System::Processes::ThreadManagerStatus::InvalidState;
					Kernel::System::Processes::ThreadManagerStatus WakeStatus =
						Kernel::System::Processes::ThreadManagerStatus::InvalidState;
					Kernel::System::Processes::ThreadManagerStatus QueryStatus =
						Kernel::System::Processes::ThreadManagerStatus::InvalidState;
					volatile UINTN CompletionCount = 0;
					volatile UINTN CallbackCount = 0;
				};

				void TimedEventSignalDiagnosticEntry(VOID_PTR argument)
				{
					auto* state = static_cast<TimedEventSignalDiagnosticState*>(argument);
					if (state == nullptr || state->Event == nullptr)
						return;
					state->SleepStatus = Kernel::System::Processes::ThreadManager::SleepForMilliseconds(
						state->DelayMilliseconds);
					if (state->SleepStatus == Kernel::System::Processes::ThreadManagerStatus::Success)
						state->SignalStatus = Kernel::System::Processes::ThreadManager::SignalEvent(*state->Event);
				}

				void TimedEventWaitDiagnosticEntry(VOID_PTR argument)
				{
					auto* state = static_cast<TimedWaitWorkerDiagnosticState*>(argument);
					if (state == nullptr || state->Event == nullptr)
						return;
					state->WaitStatus = Kernel::System::Processes::ThreadManager::WaitForEventFor(
						*state->Event, state->DurationMilliseconds);
					++state->CompletionCount;
				}

				void TimedSleepDiagnosticEntry(VOID_PTR argument)
				{
					auto* state = static_cast<TimedWaitWorkerDiagnosticState*>(argument);
					if (state == nullptr)
						return;
					state->SleepStatus = Kernel::System::Processes::ThreadManager::SleepForMilliseconds(
						state->DurationMilliseconds);
					++state->CompletionCount;
				}

				void TimedWaitWakeByIdDiagnosticEntry(VOID_PTR argument)
				{
					auto* state = static_cast<TimedWaitWorkerDiagnosticState*>(argument);
					if (state == nullptr || state->ThreadId == 0)
						return;
					for (;;)
					{
						Kernel::System::Processes::KernelThreadInformation information{};
						state->QueryStatus = Kernel::System::Processes::ThreadManager::GetInformation(
							state->ThreadId, &information);
						if (state->QueryStatus != Kernel::System::Processes::ThreadManagerStatus::Success)
							return;
						if (information.State == Kernel::System::Processes::KernelThreadState::Blocked)
							break;
						state->QueryStatus = Kernel::System::Processes::ThreadManager::Yield();
						if (state->QueryStatus != Kernel::System::Processes::ThreadManagerStatus::Success)
							return;
					}
					state->WakeStatus = Kernel::System::Processes::ThreadManager::Wake(state->ThreadId);
				}

				void TimedWaitContextSwitchSignalDiagnostic(VOID_PTR argument)
				{
					auto* state = static_cast<TimedWaitWorkerDiagnosticState*>(argument);
					if (state != nullptr && state->Event != nullptr)
						state->WakeStatus = Kernel::System::Processes::ThreadManager::SignalEvent(*state->Event);
				}

				void TimedWaitTimeoutSignalDiagnosticCallback(VOID_PTR context)
				{
					auto* state = static_cast<TimedWaitWorkerDiagnosticState*>(context);
					if (state == nullptr || state->Event == nullptr || state->ThreadId == 0 || state->CallbackCount != 0)
						return;
					Kernel::System::Processes::KernelThreadInformation information{};
					state->QueryStatus = Kernel::System::Processes::ThreadManager::GetInformation(
						state->ThreadId, &information);
					if (state->QueryStatus == Kernel::System::Processes::ThreadManagerStatus::Success &&
						information.State == Kernel::System::Processes::KernelThreadState::Ready)
					{
						state->WakeStatus = Kernel::System::Processes::ThreadManager::SignalEvent(*state->Event);
						state->CallbackCount = 1;
					}
				}

				void TimedWaitClockFailureArmerDiagnosticEntry(VOID_PTR argument)
				{
					auto* state = static_cast<TimedWaitWorkerDiagnosticState*>(argument);
					if (state == nullptr || state->ThreadId == 0)
						return;
					for (;;)
					{
						Kernel::System::Processes::KernelThreadInformation information{};
						state->QueryStatus = Kernel::System::Processes::ThreadManager::GetInformation(
							state->ThreadId, &information);
						if (state->QueryStatus != Kernel::System::Processes::ThreadManagerStatus::Success)
							return;
						if (information.State == Kernel::System::Processes::KernelThreadState::Blocked)
							break;
						state->QueryStatus = Kernel::System::Processes::ThreadManager::Yield();
						if (state->QueryStatus != Kernel::System::Processes::ThreadManagerStatus::Success)
							return;
					}
					state->WakeStatus = Kernel::System::Processes::ThreadManager::FailNextTimedWakeClockReadForTesting();
				}

				void TimedWaitMaskedExpiryDiagnosticEntry(VOID_PTR argument)
				{
					auto* state = static_cast<TimedWaitWorkerDiagnosticState*>(argument);
					if (state == nullptr || state->ThreadId == 0)
						return;
					for (;;)
					{
						Kernel::System::Processes::KernelThreadInformation information{};
						state->QueryStatus = Kernel::System::Processes::ThreadManager::GetInformation(
							state->ThreadId, &information);
						if (state->QueryStatus != Kernel::System::Processes::ThreadManagerStatus::Success)
							return;
						if (information.State == Kernel::System::Processes::KernelThreadState::Blocked)
							break;
						state->QueryStatus = Kernel::System::Processes::ThreadManager::Yield();
						if (state->QueryStatus != Kernel::System::Processes::ThreadManagerStatus::Success)
							return;
					}
					
					using Kernel::System::Architecture::CpuArchitecture;
					using Kernel::System::Architecture::CpuArchitectureStatus;
					using Kernel::System::Architecture::CpuInterruptState;
					CpuInterruptState savedState{};
					if (CpuArchitecture::SaveAndDisableInterrupts(&savedState) != CpuArchitectureStatus::Success)
					{
						state->SleepStatus = Kernel::System::Processes::ThreadManagerStatus::UnsupportedArchitecture;
						return;
					}
					Kernel::System::Time::MonotonicClockReading reading{};
					UINT64 deadlineTicks = 0;
					if (Kernel::System::Time::KernelClock::ReadMonotonicClock(&reading) !=
						Kernel::System::Time::MonotonicClockStatus::Success ||
						Kernel::System::Time::KernelClock::ComputeDeadlineTicks(reading, 300, &deadlineTicks) !=
						Kernel::System::Time::MonotonicClockStatus::Success)
					{
						CpuArchitecture::RestoreInterrupts(savedState);
						state->SleepStatus = Kernel::System::Processes::ThreadManagerStatus::ClockUnavailable;
						return;
					}
					UINT64 currentTicks = reading.Ticks;
					BOOLEAN expiryObserved = currentTicks >= deadlineTicks;
					while (!expiryObserved && Kernel::System::Time::KernelClock::ReadMonotonicTicks(&currentTicks) ==
						Kernel::System::Time::MonotonicClockStatus::Success)
						expiryObserved = currentTicks >= deadlineTicks;
					const CpuArchitectureStatus restoreStatus = CpuArchitecture::RestoreInterrupts(savedState);
					state->SleepStatus = restoreStatus == CpuArchitectureStatus::Success && expiryObserved
						? Kernel::System::Processes::ThreadManagerStatus::Success
						: restoreStatus == CpuArchitectureStatus::Success
							? Kernel::System::Processes::ThreadManagerStatus::ClockUnavailable
							: Kernel::System::Processes::ThreadManagerStatus::UnsupportedArchitecture;
				}

				struct ThreadManagerDiagnosticState
				{
					UINTN EntryCount = 0;
					UINTN ResumeCount = 0;
					Kernel::System::Processes::ThreadManagerStatus YieldStatus =
						Kernel::System::Processes::ThreadManagerStatus::InvalidState;
				};

				void CooperativeThreadDiagnosticEntry(VOID_PTR argument)
				{
					auto* state = static_cast<ThreadManagerDiagnosticState*>(argument);
					if (state == nullptr)
						return;
					++state->EntryCount;
					state->YieldStatus = Kernel::System::Processes::ThreadManager::Yield();
					++state->ResumeCount;
				}

				struct ThreadEventDiagnosticState
				{
					Kernel::System::Processes::KernelEvent* Event = nullptr;
					Kernel::System::Processes::KernelThreadId WaiterIds[2]{};
					UINTN WaiterCount = 0;
					Kernel::System::Processes::ThreadManagerStatus WaitStatus =
						Kernel::System::Processes::ThreadManagerStatus::InvalidState;
					Kernel::System::Processes::ThreadManagerStatus SignalStatus =
						Kernel::System::Processes::ThreadManagerStatus::InvalidState;
					Kernel::System::Processes::ThreadManagerStatus QueryStatus =
						Kernel::System::Processes::ThreadManagerStatus::InvalidState;
					UINTN CompletedWaits = 0;
				};

				void ThreadEventWaitDiagnosticEntry(VOID_PTR argument)
				{
					auto* state = static_cast<ThreadEventDiagnosticState*>(argument);
					if (state == nullptr || state->Event == nullptr)
						return;
					state->WaitStatus = Kernel::System::Processes::ThreadManager::WaitForEvent(*state->Event);
					if (state->WaitStatus == Kernel::System::Processes::ThreadManagerStatus::Success)
						++state->CompletedWaits;
				}

				void ThreadEventSignalDiagnosticEntry(VOID_PTR argument)
				{
					auto* state = static_cast<ThreadEventDiagnosticState*>(argument);
					if (state == nullptr || state->Event == nullptr || state->WaiterCount == 0)
						return;
					for (UINTN waiterIndex = 0; waiterIndex < state->WaiterCount; ++waiterIndex)
					{
						for (;;)
						{
							Kernel::System::Processes::KernelThreadInformation information{};
							state->QueryStatus = Kernel::System::Processes::ThreadManager::GetInformation(
								state->WaiterIds[waiterIndex], &information);
							if (state->QueryStatus != Kernel::System::Processes::ThreadManagerStatus::Success)
								return;
							if (information.State == Kernel::System::Processes::KernelThreadState::Blocked)
								break;
							state->QueryStatus = Kernel::System::Processes::ThreadManager::Yield();
							if (state->QueryStatus != Kernel::System::Processes::ThreadManagerStatus::Success)
								return;
						}
					}
					state->SignalStatus = Kernel::System::Processes::ThreadManager::SignalEvent(*state->Event);
				}

				void NoopThreadDiagnosticEntry(VOID_PTR)
				{}

				struct ProcessThreadDiagnosticState
				{
					Kernel::System::Processes::ProcessId ExpectedProcessId = 0;
					Kernel::System::Processes::ProcessId ActualProcessId = 0;
					Kernel::System::Processes::ThreadManagerStatus QueryStatus =
						Kernel::System::Processes::ThreadManagerStatus::InvalidState;
					UINT64 KernelRoot = 0;
					UINT64 ActiveRoot = 0;
				};

				void ProcessThreadDiagnosticEntry(VOID_PTR argument)
				{
					auto* state = static_cast<ProcessThreadDiagnosticState*>(argument);
					if (state == nullptr)
						return;
					state->QueryStatus = Kernel::System::Processes::ThreadManager::GetCurrentProcessId(
						&state->ActualProcessId);
					state->ActiveRoot = Kernel::Memory::VirtualMemoryManager::GetCurrentPageTableRoot();
				}
			}

			BOOLEAN RunSerialReceiveDiagnostics(Console& console,
				KernelSerialStatus serialInitializationStatus)
			{
				const CHAR8* unavailableResult = nullptr;
#if defined(KERNEL_ARCH_X64)
				unavailableResult = u8"SKIP (COM1 unavailable)";
#elif defined(KERNEL_ARCH_ARM64)
				unavailableResult = u8"SKIP (PL011 unavailable)";
#endif
				if (!KernelSerial::IsInitialized() &&
					serialInitializationStatus == KernelSerialStatus::UnsupportedDevice)
				{
					WriteResult(console, u8"serial polling receive capability, empty state, and input validation",
						unavailableResult);
					return TRUE;
				}

				BOOLEAN receiveSupported = FALSE;
				const auto receiveSupportStatus = KernelSerial::IsReceiveSupported(&receiveSupported);
				if (receiveSupportStatus == KernelSerialStatus::UnsupportedDevice && !receiveSupported)
				{
					WriteResult(console, u8"serial polling receive capability, empty state, and input validation",
						unavailableResult);
					return TRUE;
				}
				const auto receiveInitializeStatus = receiveSupportStatus == KernelSerialStatus::Success && receiveSupported
					? KernelSerial::InitializeReceive() : receiveSupportStatus;
				UINT8 receivedByte = 0xA5;
				UINT8 receiveErrors = 0xFF;
				const auto emptyReadStatus = receiveInitializeStatus == KernelSerialStatus::Success
					? KernelSerial::TryReadByte(&receivedByte, &receiveErrors) : receiveInitializeStatus;
				UINTN zeroLengthRead = 1;
				UINTN invalidRead = 0;
				const auto zeroLengthStatus = KernelSerial::Read(nullptr, 0, &zeroLengthRead);
				const auto invalidReadStatus = KernelSerial::Read(nullptr, 1, &invalidRead);
				const auto invalidByteStatus = KernelSerial::TryReadByte(nullptr);
				KernelSerialCapabilities receiveCapabilities{};
				const auto capabilityStatus = KernelSerial::GetCapabilities(&receiveCapabilities);
				const BOOLEAN passed = receiveInitializeStatus == KernelSerialStatus::Success &&
					emptyReadStatus == KernelSerialStatus::ReceiveBufferEmpty &&
					receivedByte == 0 && receiveErrors == 0 &&
					zeroLengthStatus == KernelSerialStatus::Success && zeroLengthRead == 0 &&
					invalidReadStatus == KernelSerialStatus::InvalidParameters &&
					invalidByteStatus == KernelSerialStatus::InvalidParameters &&
					capabilityStatus == KernelSerialStatus::Success &&
					receiveCapabilities.ReceiveSupported && receiveCapabilities.ReceiveEnabled &&
					receiveCapabilities.PollingSupported;
				WriteResult(console, u8"serial polling receive capability, empty state, and input validation",
					passed ? u8"PASS" : u8"FAIL");
				return passed;
			}

			BOOLEAN RunSchedulerStackAllocationRollbackDiagnostic(Console& console)
			{
				using Kernel::System::Processes::ThreadManager;
				using Kernel::System::Processes::ThreadManagerStatus;

				const ThreadManagerStatus allocationFailureArmed =
					ThreadManager::FailNextSchedulerStackAllocationForTesting();
				const ThreadManagerStatus failedRunStatus = allocationFailureArmed == ThreadManagerStatus::Success
					? ThreadManager::Run() : allocationFailureArmed;
				const ThreadManagerStatus recoveryRunStatus = allocationFailureArmed == ThreadManagerStatus::Success
					? ThreadManager::Run() : allocationFailureArmed;
				const BOOLEAN passed = allocationFailureArmed == ThreadManagerStatus::Success &&
					failedRunStatus == ThreadManagerStatus::OutOfMemory &&
					recoveryRunStatus == ThreadManagerStatus::Success;
				WriteResult(console, u8"scheduler stack allocation failure rolls back before retry",
					passed ? u8"PASS" : u8"FAIL");
				return passed;
			}

			BOOLEAN RunSchedulerStackOwnershipDiagnostic(Console& console)
			{
				using Kernel::System::Processes::KernelSchedulerStackBoundsForTesting;
				using Kernel::System::Processes::ThreadManager;
				using Kernel::System::Processes::ThreadManagerStatus;

				KernelSchedulerStackBoundsForTesting bounds{};
				const ThreadManagerStatus boundsStatus = ThreadManager::GetSchedulerStackBoundsForTesting(&bounds);
				const BOOLEAN passed = boundsStatus == ThreadManagerStatus::Success &&
					bounds.StackUsableBaseAddress >= bounds.StackLowerGuardAddress &&
					bounds.StackTopAddress >= bounds.StackUsableBaseAddress &&
					bounds.StackUsableBaseAddress - bounds.StackLowerGuardAddress ==
						Kernel::Memory::VirtualMemoryPageSize &&
					bounds.StackTopAddress - bounds.StackUsableBaseAddress ==
						4 * Kernel::Memory::VirtualMemoryPageSize &&
					(bounds.StackTopAddress & 15) == 0 &&
					bounds.StackUpperGuardAddress == bounds.StackTopAddress &&
					bounds.ObservedStackAddress >= bounds.StackUsableBaseAddress &&
					bounds.ObservedStackAddress < bounds.StackTopAddress &&
					bounds.StackExecutionContextReferences == 1 &&
					bounds.LowerGuardUnmapped && bounds.UpperGuardUnmapped &&
					bounds.SupervisorWritableNx && bounds.ReleasedAfterReturn;
				WriteResult(console, u8"scheduler executes on guarded owned bootstrap stack",
					passed ? u8"PASS" : u8"FAIL");
				if (!passed)
				{
					WriteDiagnosticText(console,
						u8"[KTEST detail] scheduler bounds status/ref/guard/permissions/released=");
					WriteDiagnosticHex64(console, static_cast<UINT64>(boundsStatus));
					WriteDiagnosticText(console, u8"/");
					WriteDiagnosticHex64(console, bounds.StackExecutionContextReferences);
					WriteDiagnosticText(console, u8"/");
					WriteDiagnosticHex64(console, bounds.LowerGuardUnmapped && bounds.UpperGuardUnmapped);
					WriteDiagnosticText(console, u8"/");
					WriteDiagnosticHex64(console, bounds.SupervisorWritableNx);
					WriteDiagnosticText(console, u8"/");
					WriteDiagnosticHex64(console, bounds.ReleasedAfterReturn);
					WriteDiagnosticText(console, u8" addresses=");
					WriteDiagnosticHex64(console, bounds.StackLowerGuardAddress);
					WriteDiagnosticText(console, u8"/");
					WriteDiagnosticHex64(console, bounds.StackUsableBaseAddress);
					WriteDiagnosticText(console, u8"/");
					WriteDiagnosticHex64(console, bounds.StackTopAddress);
					WriteDiagnosticText(console, u8" observed=");
					WriteDiagnosticHex64(console, bounds.ObservedStackAddress);
					WriteDiagnosticText(console, u8"\r\n");
				}
				return passed;
			}

			namespace
			{
				struct YieldState
				{
					Kernel::System::Processes::ThreadManagerStatus Status;
				};

				BOOLEAN YieldForContextSwitchTest()
				{
					YieldState state{};
					state.Status = Kernel::System::Processes::ThreadManager::Yield();
					return state.Status == Kernel::System::Processes::ThreadManagerStatus::Success;
				}

				BOOLEAN SpinForContextSwitchTest(UINT64 durationTicks)
				{
					UINT64 startTicks = 0;
					if (Kernel::System::Interrupts::InterruptArchitecture::ReadLocalTimerTicks(&startTicks) !=
						Kernel::System::Interrupts::InterruptArchitectureStatus::Success)
						return FALSE;

					UINT64 currentTicks = startTicks;
					for (UINTN spin = 0; spin < 100000000; ++spin)
					{
						if (Kernel::System::Interrupts::InterruptArchitecture::ReadLocalTimerTicks(&currentTicks) !=
							Kernel::System::Interrupts::InterruptArchitectureStatus::Success)
							return FALSE;
						if (currentTicks >= startTicks && currentTicks - startTicks >= durationTicks)
							return TRUE;
					}
					return FALSE;
				}

				BOOLEAN g_contextSwitchTestFinished = FALSE;

				void ContextSwitchTestThreadEntry(VOID_PTR)
				{
					const UINT64 spinDurationTicks = 10000000;
					const UINT64 spinDelayTicks = 30000000;
					const BOOLEAN yielded = YieldForContextSwitchTest();
					const BOOLEAN spinSucceeded = SpinForContextSwitchTest(spinDurationTicks);
					const BOOLEAN delaySucceeded = SpinForContextSwitchTest(spinDelayTicks);
					g_contextSwitchTestFinished = yielded && spinSucceeded && delaySucceeded;
				}
			}

			BOOLEAN RunContextSwitchTest(Console& console)
			{
				using namespace Kernel::System::Processes;
				const ThreadManagerStatus createStatus = ThreadManager::CreateKernelThread(
					&ContextSwitchTestThreadEntry, nullptr, nullptr);
				const ThreadManagerStatus runStatus = createStatus == ThreadManagerStatus::Success
					? ThreadManager::Run() : createStatus;
				const BOOLEAN passed = createStatus == ThreadManagerStatus::Success &&
					runStatus == ThreadManagerStatus::Success && g_contextSwitchTestFinished;
				WriteResult(console, u8"cooperative context switch test", passed ? u8"PASS" : u8"FAIL");
				return passed;
			}

			BOOLEAN RunTimedWaitDiagnostics(Console& console)
			{
				using namespace Kernel::System::Processes;
				using Kernel::System::Processes::ThreadManager;
				using Kernel::System::Time::KernelClock;
				using Kernel::System::Time::MonotonicClockReading;
				using Kernel::System::Time::MonotonicClockStatus;
				constexpr UINT64 maximum = ~static_cast<UINT64>(0);
				UINT64 deadlineTicks = 0;
				const MonotonicClockReading fractionalReading{ 100, 3 };
				const MonotonicClockReading wholeReading{ 100, 1000 };
				const BOOLEAN conversionPassed =
					KernelClock::ComputeDeadlineTicks(fractionalReading, 1, &deadlineTicks) ==
						MonotonicClockStatus::Success && deadlineTicks == 101 &&
					KernelClock::ComputeDeadlineTicks(wholeReading, 1001, &deadlineTicks) ==
						MonotonicClockStatus::Success && deadlineTicks == 1101 &&
					KernelClock::ComputeDeadlineTicks({ 42, 0 }, 0, &deadlineTicks) ==
						MonotonicClockStatus::Success && deadlineTicks == 42 &&
					KernelClock::ComputeDeadlineTicks({ 0, maximum }, 1001, &deadlineTicks) ==
						MonotonicClockStatus::InvalidParameters &&
					KernelClock::ComputeDeadlineTicks({ maximum, 1000 }, 1, &deadlineTicks) ==
						MonotonicClockStatus::InvalidParameters &&
					KernelClock::ComputeDeadlineTicks(fractionalReading, 1, nullptr) ==
						MonotonicClockStatus::InvalidParameters;
				WriteResult(console, u8"checked monotonic deadline conversion and overflow rejection",
					conversionPassed ? u8"PASS" : u8"FAIL");

				KernelEvent zeroDurationEvent{};
				const ThreadManagerStatus clockFaultArm = ThreadManager::FailNextWakeDeadlineClockReadForTesting();
				const ThreadManagerStatus zeroSleepStatus = ThreadManager::SleepForMilliseconds(0);
				const ThreadManagerStatus zeroEventStatus = ThreadManager::WaitForEventFor(zeroDurationEvent, 0);
				const ThreadManagerStatus zeroEventSignalStatus = ThreadManager::SignalEvent(zeroDurationEvent);
				const ThreadManagerStatus signaledPositiveEventStatus = ThreadManager::WaitForEventFor(zeroDurationEvent, 1);
				const ThreadManagerStatus zeroEventResetStatus = ThreadManager::ResetEvent(zeroDurationEvent);
				const ThreadManagerStatus clockUnavailableStatus = ThreadManager::SleepForMilliseconds(1);
				const ThreadManagerStatus timerFaultArm = ThreadManager::FailNextWakeDeadlineTimerReadForTesting();
				const ThreadManagerStatus timerUnavailableStatus = ThreadManager::SleepForMilliseconds(1);
				const ThreadManagerStatus zeroEventResignalStatus = ThreadManager::SignalEvent(zeroDurationEvent);
				const ThreadManagerStatus signaledZeroEventStatus = ThreadManager::WaitForEventFor(zeroDurationEvent, 0);
				const BOOLEAN zeroAndAvailabilityPassed = clockFaultArm == ThreadManagerStatus::Success &&
					zeroSleepStatus == ThreadManagerStatus::Success && zeroEventStatus == ThreadManagerStatus::TimedOut &&
					signaledPositiveEventStatus == ThreadManagerStatus::Success &&
					zeroEventResetStatus == ThreadManagerStatus::Success &&
					clockUnavailableStatus == ThreadManagerStatus::ClockUnavailable &&
					timerFaultArm == ThreadManagerStatus::Success &&
					timerUnavailableStatus == ThreadManagerStatus::TimerUnavailable &&
					zeroEventSignalStatus == ThreadManagerStatus::Success &&
					zeroEventResignalStatus == ThreadManagerStatus::Success &&
					signaledZeroEventStatus == ThreadManagerStatus::Success;
				WriteResult(console, u8"zero-duration operations and unavailable clock/timer status",
					zeroAndAvailabilityPassed ? u8"PASS" : u8"FAIL");

				KernelEvent boundaryEvent{};
				TimedWaitWorkerDiagnosticState boundaryState{};
				boundaryState.Event = &boundaryEvent;
				boundaryState.DurationMilliseconds = 1000;
				KernelThreadId boundaryThreadId = 0;
				const ThreadManagerStatus boundaryHookStatus = ThreadManager::SetTimedWaitContextSwitchHookForTesting(
					&TimedWaitContextSwitchSignalDiagnostic, &boundaryState);
				const ThreadManagerStatus boundaryCreateStatus = boundaryHookStatus == ThreadManagerStatus::Success
					? ThreadManager::CreateKernelThread(&TimedEventWaitDiagnosticEntry, &boundaryState, &boundaryThreadId)
					: boundaryHookStatus;
				const ThreadManagerStatus boundaryRunStatus = boundaryCreateStatus == ThreadManagerStatus::Success
					? ThreadManager::Run() : boundaryCreateStatus;
				KernelThreadInformation boundaryInformation{};
				const ThreadManagerStatus boundaryInformationStatus = boundaryThreadId != 0
					? ThreadManager::GetInformation(boundaryThreadId, &boundaryInformation) : boundaryCreateStatus;
				const ThreadManagerStatus boundaryReleaseStatus = boundaryInformationStatus == ThreadManagerStatus::Success &&
					boundaryInformation.State == KernelThreadState::Terminated
					? ThreadManager::Release(boundaryThreadId) : ThreadManagerStatus::InvalidState;
				const BOOLEAN boundaryPassed = boundaryHookStatus == ThreadManagerStatus::Success &&
					boundaryCreateStatus == ThreadManagerStatus::Success && boundaryRunStatus == ThreadManagerStatus::Success &&
					boundaryState.WakeStatus == ThreadManagerStatus::Success &&
					boundaryState.WaitStatus == ThreadManagerStatus::Success && boundaryState.CompletionCount == 1 &&
					boundaryReleaseStatus == ThreadManagerStatus::Success;
				WriteResult(console, u8"timed-wait block-to-context-switch wake boundary",
					boundaryPassed ? u8"PASS" : u8"FAIL");

				KernelEvent earlySignalEvent{};
				TimedWaitWorkerDiagnosticState earlyWaitState{};
				earlyWaitState.Event = &earlySignalEvent;
				earlyWaitState.DurationMilliseconds = 500;
				TimedEventSignalDiagnosticState earlySignalState{};
				earlySignalState.Event = &earlySignalEvent;
				earlySignalState.DelayMilliseconds = 1;
				KernelThreadId earlyWaiterId = 0, earlySignalerId = 0;
				const ThreadManagerStatus earlyWaiterCreateStatus = ThreadManager::CreateKernelThread(
					&TimedEventWaitDiagnosticEntry, &earlyWaitState, &earlyWaiterId);
				const ThreadManagerStatus earlySignalerCreateStatus = earlyWaiterCreateStatus == ThreadManagerStatus::Success
					? ThreadManager::CreateKernelThread(&TimedEventSignalDiagnosticEntry, &earlySignalState, &earlySignalerId)
					: earlyWaiterCreateStatus;
				const ThreadManagerStatus earlySignalRunStatus = earlySignalerCreateStatus == ThreadManagerStatus::Success
					? ThreadManager::Run() : earlySignalerCreateStatus;
				KernelThreadInformation earlyWaiterInformation{}, earlySignalerInformation{};
				const ThreadManagerStatus earlyWaiterInfoStatus = earlyWaiterId != 0
					? ThreadManager::GetInformation(earlyWaiterId, &earlyWaiterInformation) : earlyWaiterCreateStatus;
				const ThreadManagerStatus earlySignalerInfoStatus = earlySignalerId != 0
					? ThreadManager::GetInformation(earlySignalerId, &earlySignalerInformation) : earlySignalerCreateStatus;
				const ThreadManagerStatus earlyWaiterReleaseStatus = earlyWaiterInfoStatus == ThreadManagerStatus::Success &&
					earlyWaiterInformation.State == KernelThreadState::Terminated
					? ThreadManager::Release(earlyWaiterId) : ThreadManagerStatus::InvalidState;
				const ThreadManagerStatus earlySignalerReleaseStatus = earlySignalerInfoStatus == ThreadManagerStatus::Success &&
					earlySignalerInformation.State == KernelThreadState::Terminated
					? ThreadManager::Release(earlySignalerId) : ThreadManagerStatus::InvalidState;
				const BOOLEAN earlySignalPassed = earlyWaiterCreateStatus == ThreadManagerStatus::Success &&
					earlySignalerCreateStatus == ThreadManagerStatus::Success && earlySignalRunStatus == ThreadManagerStatus::Success &&
					earlyWaitState.WaitStatus == ThreadManagerStatus::Success && earlyWaitState.CompletionCount == 1 &&
					earlySignalState.SignalStatus == ThreadManagerStatus::Success &&
					earlyWaiterReleaseStatus == ThreadManagerStatus::Success &&
					earlySignalerReleaseStatus == ThreadManagerStatus::Success;
				WriteResult(console, u8"event signal wins before timed-wait expiry", earlySignalPassed ? u8"PASS" : u8"FAIL");

				KernelEvent timeoutEvent{};
				TimedWaitWorkerDiagnosticState timeoutState{};
				timeoutState.Event = &timeoutEvent;
				timeoutState.DurationMilliseconds = 1;
				KernelThreadId timeoutThreadId = 0;
				const auto timerRegistrationStatus = Kernel::System::Interrupts::InterruptArchitecture::RegisterLocalTimerCallback(
					&TimedWaitTimeoutSignalDiagnosticCallback, &timeoutState);
				const ThreadManagerStatus timeoutCreateStatus = timerRegistrationStatus ==
					Kernel::System::Interrupts::InterruptArchitectureStatus::Success
					? ThreadManager::CreateKernelThread(&TimedEventWaitDiagnosticEntry, &timeoutState, &timeoutThreadId)
					: ThreadManagerStatus::TimerUnavailable;
				timeoutState.ThreadId = timeoutThreadId;
				const ThreadManagerStatus timeoutRunStatus = timeoutCreateStatus == ThreadManagerStatus::Success
					? ThreadManager::Run() : timeoutCreateStatus;
				const auto timerUnregisterStatus = timerRegistrationStatus ==
					Kernel::System::Interrupts::InterruptArchitectureStatus::Success
					? Kernel::System::Interrupts::InterruptArchitecture::UnregisterLocalTimerCallback()
					: Kernel::System::Interrupts::InterruptArchitectureStatus::TimerCallbackNotRegistered;
				KernelThreadInformation timeoutInformation{};
				const ThreadManagerStatus timeoutInfoStatus = timeoutThreadId != 0
					? ThreadManager::GetInformation(timeoutThreadId, &timeoutInformation) : timeoutCreateStatus;
				const ThreadManagerStatus timeoutReleaseStatus = timeoutInfoStatus == ThreadManagerStatus::Success &&
					timeoutInformation.State == KernelThreadState::Terminated
					? ThreadManager::Release(timeoutThreadId) : ThreadManagerStatus::InvalidState;
				const BOOLEAN timeoutWinsPassed = timerRegistrationStatus ==
					Kernel::System::Interrupts::InterruptArchitectureStatus::Success &&
					timeoutCreateStatus == ThreadManagerStatus::Success && timeoutRunStatus == ThreadManagerStatus::Success &&
					timerUnregisterStatus == Kernel::System::Interrupts::InterruptArchitectureStatus::Success &&
					timeoutState.WaitStatus == ThreadManagerStatus::TimedOut && timeoutState.CompletionCount == 1 &&
					timeoutState.WakeStatus == ThreadManagerStatus::Success && timeoutState.CallbackCount == 1 &&
					timeoutReleaseStatus == ThreadManagerStatus::Success;
				WriteResult(console, u8"timeout wins before timer-boundary event signal", timeoutWinsPassed ? u8"PASS" : u8"FAIL");

				TimedWaitWorkerDiagnosticState cancelledSleepState{};
				cancelledSleepState.DurationMilliseconds = 1000;
				KernelThreadId cancelledSleepId = 0;
				const ThreadManagerStatus cancelledCreateStatus = ThreadManager::CreateKernelThread(
					&TimedSleepDiagnosticEntry, &cancelledSleepState, &cancelledSleepId);
				TimedWaitWorkerDiagnosticState wakeState{};
				wakeState.ThreadId = cancelledSleepId;
				KernelThreadId wakerThreadId = 0;
				const ThreadManagerStatus wakerCreateStatus = cancelledCreateStatus == ThreadManagerStatus::Success
					? ThreadManager::CreateKernelThread(&TimedWaitWakeByIdDiagnosticEntry, &wakeState, &wakerThreadId)
					: cancelledCreateStatus;
				const ThreadManagerStatus cancellationRunStatus = wakerCreateStatus == ThreadManagerStatus::Success
					? ThreadManager::Run() : wakerCreateStatus;
				KernelThreadInformation cancelledInformation{}, wakerInformation{};
				const ThreadManagerStatus cancelledInfoStatus = cancelledSleepId != 0
					? ThreadManager::GetInformation(cancelledSleepId, &cancelledInformation) : cancelledCreateStatus;
				const ThreadManagerStatus repeatedWakeStatus = cancelledSleepId != 0
					? ThreadManager::Wake(cancelledSleepId) : cancelledCreateStatus;
				const ThreadManagerStatus cancelledReleaseStatus = cancelledInfoStatus == ThreadManagerStatus::Success &&
					cancelledInformation.State == KernelThreadState::Terminated
					? ThreadManager::Release(cancelledSleepId) : ThreadManagerStatus::InvalidState;
				const ThreadManagerStatus wakerInfoStatus = wakerThreadId != 0
					? ThreadManager::GetInformation(wakerThreadId, &wakerInformation) : wakerCreateStatus;
				const ThreadManagerStatus wakerReleaseStatus = wakerInfoStatus == ThreadManagerStatus::Success &&
					wakerInformation.State == KernelThreadState::Terminated
					? ThreadManager::Release(wakerThreadId) : ThreadManagerStatus::InvalidState;
				const BOOLEAN wakeCancellationPassed = cancelledCreateStatus == ThreadManagerStatus::Success &&
					wakerCreateStatus == ThreadManagerStatus::Success && cancellationRunStatus == ThreadManagerStatus::Success &&
					wakeState.QueryStatus == ThreadManagerStatus::Success && wakeState.WakeStatus == ThreadManagerStatus::Success &&
					cancelledSleepState.SleepStatus == ThreadManagerStatus::Success &&
					cancelledSleepState.CompletionCount == 1 && repeatedWakeStatus == ThreadManagerStatus::InvalidState &&
					cancelledReleaseStatus == ThreadManagerStatus::Success && wakerReleaseStatus == ThreadManagerStatus::Success;
				WriteResult(console, u8"timed sleep cancellation prevents a second wake",
					wakeCancellationPassed ? u8"PASS" : u8"FAIL");

				TimedWaitWorkerDiagnosticState maskedWaitState{};
				maskedWaitState.DurationMilliseconds = 200;
				KernelThreadId maskedWaiterId = 0;
				const ThreadManagerStatus maskedWaiterCreateStatus = ThreadManager::CreateKernelThread(
					&TimedSleepDiagnosticEntry, &maskedWaitState, &maskedWaiterId);
				TimedWaitWorkerDiagnosticState maskedExpiryState{};
				maskedExpiryState.ThreadId = maskedWaiterId;
				KernelThreadId maskedExpiryThreadId = 0;
				const ThreadManagerStatus maskedExpiryCreateStatus = maskedWaiterCreateStatus == ThreadManagerStatus::Success
					? ThreadManager::CreateKernelThread(&TimedWaitMaskedExpiryDiagnosticEntry, &maskedExpiryState,
						&maskedExpiryThreadId) : maskedWaiterCreateStatus;
				const ThreadManagerStatus maskedRunStatus = maskedExpiryCreateStatus == ThreadManagerStatus::Success
					? ThreadManager::Run() : maskedExpiryCreateStatus;
				KernelThreadInformation maskedWaiterInformation{}, maskedExpiryInformation{};
				const ThreadManagerStatus maskedWaiterInfoStatus = maskedWaiterId != 0
					? ThreadManager::GetInformation(maskedWaiterId, &maskedWaiterInformation) : maskedWaiterCreateStatus;
				const ThreadManagerStatus maskedWaiterReleaseStatus = maskedWaiterInfoStatus == ThreadManagerStatus::Success &&
					maskedWaiterInformation.State == KernelThreadState::Terminated
					? ThreadManager::Release(maskedWaiterId) : ThreadManagerStatus::InvalidState;
				const ThreadManagerStatus maskedExpiryInfoStatus = maskedExpiryThreadId != 0
					? ThreadManager::GetInformation(maskedExpiryThreadId, &maskedExpiryInformation) : maskedExpiryCreateStatus;
				const ThreadManagerStatus maskedExpiryReleaseStatus = maskedExpiryInfoStatus == ThreadManagerStatus::Success &&
					maskedExpiryInformation.State == KernelThreadState::Terminated
					? ThreadManager::Release(maskedExpiryThreadId) : ThreadManagerStatus::InvalidState;
				const BOOLEAN maskedExpiryPassed = maskedWaiterCreateStatus == ThreadManagerStatus::Success &&
					maskedExpiryCreateStatus == ThreadManagerStatus::Success && maskedRunStatus == ThreadManagerStatus::Success &&
					maskedExpiryState.QueryStatus == ThreadManagerStatus::Success &&
					maskedExpiryState.SleepStatus == ThreadManagerStatus::Success &&
					maskedWaitState.SleepStatus == ThreadManagerStatus::Success && maskedWaitState.CompletionCount == 1 &&
					maskedWaiterReleaseStatus == ThreadManagerStatus::Success && maskedExpiryReleaseStatus == ThreadManagerStatus::Success;
				WriteResult(console, u8"timed expiry is delivered after interrupts are masked",
					maskedExpiryPassed ? u8"PASS" : u8"FAIL");

				TimedWaitWorkerDiagnosticState clockLossWaitState{};
				clockLossWaitState.DurationMilliseconds = 1000;
				KernelThreadId clockLossWaiterId = 0;
				const ThreadManagerStatus clockLossWaiterCreateStatus = ThreadManager::CreateKernelThread(
					&TimedSleepDiagnosticEntry, &clockLossWaitState, &clockLossWaiterId);
				TimedWaitWorkerDiagnosticState clockLossArmerState{};
				clockLossArmerState.ThreadId = clockLossWaiterId;
				KernelThreadId clockLossArmerThreadId = 0;
				const ThreadManagerStatus clockLossArmerCreateStatus =
					clockLossWaiterCreateStatus == ThreadManagerStatus::Success
					? ThreadManager::CreateKernelThread(&TimedWaitClockFailureArmerDiagnosticEntry,
						&clockLossArmerState, &clockLossArmerThreadId) : clockLossWaiterCreateStatus;
				const ThreadManagerStatus clockLossRunStatus = clockLossArmerCreateStatus == ThreadManagerStatus::Success
					? ThreadManager::Run() : clockLossArmerCreateStatus;
				KernelThreadInformation clockLossWaiterInformation{}, clockLossArmerInformation{};
				const ThreadManagerStatus clockLossWaiterInfoStatus = clockLossWaiterId != 0
					? ThreadManager::GetInformation(clockLossWaiterId, &clockLossWaiterInformation)
					: clockLossWaiterCreateStatus;
				const ThreadManagerStatus clockLossWaiterReleaseStatus =
					clockLossWaiterInfoStatus == ThreadManagerStatus::Success &&
					clockLossWaiterInformation.State == KernelThreadState::Terminated
					? ThreadManager::Release(clockLossWaiterId) : ThreadManagerStatus::InvalidState;
				const ThreadManagerStatus clockLossArmerInfoStatus = clockLossArmerThreadId != 0
					? ThreadManager::GetInformation(clockLossArmerThreadId, &clockLossArmerInformation)
					: clockLossArmerCreateStatus;
				const ThreadManagerStatus clockLossArmerReleaseStatus = clockLossArmerInfoStatus == ThreadManagerStatus::Success &&
					clockLossArmerInformation.State == KernelThreadState::Terminated
					? ThreadManager::Release(clockLossArmerThreadId) : ThreadManagerStatus::InvalidState;
				const BOOLEAN clockLossPassed = clockLossWaiterCreateStatus == ThreadManagerStatus::Success &&
					clockLossArmerCreateStatus == ThreadManagerStatus::Success && clockLossRunStatus == ThreadManagerStatus::Success &&
					clockLossArmerState.QueryStatus == ThreadManagerStatus::Success &&
					clockLossArmerState.WakeStatus == ThreadManagerStatus::Success &&
					clockLossWaitState.SleepStatus == ThreadManagerStatus::ClockUnavailable &&
					clockLossWaitState.CompletionCount == 1 &&
					clockLossWaiterReleaseStatus == ThreadManagerStatus::Success &&
					clockLossArmerReleaseStatus == ThreadManagerStatus::Success;
				WriteResult(console, u8"clock loss wakes blocked timed waits with an error",
					clockLossPassed ? u8"PASS" : u8"FAIL");
				return conversionPassed && zeroAndAvailabilityPassed && boundaryPassed && earlySignalPassed &&
					timeoutWinsPassed && wakeCancellationPassed && maskedExpiryPassed && clockLossPassed;
			}


			BOOLEAN RunThreadManagerDiagnostics(Console& console)
			{
				using namespace Kernel::System::Processes;
				using Kernel::System::Processes::ThreadManager;
				using Kernel::System::Processes::ThreadManagerStatus;
				const BOOLEAN schedulerStackRollbackPassed = RunSchedulerStackAllocationRollbackDiagnostic(console);

				ThreadManagerDiagnosticState firstState{}, secondState{};
				KernelThreadId firstId = 0, secondId = 0;
				const ThreadManagerStatus firstCreateStatus = ThreadManager::CreateKernelThread(
					&CooperativeThreadDiagnosticEntry, &firstState, &firstId);
				const ThreadManagerStatus secondCreateStatus = firstCreateStatus == ThreadManagerStatus::Success
					? ThreadManager::CreateKernelThread(&CooperativeThreadDiagnosticEntry, &secondState, &secondId)
					: firstCreateStatus;
				BOOLEAN guardedStacksPassed = TRUE;
#if defined(KERNEL_ARCH_X64)
				KernelThreadStackBoundsForTesting stackBounds[2]{};
				const ThreadManagerStatus firstBoundsStatus = firstId != 0
					? ThreadManager::GetStackBoundsForTesting(firstId, &stackBounds[0]) : firstCreateStatus;
				const ThreadManagerStatus secondBoundsStatus = secondId != 0
					? ThreadManager::GetStackBoundsForTesting(secondId, &stackBounds[1]) : secondCreateStatus;
				UINT64 guardTranslation = 0;
				const auto firstLowerStatus = firstBoundsStatus == ThreadManagerStatus::Success
					? Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(
						stackBounds[0].StackLowerGuardAddress, &guardTranslation)
					: Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
				const auto firstUpperStatus = firstBoundsStatus == ThreadManagerStatus::Success
					? Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(
						stackBounds[0].StackUpperGuardAddress, &guardTranslation)
					: Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
				const auto secondLowerStatus = secondBoundsStatus == ThreadManagerStatus::Success
					? Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(
						stackBounds[1].StackLowerGuardAddress, &guardTranslation)
					: Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
				const auto secondUpperStatus = secondBoundsStatus == ThreadManagerStatus::Success
					? Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(
						stackBounds[1].StackUpperGuardAddress, &guardTranslation)
					: Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
				guardedStacksPassed = firstBoundsStatus == ThreadManagerStatus::Success &&
					secondBoundsStatus == ThreadManagerStatus::Success &&
					stackBounds[0].StackUsableBaseAddress - stackBounds[0].StackLowerGuardAddress ==
						Kernel::Memory::VirtualMemoryPageSize &&
					stackBounds[1].StackUsableBaseAddress - stackBounds[1].StackLowerGuardAddress ==
						Kernel::Memory::VirtualMemoryPageSize &&
					stackBounds[0].StackTopAddress - stackBounds[0].StackUsableBaseAddress ==
						4 * Kernel::Memory::VirtualMemoryPageSize &&
					stackBounds[1].StackTopAddress - stackBounds[1].StackUsableBaseAddress ==
						4 * Kernel::Memory::VirtualMemoryPageSize &&
					stackBounds[0].StackUpperGuardAddress == stackBounds[0].StackTopAddress &&
					stackBounds[1].StackUpperGuardAddress == stackBounds[1].StackTopAddress &&
					(stackBounds[0].StackTopAddress & 15) == 0 && (stackBounds[1].StackTopAddress & 15) == 0 &&
					stackBounds[0].StackExecutionContextReferences == 1 &&
					stackBounds[1].StackExecutionContextReferences == 1 &&
					firstLowerStatus == Kernel::Memory::VirtualMemoryStatus::AddressNotMapped &&
					firstUpperStatus == Kernel::Memory::VirtualMemoryStatus::AddressNotMapped &&
					secondLowerStatus == Kernel::Memory::VirtualMemoryStatus::AddressNotMapped &&
					secondUpperStatus == Kernel::Memory::VirtualMemoryStatus::AddressNotMapped &&
					HasSupervisorWritableNxKernelStack(stackBounds[0].StackUsableBaseAddress, stackBounds[0].StackTopAddress) &&
					HasSupervisorWritableNxKernelStack(stackBounds[1].StackUsableBaseAddress, stackBounds[1].StackTopAddress) &&
					GuardedStackReservationsAreDisjoint(stackBounds[0].StackLowerGuardAddress,
						stackBounds[0].StackUpperGuardAddress, stackBounds[1].StackLowerGuardAddress,
						stackBounds[1].StackUpperGuardAddress);
				WriteResult(console, u8"thread stacks are distinct guarded supervisor RW/NX mappings",
					guardedStacksPassed ? u8"PASS" : u8"FAIL");
#if defined(MYOS_TEST_GUARDED_KERNEL_STACK_FAULT)
				if (guardedStacksPassed)
				{
					WriteDiagnosticText(console, u8"[M03] Triggering isolated lower thread-stack guard fault.\r\n");
					*reinterpret_cast<volatile UINT8*>(static_cast<UINTN>(stackBounds[0].StackLowerGuardAddress)) = 0xA5;
					WriteResult(console, u8"guarded thread-stack fault probe", u8"FAIL");
				}
#endif
#endif
				const ThreadManagerStatus runStatus = firstCreateStatus == ThreadManagerStatus::Success
					? ThreadManager::Run() : firstCreateStatus;
#if defined(KERNEL_ARCH_X64)
				const BOOLEAN stacksReleased = runStatus == ThreadManagerStatus::Success && firstId != 0 && secondId != 0 &&
					ThreadManager::GetStackBoundsForTesting(firstId, &stackBounds[0]) == ThreadManagerStatus::InvalidState &&
					ThreadManager::GetStackBoundsForTesting(secondId, &stackBounds[1]) == ThreadManagerStatus::InvalidState;
				WriteResult(console, u8"thread stacks released after context quiescence",
					stacksReleased ? u8"PASS" : u8"FAIL");
#else
				const BOOLEAN stacksReleased = runStatus == ThreadManagerStatus::Success;
#endif
				const BOOLEAN schedulerStackGuarded = RunSchedulerStackOwnershipDiagnostic(console);
				KernelThreadInformation firstInformation{}, secondInformation{};
				const ThreadManagerStatus firstInfoStatus = firstId != 0
					? ThreadManager::GetInformation(firstId, &firstInformation) : firstCreateStatus;
				const ThreadManagerStatus secondInfoStatus = secondId != 0
					? ThreadManager::GetInformation(secondId, &secondInformation) : secondCreateStatus;
				const BOOLEAN firstTerminated = firstInfoStatus == ThreadManagerStatus::Success &&
					firstInformation.State == KernelThreadState::Terminated;
				const BOOLEAN secondTerminated = secondInfoStatus == ThreadManagerStatus::Success &&
					secondInformation.State == KernelThreadState::Terminated;
				const ThreadManagerStatus firstRelease = firstTerminated ? ThreadManager::Release(firstId) :
					ThreadManagerStatus::InvalidState;
				const ThreadManagerStatus secondRelease = secondTerminated ? ThreadManager::Release(secondId) :
					ThreadManagerStatus::InvalidState;
				const BOOLEAN yieldPassed = guardedStacksPassed && stacksReleased && schedulerStackGuarded &&
					firstCreateStatus == ThreadManagerStatus::Success && secondCreateStatus == ThreadManagerStatus::Success &&
					runStatus == ThreadManagerStatus::Success && firstTerminated && secondTerminated &&
					firstState.EntryCount == 1 && firstState.ResumeCount == 1 && secondState.EntryCount == 1 &&
					secondState.ResumeCount == 1 && firstState.YieldStatus == ThreadManagerStatus::Success &&
					secondState.YieldStatus == ThreadManagerStatus::Success && firstRelease == ThreadManagerStatus::Success &&
					secondRelease == ThreadManagerStatus::Success;
				WriteResult(console, u8"thread manager cooperative create, yield, and reap",
					yieldPassed ? u8"PASS" : u8"FAIL");

				KernelEvent event{};
				ThreadEventDiagnosticState eventState{};
				eventState.Event = &event;
				eventState.WaiterCount = 2;
				KernelThreadId waiterIds[2]{}, signalerId = 0;
				const ThreadManagerStatus waiterCreate = ThreadManager::CreateKernelThread(
					&ThreadEventWaitDiagnosticEntry, &eventState, &waiterIds[0]);
				const ThreadManagerStatus secondWaiterCreate = waiterCreate == ThreadManagerStatus::Success
					? ThreadManager::CreateKernelThread(&ThreadEventWaitDiagnosticEntry, &eventState, &waiterIds[1])
					: waiterCreate;
				const ThreadManagerStatus signalerCreate = secondWaiterCreate == ThreadManagerStatus::Success
					? ThreadManager::CreateKernelThread(&ThreadEventSignalDiagnosticEntry, &eventState, &signalerId)
					: secondWaiterCreate;
				eventState.WaiterIds[0] = waiterIds[0];
				eventState.WaiterIds[1] = waiterIds[1];
				const ThreadManagerStatus eventRun = signalerCreate == ThreadManagerStatus::Success
					? ThreadManager::Run() : signalerCreate;
				KernelThreadInformation waiterInfo[2]{}, signalerInfo{};
				const ThreadManagerStatus waiterInfoStatus = waiterIds[0] ? ThreadManager::GetInformation(waiterIds[0], &waiterInfo[0]) : waiterCreate;
				const ThreadManagerStatus secondWaiterInfoStatus = waiterIds[1] ? ThreadManager::GetInformation(waiterIds[1], &waiterInfo[1]) : secondWaiterCreate;
				const ThreadManagerStatus signalerInfoStatus = signalerId ? ThreadManager::GetInformation(signalerId, &signalerInfo) : signalerCreate;
				const BOOLEAN waitersDone = waiterInfoStatus == ThreadManagerStatus::Success && waiterInfo[0].State == KernelThreadState::Terminated &&
					secondWaiterInfoStatus == ThreadManagerStatus::Success && waiterInfo[1].State == KernelThreadState::Terminated;
				const BOOLEAN signalerDone = signalerInfoStatus == ThreadManagerStatus::Success && signalerInfo.State == KernelThreadState::Terminated;
				const ThreadManagerStatus waiterRelease = waitersDone ? ThreadManager::Release(waiterIds[0]) : ThreadManagerStatus::InvalidState;
				const ThreadManagerStatus secondWaiterRelease = waitersDone ? ThreadManager::Release(waiterIds[1]) : ThreadManagerStatus::InvalidState;
				const ThreadManagerStatus signalerRelease = signalerDone ? ThreadManager::Release(signalerId) : ThreadManagerStatus::InvalidState;
				const ThreadManagerStatus resetEvent = ThreadManager::ResetEvent(event);
				KernelEvent preSignaledEvent{};
				ThreadEventDiagnosticState preSignaledState{};
				preSignaledState.Event = &preSignaledEvent;
				const ThreadManagerStatus preSignal = ThreadManager::SignalEvent(preSignaledEvent);
				KernelThreadId preSignaledId = 0;
				const ThreadManagerStatus preSignaledCreate = preSignal == ThreadManagerStatus::Success
					? ThreadManager::CreateKernelThread(&ThreadEventWaitDiagnosticEntry, &preSignaledState, &preSignaledId)
					: preSignal;
				const ThreadManagerStatus preSignaledRun = preSignaledCreate == ThreadManagerStatus::Success
					? ThreadManager::Run() : preSignaledCreate;
				const ThreadManagerStatus preSignaledRelease = preSignaledRun == ThreadManagerStatus::Success
					? ThreadManager::Release(preSignaledId) : preSignaledRun;
				const BOOLEAN eventPassed = waiterCreate == ThreadManagerStatus::Success &&
					secondWaiterCreate == ThreadManagerStatus::Success && signalerCreate == ThreadManagerStatus::Success &&
					eventRun == ThreadManagerStatus::Success && waitersDone && signalerDone &&
					eventState.QueryStatus == ThreadManagerStatus::Success && eventState.SignalStatus == ThreadManagerStatus::Success &&
					eventState.WaitStatus == ThreadManagerStatus::Success && eventState.CompletedWaits == 2 &&
					waiterRelease == ThreadManagerStatus::Success && secondWaiterRelease == ThreadManagerStatus::Success &&
					signalerRelease == ThreadManagerStatus::Success && resetEvent == ThreadManagerStatus::Success &&
					preSignaledCreate == ThreadManagerStatus::Success && preSignaledRun == ThreadManagerStatus::Success &&
					preSignaledState.WaitStatus == ThreadManagerStatus::Success && preSignaledState.CompletedWaits == 1 &&
					preSignaledRelease == ThreadManagerStatus::Success;
				WriteResult(console, u8"event wait and scheduler wakeup", eventPassed ? u8"PASS" : u8"FAIL");

				struct JoinState { KernelThreadId TargetId = 0; ThreadManagerStatus JoinStatus = ThreadManagerStatus::InvalidState;
					ThreadManagerStatus YieldStatus = ThreadManagerStatus::InvalidState; UINTN TargetCount = 0; UINTN JoinCount = 0; };
				const auto targetEntry = [](VOID_PTR argument) { auto* state = static_cast<JoinState*>(argument);
					if (state) { state->YieldStatus = ThreadManager::Yield(); ++state->TargetCount; } };
				const auto joinerEntry = [](VOID_PTR argument) { auto* state = static_cast<JoinState*>(argument);
					if (state && state->TargetId != 0) { state->JoinStatus = ThreadManager::Join(state->TargetId);
						if (state->JoinStatus == ThreadManagerStatus::Success) ++state->JoinCount; } };
				JoinState joinState{};
				KernelThreadId joinerId = 0, targetId = 0;
				const ThreadManagerStatus joinerCreate = ThreadManager::CreateKernelThread(joinerEntry, &joinState, &joinerId);
				const ThreadManagerStatus targetCreate = joinerCreate == ThreadManagerStatus::Success
					? ThreadManager::CreateKernelThread(targetEntry, &joinState, &targetId) : joinerCreate;
				joinState.TargetId = targetId;
				const ThreadManagerStatus joinRun = joinerCreate == ThreadManagerStatus::Success ? ThreadManager::Run() : joinerCreate;
				KernelThreadInformation joinerInfo{}, targetInfo{};
				const ThreadManagerStatus joinerInfoStatus = joinerId ? ThreadManager::GetInformation(joinerId, &joinerInfo) : joinerCreate;
				const ThreadManagerStatus targetInfoStatus = targetId ? ThreadManager::GetInformation(targetId, &targetInfo) : targetCreate;
				const BOOLEAN joinerDone = joinerInfoStatus == ThreadManagerStatus::Success && joinerInfo.State == KernelThreadState::Terminated;
				const BOOLEAN targetDone = targetInfoStatus == ThreadManagerStatus::Success && targetInfo.State == KernelThreadState::Terminated;
				const ThreadManagerStatus joinerRelease = joinerDone ? ThreadManager::Release(joinerId) : ThreadManagerStatus::InvalidState;
				const ThreadManagerStatus targetRelease = targetDone ? ThreadManager::Release(targetId) : ThreadManagerStatus::InvalidState;
				const BOOLEAN joinPassed = joinerCreate == ThreadManagerStatus::Success && targetCreate == ThreadManagerStatus::Success &&
					joinRun == ThreadManagerStatus::Success && joinerDone && targetDone && joinState.YieldStatus == ThreadManagerStatus::Success &&
					joinState.JoinStatus == ThreadManagerStatus::Success && joinState.TargetCount == 1 && joinState.JoinCount == 1 &&
					joinerRelease == ThreadManagerStatus::Success && targetRelease == ThreadManagerStatus::Success;
				WriteResult(console, u8"thread join waits for target completion", joinPassed ? u8"PASS" : u8"FAIL");

				const ProcessCreateRequest processRequest = { ProcessEnvironment::UserMode, SyscallAbi::NativeMyOS,
					0, 0x4D4F5341524D3634ULL, nullptr, 0 };
				ProcessId processId = 0;
				const ProcessStatus processCreate = ProcessManager::Create(processRequest, &processId);
				ProcessThreadDiagnosticState processState{};
				processState.ExpectedProcessId = processId;
				processState.KernelRoot = Kernel::Memory::VirtualMemoryManager::GetCurrentPageTableRoot();
				KernelThreadId processThreadId = 0;
				const ThreadManagerStatus processThreadCreate = processCreate == ProcessStatus::Success
					? ThreadManager::CreateKernelThreadForProcess(processId, &ProcessThreadDiagnosticEntry,
						&processState, &processThreadId) : ThreadManagerStatus::ProcessFailure;
				const ProcessStatus destroyWhileActive = processThreadCreate == ThreadManagerStatus::Success
					? ProcessManager::Destroy(processId) : processCreate;
				const ThreadManagerStatus processThreadRun = processThreadCreate == ThreadManagerStatus::Success
					? ThreadManager::Run() : processThreadCreate;
				KernelThreadInformation processThreadInfo{};
				const ThreadManagerStatus processThreadInfoStatus = processThreadId
					? ThreadManager::GetInformation(processThreadId, &processThreadInfo) : processThreadCreate;
				const BOOLEAN processThreadDone = processThreadInfoStatus == ThreadManagerStatus::Success &&
					processThreadInfo.State == KernelThreadState::Terminated;
				const ThreadManagerStatus processThreadRelease = processThreadDone
					? ThreadManager::Release(processThreadId) : ThreadManagerStatus::InvalidState;
				const ProcessStatus processDestroy = processCreate == ProcessStatus::Success
					? ProcessManager::Destroy(processId) : processCreate;
				const BOOLEAN processThreadPassed = processCreate == ProcessStatus::Success &&
					processThreadCreate == ThreadManagerStatus::Success && destroyWhileActive == ProcessStatus::ProcessHasThreads &&
					processThreadRun == ThreadManagerStatus::Success && processThreadDone &&
					processState.QueryStatus == ThreadManagerStatus::Success && processState.ActualProcessId == processId &&
					processState.ActiveRoot != 0 && processState.ActiveRoot != processState.KernelRoot &&
					Kernel::Memory::VirtualMemoryManager::GetCurrentPageTableRoot() == processState.KernelRoot &&
					processThreadRelease == ThreadManagerStatus::Success && processDestroy == ProcessStatus::Success;
				WriteResult(console, u8"process-bound thread identity and address-space restore",
					processThreadPassed ? u8"PASS" : u8"FAIL");

				const ThreadManagerStatus stackFailureArmed = ThreadManager::FailNextStackAllocationForTesting();
				KernelThreadId failedStackId = 1;
				const ThreadManagerStatus stackFailureStatus = stackFailureArmed == ThreadManagerStatus::Success
					? ThreadManager::CreateKernelThread(&NoopThreadDiagnosticEntry, nullptr, &failedStackId) : stackFailureArmed;
				const BOOLEAN stackFailurePassed = stackFailureArmed == ThreadManagerStatus::Success &&
					stackFailureStatus == ThreadManagerStatus::OutOfMemory && failedStackId == 0;
				WriteResult(console, u8"failed stack allocation rolls back thread and process ownership",
					stackFailurePassed ? u8"PASS" : u8"FAIL");
				const ThreadManagerStatus contextFailureArmed = ThreadManager::FailNextContextInitializationForTesting();
				KernelThreadId failedContextId = 1;
				const ThreadManagerStatus contextFailureStatus = contextFailureArmed == ThreadManagerStatus::Success
					? ThreadManager::CreateKernelThread(&NoopThreadDiagnosticEntry, nullptr, &failedContextId) : contextFailureArmed;
				const BOOLEAN contextFailurePassed = contextFailureArmed == ThreadManagerStatus::Success &&
					contextFailureStatus == ThreadManagerStatus::ContextFailure && failedContextId == 0;
				WriteResult(console, u8"failed thread context initialization rolls back cleanly",
					contextFailurePassed ? u8"PASS" : u8"FAIL");

				KernelThreadId capacityIds[ThreadManager::MaximumThreadCount]{};
				UINTN capacityCount = 0;
				ThreadManagerStatus capacityCreateStatus = ThreadManagerStatus::Success;
				for (; capacityCount < ThreadManager::MaximumThreadCount; ++capacityCount)
				{
					capacityCreateStatus = ThreadManager::CreateKernelThread(&NoopThreadDiagnosticEntry, nullptr,
						&capacityIds[capacityCount]);
					if (capacityCreateStatus != ThreadManagerStatus::Success)
						break;
				}
				KernelThreadId overflowId = 0;
				const ThreadManagerStatus overflowStatus = capacityCount == ThreadManager::MaximumThreadCount
					? ThreadManager::CreateKernelThread(&NoopThreadDiagnosticEntry, nullptr, &overflowId)
					: capacityCreateStatus;
				const ThreadManagerStatus capacityRunStatus = capacityCount != 0 ? ThreadManager::Run() : capacityCreateStatus;
				BOOLEAN capacityReleasePassed = capacityRunStatus == ThreadManagerStatus::Success;
				for (UINTN index = 0; index < capacityCount; ++index)
					capacityReleasePassed = ThreadManager::Release(capacityIds[index]) == ThreadManagerStatus::Success &&
						capacityReleasePassed;
				const BOOLEAN capacityPassed = capacityCount == ThreadManager::MaximumThreadCount &&
					capacityCreateStatus == ThreadManagerStatus::Success &&
					overflowStatus == ThreadManagerStatus::CapacityExceeded && overflowId == 0 && capacityReleasePassed;
				WriteResult(console, u8"thread registry capacity exhaustion and repeated reclamation",
					capacityPassed ? u8"PASS" : u8"FAIL");
				return schedulerStackRollbackPassed && yieldPassed && eventPassed && joinPassed &&
					processThreadPassed && stackFailurePassed && contextFailurePassed && capacityPassed;
			}

			BOOLEAN RunKernelRangeReservationDiagnostics(Console& console)
			{
				using namespace Kernel::Memory;
				constexpr UINTN RangeSlotCount = 256;
				constexpr UINTN RangeSlotPageCount = 1024;
				constexpr UINTN MaximumRangePageCount = RangeSlotPageCount - 2;
				constexpr UINT64 RangeSlotSize = static_cast<UINT64>(RangeSlotPageCount) * VirtualMemoryPageSize;

				KernelVirtualRange invalidRange;
				const BOOLEAN invalidSizesRejected =
					VirtualMemoryManager::ReserveKernelVirtualRange(0, invalidRange) ==
					VirtualMemoryStatus::InvalidParameters &&
					VirtualMemoryManager::ReserveKernelVirtualRange(MaximumRangePageCount + 1, invalidRange) ==
					VirtualMemoryStatus::InvalidParameters &&
					VirtualMemoryManager::ReserveKernelVirtualRange(static_cast<UINTN>(-1), invalidRange) ==
					VirtualMemoryStatus::InvalidParameters && !invalidRange.IsValid();
				WriteResult(console, u8"kernel virtual-range size overflow and boundary rejection",
					invalidSizesRejected ? u8"PASS" : u8"FAIL");

				static KernelVirtualRange adjacentRanges[RangeSlotCount]{};
				UINT64 adjacentBases[RangeSlotCount]{};
				UINTN adjacentCount = 0;
				BOOLEAN adjacentRangesDoNotOverlap = TRUE;
				BOOLEAN adjacentRangesFound = FALSE;
				while (adjacentCount < RangeSlotCount && !adjacentRangesFound)
				{
					const VirtualMemoryStatus reserveStatus = VirtualMemoryManager::ReserveKernelVirtualRange(
						MaximumRangePageCount, adjacentRanges[adjacentCount]);
					if (reserveStatus != VirtualMemoryStatus::Success)
						break;

					const UINT64 base = adjacentRanges[adjacentCount].GetReservedBaseAddress();
					UINT64 end = 0;
					if (!MyOS::Common::TryAdd(base, RangeSlotSize, end) ||
						adjacentRanges[adjacentCount].GetUpperGuardAddress() + VirtualMemoryPageSize != end)
						adjacentRangesDoNotOverlap = FALSE;
					for (UINTN index = 0; index < adjacentCount; ++index)
					{
						UINT64 otherEnd = 0;
						if (!MyOS::Common::TryAdd(adjacentBases[index], RangeSlotSize, otherEnd))
							adjacentRangesDoNotOverlap = FALSE;
						if (base < otherEnd && adjacentBases[index] < end)
							adjacentRangesDoNotOverlap = FALSE;
						if (base == otherEnd || adjacentBases[index] == end)
							adjacentRangesFound = TRUE;
					}
					adjacentBases[adjacentCount++] = base;
				}
				BOOLEAN adjacentRangesReleased = TRUE;
				for (UINTN index = 0; index < adjacentCount; ++index)
				{
					const VirtualMemoryStatus releaseStatus =
						VirtualMemoryManager::ReleaseKernelVirtualRange(adjacentRanges[index]);
					adjacentRangesReleased = releaseStatus == VirtualMemoryStatus::Success &&
						!adjacentRanges[index].IsValid() && adjacentRangesReleased;
				}
				const BOOLEAN adjacentRangeTestPassed = adjacentRangesFound && adjacentRangesDoNotOverlap &&
					adjacentRangesReleased;
				WriteResult(console, u8"adjacent full-slot reservations remain disjoint",
					adjacentRangeTestPassed ? u8"PASS" : u8"FAIL");

				static KernelVirtualRange capacityRanges[RangeSlotCount]{};
				UINT64 capacityBases[RangeSlotCount]{};
				UINTN capacityCount = 0;
				while (capacityCount < RangeSlotCount)
				{
					const VirtualMemoryStatus reserveStatus =
						VirtualMemoryManager::ReserveKernelVirtualRange(1, capacityRanges[capacityCount]);
					if (reserveStatus != VirtualMemoryStatus::Success)
						break;
					capacityBases[capacityCount] = capacityRanges[capacityCount].GetReservedBaseAddress();
					++capacityCount;
				}
				KernelVirtualRange capacityProbe;
				const VirtualMemoryStatus capacityStatus = VirtualMemoryManager::ReserveKernelVirtualRange(1, capacityProbe);
				BOOLEAN capacityStateUnchanged = capacityCount != 0 &&
					capacityStatus == VirtualMemoryStatus::KernelRangeUnavailable && !capacityProbe.IsValid();
				for (UINTN index = 0; index < capacityCount; ++index)
					capacityStateUnchanged = capacityRanges[index].IsValid() &&
						capacityRanges[index].GetReservedBaseAddress() == capacityBases[index] && capacityStateUnchanged;
				BOOLEAN capacityRangesReleased = TRUE;
				for (UINTN index = 0; index < capacityCount; ++index)
				{
					const VirtualMemoryStatus releaseStatus =
						VirtualMemoryManager::ReleaseKernelVirtualRange(capacityRanges[index]);
					capacityRangesReleased = releaseStatus == VirtualMemoryStatus::Success &&
						!capacityRanges[index].IsValid() && capacityRangesReleased;
				}
				KernelVirtualRange recoveredRange;
				const VirtualMemoryStatus recoveredReserveStatus = capacityRangesReleased
					? VirtualMemoryManager::ReserveKernelVirtualRange(1, recoveredRange)
					: VirtualMemoryStatus::InvalidParameters;
				const BOOLEAN recoveredReserved = recoveredReserveStatus == VirtualMemoryStatus::Success &&
					recoveredRange.IsValid();
				const VirtualMemoryStatus recoveredReleaseStatus = recoveredRange.IsValid()
					? VirtualMemoryManager::ReleaseKernelVirtualRange(recoveredRange)
					: VirtualMemoryStatus::InvalidParameters;
				const BOOLEAN capacityRecovered = recoveredReserved &&
					recoveredReleaseStatus == VirtualMemoryStatus::Success && !recoveredRange.IsValid();
				const BOOLEAN capacityRollbackPassed = capacityStateUnchanged && capacityRangesReleased && capacityRecovered;
				WriteResult(console, u8"kernel virtual-range capacity failure rolls back cleanly",
					capacityRollbackPassed ? u8"PASS" : u8"FAIL");

				KernelVirtualRange staleRange;
				const BOOLEAN staleReserved = VirtualMemoryManager::ReserveKernelVirtualRange(1, staleRange) ==
					VirtualMemoryStatus::Success && staleRange.IsValid();
				const UINT64 staleBase = staleReserved ? staleRange.GetReservedBaseAddress() : 0;
				const BOOLEAN staleReleased = staleReserved && VirtualMemoryManager::ReleaseKernelVirtualRange(staleRange) ==
					VirtualMemoryStatus::Success;
				KernelVirtualRange replacementRange;
				const BOOLEAN replacementReserved = staleReleased && VirtualMemoryManager::ReserveKernelVirtualRange(
					1, replacementRange) == VirtualMemoryStatus::Success && replacementRange.IsValid() &&
					replacementRange.GetReservedBaseAddress() == staleBase;
				const BOOLEAN staleHandleRejected = replacementReserved &&
					VirtualMemoryManager::UnmapKernelPage(staleRange, 0) == VirtualMemoryStatus::InvalidParameters &&
					VirtualMemoryManager::ReleaseKernelVirtualRange(staleRange) == VirtualMemoryStatus::InvalidParameters &&
					replacementRange.IsValid();
				const BOOLEAN replacementReleased = replacementReserved &&
					VirtualMemoryManager::ReleaseKernelVirtualRange(replacementRange) == VirtualMemoryStatus::Success;
				const BOOLEAN staleReusePassed = replacementReserved && staleHandleRejected && replacementReleased;
				WriteResult(console, u8"stale kernel virtual-range handle rejected after slot reuse",
					staleReusePassed ? u8"PASS" : u8"FAIL");

				return invalidSizesRejected && adjacentRangeTestPassed && capacityRollbackPassed && staleReusePassed;
			}

			BOOLEAN RunUserMemoryRangeDiagnostics(Console& console)
			{
				using namespace Kernel::Memory;
				AddressSpace addressSpace;
				const BOOLEAN addressSpaceCreated = VirtualMemoryManager::CreateAddressSpace(addressSpace) ==
					VirtualMemoryStatus::Success;
				if (!addressSpaceCreated)
				{
					WriteResult(console, u8"user memory range address-space setup", u8"FAIL");
					return FALSE;
				}

				const UINT64 baseAddress = addressSpace.GetUserAddressBase();
				const UINTN logicalSizeBytes = VirtualMemoryPageSize + 1;
				const UINTN roundedSizeBytes = VirtualMemoryPageSize * 2;
				UserMemoryRange range;
				const BOOLEAN failureInjectionArmed = PageAllocator::FailUserPageAllocationAfterForTesting(1) ==
					Status::Success;
				const VirtualMemoryStatus injectedCommitStatus = failureInjectionArmed
					? VirtualMemoryManager::CommitUserRange(addressSpace, baseAddress, logicalSizeBytes,
						PagePermissions::Writable, range)
					: VirtualMemoryStatus::InvalidParameters;
				PageAllocator::ClearUserPageAllocationFailureForTesting();
				UINT64 firstPhysicalAddress = 0;
				UINT64 secondPhysicalAddress = 0;
				const BOOLEAN partialPrefixMapped = range.IsValid() &&
					VirtualMemoryManager::TranslateUserAddress(addressSpace, baseAddress, &firstPhysicalAddress) ==
					VirtualMemoryStatus::Success &&
					VirtualMemoryManager::TranslateUserAddress(addressSpace,
						baseAddress + VirtualMemoryPageSize, &secondPhysicalAddress) ==
					VirtualMemoryStatus::AddressNotMapped;
				const BOOLEAN retryableFailurePassed = failureInjectionArmed &&
					injectedCommitStatus == VirtualMemoryStatus::OutOfMemory && partialPrefixMapped &&
					range.GetLogicalSizeBytes() == logicalSizeBytes && range.GetRoundedSizeBytes() == roundedSizeBytes &&
					range.GetPageCount() == 2 && range.GetCommittedPageCount() == 1;
				WriteResult(console, u8"user memory commit failure retains retryable prefix",
					retryableFailurePassed ? u8"PASS" : u8"FAIL");

				const VirtualMemoryStatus retryCommitStatus = retryableFailurePassed
					? VirtualMemoryManager::CommitUserRange(addressSpace, baseAddress, logicalSizeBytes,
						PagePermissions::Writable, range)
					: VirtualMemoryStatus::InvalidParameters;
				const BOOLEAN committed = retryCommitStatus == VirtualMemoryStatus::Success &&
					range.GetCommittedPageCount() == range.GetPageCount();
				UINT64 committedFirstPhysicalAddress = 0;
				UINT64 committedSecondPhysicalAddress = 0;
				const BOOLEAN bothPagesTranslated = committed &&
					VirtualMemoryManager::TranslateUserAddress(addressSpace, baseAddress, &committedFirstPhysicalAddress) ==
					VirtualMemoryStatus::Success &&
					VirtualMemoryManager::TranslateUserAddress(addressSpace,
						baseAddress + VirtualMemoryPageSize, &committedSecondPhysicalAddress) ==
					VirtualMemoryStatus::Success;
				const BOOLEAN zeroFilled = bothPagesTranslated &&
					*reinterpret_cast<volatile const UINT8*>(static_cast<UINTN>(committedFirstPhysicalAddress)) == 0 &&
					*reinterpret_cast<volatile const UINT8*>(static_cast<UINTN>(committedSecondPhysicalAddress)) == 0;
				PagePermissions firstPermissions = PagePermissions::None;
				PagePermissions secondPermissions = PagePermissions::None;
				const BOOLEAN writablePermissions = bothPagesTranslated &&
					VirtualMemoryManager::GetUserPagePermissions(addressSpace, baseAddress, &firstPermissions) ==
					VirtualMemoryStatus::Success &&
					VirtualMemoryManager::GetUserPagePermissions(addressSpace,
						baseAddress + VirtualMemoryPageSize, &secondPermissions) == VirtualMemoryStatus::Success &&
					firstPermissions == PagePermissions::Writable && secondPermissions == PagePermissions::Writable;
				WriteResult(console, u8"user memory commit zero-fills pages and records logical size",
					committed && zeroFilled && writablePermissions && range.GetLogicalSizeBytes() == logicalSizeBytes &&
					range.GetRoundedSizeBytes() == roundedSizeBytes ? u8"PASS" : u8"FAIL");

				UserMemoryRange writeExecuteRange;
				const VirtualMemoryStatus writeExecuteCommitStatus = VirtualMemoryManager::CommitUserRange(addressSpace,
					baseAddress + roundedSizeBytes * 2, 1, PagePermissions::Writable | PagePermissions::Executable,
					writeExecuteRange);
				const VirtualMemoryStatus readOnlyStatus = committed
					? VirtualMemoryManager::ProtectUserRange(addressSpace, range, PagePermissions::None)
					: VirtualMemoryStatus::InvalidParameters;
				const VirtualMemoryStatus writeExecuteProtectStatus = readOnlyStatus == VirtualMemoryStatus::Success
					? VirtualMemoryManager::ProtectUserRange(addressSpace, range,
						PagePermissions::Writable | PagePermissions::Executable)
					: VirtualMemoryStatus::InvalidParameters;
				firstPermissions = PagePermissions::Writable;
				secondPermissions = PagePermissions::Writable;
				const BOOLEAN writeExecuteRejected = writeExecuteCommitStatus == VirtualMemoryStatus::InvalidParameters &&
					!writeExecuteRange.IsValid() && writeExecuteProtectStatus == VirtualMemoryStatus::InvalidParameters &&
					VirtualMemoryManager::GetUserPagePermissions(addressSpace, baseAddress, &firstPermissions) ==
					VirtualMemoryStatus::Success &&
					VirtualMemoryManager::GetUserPagePermissions(addressSpace,
						baseAddress + VirtualMemoryPageSize, &secondPermissions) == VirtualMemoryStatus::Success &&
					firstPermissions == PagePermissions::None && secondPermissions == PagePermissions::None;
				WriteResult(console, u8"user memory commit and protection reject write+execute",
					writeExecuteRejected ? u8"PASS" : u8"FAIL");

				const VirtualMemoryStatus executableStatus = writeExecuteRejected
					? VirtualMemoryManager::ProtectUserRange(addressSpace, range, PagePermissions::Executable)
					: VirtualMemoryStatus::InvalidParameters;
				firstPermissions = PagePermissions::None;
				secondPermissions = PagePermissions::None;
				const BOOLEAN executablePermissions = executableStatus == VirtualMemoryStatus::Success &&
					VirtualMemoryManager::GetUserPagePermissions(addressSpace, baseAddress, &firstPermissions) ==
					VirtualMemoryStatus::Success &&
					VirtualMemoryManager::GetUserPagePermissions(addressSpace,
						baseAddress + VirtualMemoryPageSize, &secondPermissions) == VirtualMemoryStatus::Success &&
					firstPermissions == PagePermissions::Executable && secondPermissions == PagePermissions::Executable;
				if (bothPagesTranslated)
				{
					*reinterpret_cast<volatile UINT8*>(static_cast<UINTN>(committedFirstPhysicalAddress)) = 0xA5;
					*reinterpret_cast<volatile UINT8*>(static_cast<UINTN>(committedSecondPhysicalAddress)) = 0x5A;
				}

				const VirtualMemoryStatus decommitStatus = range.IsValid()
					? VirtualMemoryManager::DecommitUserRange(addressSpace, range)
					: VirtualMemoryStatus::InvalidParameters;
				UINT64 unmappedPhysicalAddress = 0;
				const BOOLEAN decommitted = decommitStatus == VirtualMemoryStatus::Success && !range.IsValid() &&
					VirtualMemoryManager::TranslateUserAddress(addressSpace, baseAddress, &unmappedPhysicalAddress) ==
					VirtualMemoryStatus::AddressNotMapped &&
					VirtualMemoryManager::TranslateUserAddress(addressSpace,
						baseAddress + VirtualMemoryPageSize, &unmappedPhysicalAddress) == VirtualMemoryStatus::AddressNotMapped;
				const VirtualMemoryStatus recommitStatus = decommitted
					? VirtualMemoryManager::CommitUserRange(addressSpace, baseAddress, logicalSizeBytes,
						PagePermissions::Writable, range)
					: VirtualMemoryStatus::InvalidParameters;
				UINT64 recommittedFirstPhysicalAddress = 0;
				UINT64 recommittedSecondPhysicalAddress = 0;
				const BOOLEAN recommittedPagesMapped = recommitStatus == VirtualMemoryStatus::Success &&
					VirtualMemoryManager::TranslateUserAddress(addressSpace, baseAddress, &recommittedFirstPhysicalAddress) ==
					VirtualMemoryStatus::Success &&
					VirtualMemoryManager::TranslateUserAddress(addressSpace,
						baseAddress + VirtualMemoryPageSize, &recommittedSecondPhysicalAddress) == VirtualMemoryStatus::Success;
				const BOOLEAN recommitZeroFilled = recommittedPagesMapped &&
					*reinterpret_cast<volatile const UINT8*>(static_cast<UINTN>(recommittedFirstPhysicalAddress)) == 0 &&
					*reinterpret_cast<volatile const UINT8*>(static_cast<UINTN>(recommittedSecondPhysicalAddress)) == 0;
				WriteResult(console, u8"user memory decommit and recommit returns zeroed pages",
					decommitted && recommittedPagesMapped && recommitZeroFilled ? u8"PASS" : u8"FAIL");

				const VirtualMemoryStatus finalDecommitStatus = range.IsValid()
					? VirtualMemoryManager::DecommitUserRange(addressSpace, range)
					: VirtualMemoryStatus::Success;
				const VirtualMemoryStatus destroyStatus = finalDecommitStatus == VirtualMemoryStatus::Success
					? VirtualMemoryManager::DestroyAddressSpace(addressSpace)
					: finalDecommitStatus;
				const BOOLEAN cleanupPassed = destroyStatus == VirtualMemoryStatus::Success && !addressSpace.IsInitialized();
				WriteResult(console, u8"user memory range test cleanup", cleanupPassed ? u8"PASS" : u8"FAIL");

				return retryableFailurePassed && committed && zeroFilled && writablePermissions && writeExecuteRejected &&
					executablePermissions && decommitted && recommittedPagesMapped && recommitZeroFilled && cleanupPassed;
			}

			namespace
			{
				void ExceptionDispatchDiagnosticHandler(UINTN, VOID_PTR, VOID_PTR)
				{}

				struct FakeInterruptControllerState
				{
					UINT8 Operations[4]{};
					UINTN OperationCount = 0;
					Kernel::System::Interrupts::InterruptArchitectureStatus MaskStatus =
						Kernel::System::Interrupts::InterruptArchitectureStatus::Success;
					Kernel::System::Interrupts::InterruptArchitectureStatus CompleteStatus =
						Kernel::System::Interrupts::InterruptArchitectureStatus::Success;
					UINT32 ReadPendingCount = 0;
					UINT32 MaskCount = 0;
					UINT32 CompleteCount = 0;
					UINT32 ExpectedHardwareId = 0;
					UINT32 ExpectedAcknowledgeToken = 0;
					BOOLEAN CallsValid = TRUE;
				};

				enum class FakeInterruptOperation : UINT8
				{
					ReadPending = 1,
					Mask = 2,
					Complete = 3
				};

				void RecordFakeInterruptOperation(FakeInterruptControllerState& state,
					FakeInterruptOperation operation)
				{
					if (state.OperationCount < sizeof(state.Operations))
						state.Operations[state.OperationCount++] = static_cast<UINT8>(operation);
					else
						state.CallsValid = FALSE;
				}

				Kernel::System::Interrupts::InterruptArchitectureStatus FakeReadPendingInterrupt(
					UINT32* hardwareId, UINT32* acknowledgeToken, VOID_PTR context)
				{
					auto& state = *static_cast<FakeInterruptControllerState*>(context);
					RecordFakeInterruptOperation(state, FakeInterruptOperation::ReadPending);
					++state.ReadPendingCount;
					*hardwareId = state.ExpectedHardwareId;
					*acknowledgeToken = state.ExpectedAcknowledgeToken;
					return Kernel::System::Interrupts::InterruptArchitectureStatus::Success;
				}

				Kernel::System::Interrupts::InterruptArchitectureStatus FakeMaskInterruptSource(
					UINT32 hardwareId, VOID_PTR context)
				{
					auto& state = *static_cast<FakeInterruptControllerState*>(context);
					RecordFakeInterruptOperation(state, FakeInterruptOperation::Mask);
					++state.MaskCount;
					state.CallsValid = state.CallsValid && hardwareId == state.ExpectedHardwareId;
					return state.MaskStatus;
				}

				Kernel::System::Interrupts::InterruptArchitectureStatus FakeCompleteInterrupt(
					UINT32 hardwareId, UINT32 acknowledgeToken, VOID_PTR context)
				{
					auto& state = *static_cast<FakeInterruptControllerState*>(context);
					RecordFakeInterruptOperation(state, FakeInterruptOperation::Complete);
					++state.CompleteCount;
					state.CallsValid = state.CallsValid && hardwareId == state.ExpectedHardwareId &&
						acknowledgeToken == state.ExpectedAcknowledgeToken;
					return state.CompleteStatus;
				}

				BOOLEAN VerifyFakeCompletionCase(
					const Kernel::System::Interrupts::InterruptSourceDescriptor* source,
					BOOLEAN sourceKnown, BOOLEAN handlerSucceeded, BOOLEAN sourceCleared, BOOLEAN spurious,
					BOOLEAN readPending, Kernel::System::Interrupts::InterruptArchitectureStatus maskStatus,
					Kernel::System::Interrupts::InterruptArchitectureStatus expectedStatus,
					const UINT8* expectedOperations, UINTN expectedOperationCount,
					UINT32 expectedReads, UINT32 expectedMasks, UINT32 expectedCompletions)
				{
					using namespace Kernel::System::Interrupts;
					FakeInterruptControllerState state{};
					state.ExpectedHardwareId = sourceKnown && source != nullptr ? source->HardwareId : 0xA5700001;
					state.ExpectedAcknowledgeToken = 0x51A7;
					state.MaskStatus = maskStatus;
					InterruptControllerOperations operations{};
					operations.Mask = &FakeMaskInterruptSource;
					operations.Acknowledge = &FakeReadPendingInterrupt;
					operations.Complete = &FakeCompleteInterrupt;
					operations.Context = &state;
					UINT32 hardwareId = state.ExpectedHardwareId;
					UINT32 acknowledgeToken = state.ExpectedAcknowledgeToken;
					if (readPending && operations.Acknowledge(&hardwareId, &acknowledgeToken,
						operations.Context) != InterruptArchitectureStatus::Success)
						return FALSE;
					const InterruptCompletionPlan plan = BuildInterruptCompletionPlan(
						source, sourceKnown, handlerSucceeded, sourceCleared, spurious);
					const auto status = ApplyInterruptCompletionPlan(plan, hardwareId,
						acknowledgeToken, operations);
					if (status != expectedStatus || state.OperationCount != expectedOperationCount)
						return FALSE;
					for (UINTN index = 0; index < expectedOperationCount; ++index)
						if (state.Operations[index] != expectedOperations[index])
							return FALSE;
					return state.CallsValid && state.ReadPendingCount == expectedReads &&
						state.MaskCount == expectedMasks && state.CompleteCount == expectedCompletions;
				}
			}

			BOOLEAN RunInterruptSourceDiagnostics()
			{
				using namespace Kernel::System::Interrupts;
				const InterruptControllerType controller = InterruptArchitecture::GetControllerType();
				if (controller == InterruptControllerType::Unknown)
					return FALSE;

				InterruptSourceDescriptor edgeSource{};
				edgeSource.Controller = controller;
				edgeSource.HardwareId = 0xA5700001;
				edgeSource.Trigger = InterruptTriggerMode::Edge;
				edgeSource.Polarity = InterruptPolarity::ActiveHigh;
				edgeSource.Maskable = TRUE;
				edgeSource.AffinityMask = 1;
				edgeSource.DeviceOwner = 0xA57;
				edgeSource.Delivery = controller == InterruptControllerType::Apic
					? InterruptDeliveryType::Msi : InterruptDeliveryType::GicSpi;

				const InterruptStatus firstRegistration = InterruptDispatcher::RegisterSourceHandler(
					&edgeSource, &ExceptionDispatchDiagnosticHandler, nullptr);
				BOOLEAN sourceRegistryPassed = firstRegistration == InterruptStatus::Success &&
					edgeSource.Vector >= 32 && edgeSource.Vector < 48 && edgeSource.Vector != edgeSource.HardwareId;
#if defined(KERNEL_ARCH_X64)
				constexpr UINTN reservedVectors[] = { 14, LocalTimerInterruptVector, 0x80, 0xFF };
				for (const UINTN vector : reservedVectors)
					sourceRegistryPassed = sourceRegistryPassed &&
						InterruptDispatcher::RegisterHandler(vector, &ExceptionDispatchDiagnosticHandler, nullptr) ==
						InterruptStatus::ReservedVector;
#elif defined(KERNEL_ARCH_ARM64)
				for (UINTN vector = 0; vector < InterruptDispatcher::VectorCount; ++vector)
					if (InterruptArchitecture::IsLocalTimerInterrupt(static_cast<UINT32>(vector)))
						sourceRegistryPassed = sourceRegistryPassed &&
							InterruptDispatcher::RegisterHandler(vector, &ExceptionDispatchDiagnosticHandler, nullptr) ==
							InterruptStatus::ReservedVector;
#endif
				UINTN resolvedVector = 0;
				InterruptSourceDescriptor storedSource{};
				sourceRegistryPassed = sourceRegistryPassed &&
					InterruptDispatcher::FindVectorForHardwareSource(edgeSource.HardwareId, &resolvedVector) &&
					resolvedVector == edgeSource.Vector &&
					InterruptDispatcher::GetSourceDescriptor(edgeSource.Vector, &storedSource) &&
					storedSource.DeviceOwner == edgeSource.DeviceOwner &&
					storedSource.HardwareId == edgeSource.HardwareId;
				InterruptSourceDescriptor duplicateSource = edgeSource;
				sourceRegistryPassed = sourceRegistryPassed &&
					InterruptDispatcher::RegisterSourceHandler(&duplicateSource,
						&ExceptionDispatchDiagnosticHandler, nullptr) == InterruptStatus::SourceAlreadyRegistered;

				InterruptSourceDescriptor invalidLevelSource = edgeSource;
				invalidLevelSource.HardwareId = 0xA5700002;
				invalidLevelSource.Trigger = InterruptTriggerMode::Level;
				sourceRegistryPassed = sourceRegistryPassed &&
					InterruptDispatcher::RegisterSourceHandler(&invalidLevelSource,
						&ExceptionDispatchDiagnosticHandler, nullptr) == InterruptStatus::InvalidParameters;
				if (firstRegistration == InterruptStatus::Success)
					sourceRegistryPassed = InterruptDispatcher::UnregisterHandler(edgeSource.Vector) ==
						InterruptStatus::Success && sourceRegistryPassed;

				InterruptSourceDescriptor allocatedSources[16]{};
				UINTN allocatedCount = 0;
				for (UINTN index = 0; index < 16; ++index)
				{
					auto& source = allocatedSources[index];
					source.Controller = controller;
					source.HardwareId = 0xA5710000 + static_cast<UINT32>(index);
					source.Maskable = TRUE;
					source.AffinityMask = 1;
					source.DeviceOwner = 0xA580 + index;
					source.Delivery = controller == InterruptControllerType::Apic
						? InterruptDeliveryType::Msi : InterruptDeliveryType::GicSpi;
					const auto status = InterruptDispatcher::RegisterSourceHandler(&source,
						&ExceptionDispatchDiagnosticHandler, nullptr);
					if (status == InterruptStatus::NoVectorAvailable)
						break;
					if (status != InterruptStatus::Success)
					{
						sourceRegistryPassed = FALSE;
						break;
					}
					for (UINTN previous = 0; previous < allocatedCount; ++previous)
						if (allocatedSources[previous].Vector == source.Vector)
							sourceRegistryPassed = FALSE;
					++allocatedCount;
				}
				InterruptSourceDescriptor exhaustedSource = edgeSource;
				exhaustedSource.HardwareId = 0xA5720001;
				sourceRegistryPassed = sourceRegistryPassed && allocatedCount != 0 &&
					InterruptDispatcher::RegisterSourceHandler(&exhaustedSource,
						&ExceptionDispatchDiagnosticHandler, nullptr) == InterruptStatus::NoVectorAvailable;
				for (UINTN index = 0; index < allocatedCount; ++index)
					sourceRegistryPassed = InterruptDispatcher::UnregisterHandler(allocatedSources[index].Vector) ==
						InterruptStatus::Success && sourceRegistryPassed;
				InterruptSourceDescriptor reusedSource = edgeSource;
				reusedSource.HardwareId = 0xA5720002;
				const auto reuseStatus = InterruptDispatcher::RegisterSourceHandler(&reusedSource,
					&ExceptionDispatchDiagnosticHandler, nullptr);
				sourceRegistryPassed = sourceRegistryPassed && reuseStatus == InterruptStatus::Success &&
					reusedSource.Vector >= 32 && reusedSource.Vector < 48;
				if (reuseStatus == InterruptStatus::Success)
					sourceRegistryPassed = InterruptDispatcher::UnregisterHandler(reusedSource.Vector) ==
						InterruptStatus::Success && sourceRegistryPassed;

				InterruptSourceDescriptor edgePolicySource{};
				edgePolicySource.HardwareId = 0xA5700001;
				edgePolicySource.Trigger = InterruptTriggerMode::Edge;
				InterruptSourceDescriptor levelPolicySource = edgePolicySource;
				levelPolicySource.HardwareId = 0xA5700002;
				levelPolicySource.Trigger = InterruptTriggerMode::Level;
				constexpr UINT8 edgeOperations[] = {
					static_cast<UINT8>(FakeInterruptOperation::ReadPending),
					static_cast<UINT8>(FakeInterruptOperation::Complete)
				};
				constexpr UINT8 levelFailureOperations[] = {
					static_cast<UINT8>(FakeInterruptOperation::ReadPending),
					static_cast<UINT8>(FakeInterruptOperation::Mask),
					static_cast<UINT8>(FakeInterruptOperation::Complete)
				};
				constexpr UINT8 maskFailureOperations[] = {
					static_cast<UINT8>(FakeInterruptOperation::ReadPending),
					static_cast<UINT8>(FakeInterruptOperation::Mask)
				};
				constexpr UINT8 spuriousOperations[] = {
					static_cast<UINT8>(FakeInterruptOperation::ReadPending)
				};
				const BOOLEAN completionPolicyPassed =
					VerifyFakeCompletionCase(&edgePolicySource, TRUE, TRUE, TRUE, FALSE, TRUE,
						InterruptArchitectureStatus::Success, InterruptArchitectureStatus::Success,
						edgeOperations, 2, 1, 0, 1) &&
					VerifyFakeCompletionCase(&levelPolicySource, TRUE, TRUE, TRUE, FALSE, TRUE,
						InterruptArchitectureStatus::Success, InterruptArchitectureStatus::Success,
						edgeOperations, 2, 1, 0, 1) &&
					VerifyFakeCompletionCase(&levelPolicySource, TRUE, TRUE, FALSE, FALSE, TRUE,
						InterruptArchitectureStatus::Success, InterruptArchitectureStatus::Success,
						levelFailureOperations, 3, 1, 1, 1) &&
					VerifyFakeCompletionCase(nullptr, FALSE, FALSE, FALSE, FALSE, TRUE,
						InterruptArchitectureStatus::Success, InterruptArchitectureStatus::Success,
						levelFailureOperations, 3, 1, 1, 1) &&
					VerifyFakeCompletionCase(&levelPolicySource, TRUE, FALSE, FALSE, FALSE, TRUE,
						InterruptArchitectureStatus::UnsupportedArchitecture,
						InterruptArchitectureStatus::UnsupportedArchitecture,
						maskFailureOperations, 2, 1, 1, 0) &&
					VerifyFakeCompletionCase(nullptr, FALSE, FALSE, FALSE, TRUE, TRUE,
						InterruptArchitectureStatus::Success, InterruptArchitectureStatus::Success,
						spuriousOperations, 1, 1, 0, 0) &&
					VerifyFakeCompletionCase(nullptr, FALSE, FALSE, FALSE, TRUE, FALSE,
						InterruptArchitectureStatus::Success, InterruptArchitectureStatus::Success,
						nullptr, 0, 0, 0, 0);
				return sourceRegistryPassed && completionPolicyPassed;
			}

			BOOLEAN RunExceptionDispatchDiagnostics(Console& console)
			{
				using Kernel::System::Interrupts::ExceptionDispatcher;
				using Kernel::System::Interrupts::InterruptDispatcher;
				using Kernel::System::Interrupts::InterruptStatus;
				const BOOLEAN classifierPassed = ExceptionDispatcher::VerifyClassifierDiagnostics();
				WriteResult(console, u8"synthetic native trap classifier boundaries",
					classifierPassed ? u8"PASS" : u8"FAIL");

				BOOLEAN registryPassed = FALSE;
#if defined(KERNEL_ARCH_X64)
				constexpr UINTN ReservedVectors[] = { 0, 2, 3, 8, 14, 31,
					Kernel::System::Interrupts::LocalTimerInterruptVector,
					Kernel::System::Processes::SyscallInterruptVector, 0xFF };
				registryPassed = TRUE;
				for (const UINTN vector : ReservedVectors)
					registryPassed = registryPassed &&
						InterruptDispatcher::RegisterHandler(vector, &ExceptionDispatchDiagnosticHandler, nullptr) ==
						InterruptStatus::ReservedVector &&
						InterruptDispatcher::UnregisterHandler(vector) == InterruptStatus::ReservedVector;
				WriteResult(console, u8"x64 exceptions, syscall, scheduler and spurious vectors stay out of the IRQ registry",
					registryPassed ? u8"PASS" : u8"FAIL");
#elif defined(KERNEL_ARCH_ARM64)
				UINTN localTimerId = InterruptDispatcher::VectorCount;
				for (UINTN interruptId = 0; interruptId < InterruptDispatcher::VectorCount; ++interruptId)
					if (Kernel::System::Interrupts::InterruptArchitecture::IsLocalTimerInterrupt(
						static_cast<UINT32>(interruptId)))
					{
						localTimerId = interruptId;
						break;
					}
				const InterruptStatus timerRegisterStatus = localTimerId < InterruptDispatcher::VectorCount
					? InterruptDispatcher::RegisterHandler(localTimerId, &ExceptionDispatchDiagnosticHandler, nullptr)
					: InterruptStatus::HandlerNotRegistered;
				const InterruptStatus timerRemoveStatus = localTimerId < InterruptDispatcher::VectorCount &&
					(timerRegisterStatus == InterruptStatus::Success ||
						timerRegisterStatus == InterruptStatus::ReservedVector)
					? InterruptDispatcher::UnregisterHandler(localTimerId)
					: InterruptStatus::HandlerNotRegistered;
				const InterruptStatus registerStatus = InterruptDispatcher::RegisterHandler(
					48, &ExceptionDispatchDiagnosticHandler, nullptr);
				const InterruptStatus removeStatus = registerStatus == InterruptStatus::Success
					? InterruptDispatcher::UnregisterHandler(48) : InterruptStatus::HandlerNotRegistered;
				registryPassed = localTimerId < InterruptDispatcher::VectorCount &&
					timerRegisterStatus == InterruptStatus::ReservedVector &&
					timerRemoveStatus == InterruptStatus::ReservedVector &&
					registerStatus == InterruptStatus::Success && removeStatus == InterruptStatus::Success;
				WriteResult(console, u8"ARM64 local timer PPI is core-owned and GIC SPI 48 remains registerable",
					registryPassed ? u8"PASS" : u8"FAIL");
#endif
				const BOOLEAN sourcePolicyPassed = RunInterruptSourceDiagnostics();
				WriteResult(console, u8"source-aware interrupt allocation and completion policy",
					sourcePolicyPassed ? u8"PASS" : u8"FAIL");

				BOOLEAN breakpointPassed = FALSE;
#if defined(KERNEL_ARCH_X64)
				const UINT64 expectedProgramCounter = static_cast<UINT64>(
					reinterpret_cast<UINTN>(&TriggerKernelBreakpoint)) + 1;
				const BOOLEAN armed = ExceptionDispatcher::ArmBreakpointRecoveryForTesting(
					expectedProgramCounter, 0, 0);
				if (armed)
					TriggerKernelBreakpoint();
				breakpointPassed = armed && ExceptionDispatcher::WasBreakpointRecoverySuccessfulForTesting();
#elif defined(KERNEL_ARCH_ARM64)
				const UINT64 expectedProgramCounter = static_cast<UINT64>(
					reinterpret_cast<UINTN>(&Arm64RunKnownBreakpointDiagnostic));
				const BOOLEAN armed = ExceptionDispatcher::ArmBreakpointRecoveryForTesting(
					expectedProgramCounter, 0x51, 4);
				const UINT32 diagnosticResult = armed ? Arm64RunKnownBreakpointDiagnostic() : 0;
				breakpointPassed = armed && diagnosticResult == 1 &&
					ExceptionDispatcher::WasBreakpointRecoverySuccessfulForTesting();
#endif
				ExceptionDispatcher::ClearBreakpointRecoveryForTesting();
				WriteResult(console, u8"controlled breakpoint resumes only at the allowlisted instruction",
					breakpointPassed ? u8"PASS" : u8"FAIL");

				const BOOLEAN passed = classifierPassed && registryPassed && sourcePolicyPassed && breakpointPassed;
				WriteResult(console, u8"exception/interrupt dispatch separation",
					passed ? u8"PASS" : u8"FAIL");
				return passed;
			}

#if defined(KERNEL_ARCH_ARM64)
			namespace
			{
				BOOLEAN HasSupervisorWritableNxKernelStack(UINT64 baseAddress, UINT64 topAddress)
				{
					if (baseAddress == 0 || topAddress <= baseAddress ||
						(baseAddress & (Kernel::Memory::VirtualMemoryPageSize - 1)) != 0 ||
						(topAddress - baseAddress) % Kernel::Memory::VirtualMemoryPageSize != 0)
						return FALSE;
					const UINTN pageCount = (topAddress - baseAddress) / Kernel::Memory::VirtualMemoryPageSize;
					for (UINTN pageIndex = 0; pageIndex < pageCount; ++pageIndex)
					{
						Kernel::Memory::PagePermissions permissions = Kernel::Memory::PagePermissions::None;
						const UINT64 pageAddress = baseAddress + pageIndex * Kernel::Memory::VirtualMemoryPageSize;
						if (Kernel::Memory::VirtualMemoryManager::GetKernelPagePermissions(pageAddress, &permissions) !=
							Kernel::Memory::VirtualMemoryStatus::Success ||
							permissions != Kernel::Memory::PagePermissions::Writable)
							return FALSE;
					}
					return TRUE;
				}

				BOOLEAN GuardedStackReservationsAreDisjoint(UINT64 firstLowerGuard, UINT64 firstUpperGuard,
					UINT64 secondLowerGuard, UINT64 secondUpperGuard)
				{
					constexpr UINT64 pageSize = Kernel::Memory::VirtualMemoryPageSize;
					constexpr UINT64 maximum = ~static_cast<UINT64>(0);
					if (firstUpperGuard <= firstLowerGuard || secondUpperGuard <= secondLowerGuard ||
						firstUpperGuard > maximum - pageSize || secondUpperGuard > maximum - pageSize)
						return FALSE;
					return firstUpperGuard + pageSize <= secondLowerGuard ||
						secondUpperGuard + pageSize <= firstLowerGuard;
				}

				struct Arm64ContextDiagnosticState
				{
					volatile UINTN Phase = 0;
					volatile UINTN EntryCount = 0;
					volatile UINTN ResumeCount = 0;
					volatile BOOLEAN StackValid = FALSE;
					Kernel::System::Architecture::CpuArchitectureStatus ResumeStatus =
						Kernel::System::Architecture::CpuArchitectureStatus::UnsupportedArchitecture;
				};

				alignas(16) UINT8 g_arm64ContextDiagnosticStack[16 * 1024]{};
				alignas(64) Kernel::System::Architecture::CpuContextARM64 g_arm64ContextDiagnosticContext{};
				alignas(64) Kernel::System::Architecture::CpuContextARM64 g_arm64ContextDiagnosticReturnContext{};

				void Arm64ContextDiagnosticEntry(VOID_PTR argument)
				{
					auto* state = static_cast<Arm64ContextDiagnosticState*>(argument);
					if (state == nullptr)
						return;
					UINT8 stackMarker = 0;
					const UINTN stackAddress = reinterpret_cast<UINTN>(&stackMarker);
					const UINTN stackStart = reinterpret_cast<UINTN>(g_arm64ContextDiagnosticStack);
					state->StackValid = stackAddress >= stackStart &&
						stackAddress - stackStart < sizeof(g_arm64ContextDiagnosticStack);
					++state->EntryCount;
					state->Phase = 1;
					state->ResumeStatus = Kernel::System::Architecture::CpuArchitecture::SwitchContext(
						&g_arm64ContextDiagnosticContext, &g_arm64ContextDiagnosticReturnContext);
					if (state->ResumeStatus == Kernel::System::Architecture::CpuArchitectureStatus::Success)
					{
						++state->ResumeCount;
						state->Phase = 2;
					}
					else
						state->Phase = 3;
				}

				struct Arm64TimerPreemptionDiagnosticState
				{
					volatile BOOLEAN PeerStarted = FALSE;
					volatile BOOLEAN FirstThreadObservedPeer = FALSE;
					volatile BOOLEAN FirstThreadTimedOut = FALSE;
					volatile UINT64 FirstThreadProgress = 0;
					volatile UINT64 PeerProgress = 0;
				};

				void Arm64TimerPreemptionFirstThreadEntry(VOID_PTR argument)
				{
					auto* state = static_cast<Arm64TimerPreemptionDiagnosticState*>(argument);
					if (state == nullptr)
						return;
					UINT64 startTicks = 0;
					if (Kernel::System::Interrupts::InterruptArchitecture::ReadLocalTimerTicks(&startTicks) !=
						Kernel::System::Interrupts::InterruptArchitectureStatus::Success)
					{
						state->FirstThreadTimedOut = TRUE;
						return;
					}
					UINT64 currentTicks = startTicks;
					for (UINTN spin = 0; spin < 100000000; ++spin)
					{
						++state->FirstThreadProgress;
						if (state->PeerStarted)
						{
							state->FirstThreadObservedPeer = TRUE;
							return;
						}
						if (Kernel::System::Interrupts::InterruptArchitecture::ReadLocalTimerTicks(&currentTicks) !=
							Kernel::System::Interrupts::InterruptArchitectureStatus::Success ||
							(currentTicks >= startTicks && currentTicks - startTicks >= 30))
						{
							state->FirstThreadTimedOut = TRUE;
							return;
						}
					}
					state->FirstThreadTimedOut = TRUE;
				}

				void Arm64TimerPreemptionPeerThreadEntry(VOID_PTR argument)
				{
					auto* state = static_cast<Arm64TimerPreemptionDiagnosticState*>(argument);
					if (state == nullptr)
						return;
					++state->PeerProgress;
					state->PeerStarted = TRUE;
				}
			}

			BOOLEAN RunArm64VirtualMemoryDiagnostics(Console& console)
			{
				using namespace Kernel::Memory;
				AddressSpace firstAddressSpace;
				AddressSpace secondAddressSpace;
				const BOOLEAN firstCreated = VirtualMemoryManager::CreateAddressSpace(firstAddressSpace) ==
					VirtualMemoryStatus::Success;
				const BOOLEAN secondCreated = VirtualMemoryManager::CreateAddressSpace(secondAddressSpace) ==
					VirtualMemoryStatus::Success;
				UserPage firstPage;
				UserPage secondPage;
				const BOOLEAN firstPageAllocated = firstCreated && PageAllocator::AllocateUserPage(firstPage) == Status::Success;
				const BOOLEAN secondPageAllocated = secondCreated && PageAllocator::AllocateUserPage(secondPage) == Status::Success;
				const UINT64 firstPhysicalAddress = firstPageAllocated ? firstPage.GetPhysicalAddress() : 0;
				const UINT64 secondPhysicalAddress = secondPageAllocated ? secondPage.GetPhysicalAddress() : 0;
				if (firstPageAllocated) *static_cast<volatile UINT8*>(firstPage.GetAddress()) = 0x5A;
				if (secondPageAllocated) *static_cast<volatile UINT8*>(secondPage.GetAddress()) = 0xA5;
				const UINT64 firstBase = firstCreated ? firstAddressSpace.GetUserAddressBase() : 0;
				const UINT64 secondBase = secondCreated ? secondAddressSpace.GetUserAddressBase() : 0;
				const VirtualMemoryStatus firstMapStatus = firstPageAllocated
					? VirtualMemoryManager::MapUserPage(firstAddressSpace, firstBase,
						static_cast<UserPage&&>(firstPage), PagePermissions::None) : VirtualMemoryStatus::OutOfMemory;
				const VirtualMemoryStatus secondMapStatus = secondPageAllocated
					? VirtualMemoryManager::MapUserPage(secondAddressSpace, secondBase,
						static_cast<UserPage&&>(secondPage), PagePermissions::None) : VirtualMemoryStatus::OutOfMemory;
				const BOOLEAN firstMapped = firstMapStatus == VirtualMemoryStatus::Success;
				const BOOLEAN secondMapped = secondMapStatus == VirtualMemoryStatus::Success;
				const BOOLEAN firstPageReleased = !firstPageAllocated || firstMapped || firstPage.Release() == Status::Success;
				const BOOLEAN secondPageReleased = !secondPageAllocated || secondMapped || secondPage.Release() == Status::Success;
				UINT64 translatedFirst = 0;
				UINT64 translatedSecond = 0;
				const BOOLEAN translationsIsolated = firstCreated && secondCreated && firstBase == secondBase &&
					firstMapped && secondMapped &&
					VirtualMemoryManager::TranslateUserAddress(firstAddressSpace, firstBase, &translatedFirst) ==
					VirtualMemoryStatus::Success && translatedFirst == firstPhysicalAddress &&
					VirtualMemoryManager::TranslateUserAddress(secondAddressSpace, secondBase, &translatedSecond) ==
					VirtualMemoryStatus::Success && translatedSecond == secondPhysicalAddress && translatedFirst != translatedSecond;
				const BOOLEAN firstSwitched = firstMapped && VirtualMemoryManager::SwitchAddressSpace(firstAddressSpace) ==
					VirtualMemoryStatus::Success;
				const BOOLEAN firstValueVisible = firstSwitched &&
					*reinterpret_cast<volatile const UINT8*>(static_cast<UINTN>(firstBase)) == 0x5A;
				const BOOLEAN secondSwitched = secondMapped && VirtualMemoryManager::SwitchAddressSpace(secondAddressSpace) ==
					VirtualMemoryStatus::Success;
				const BOOLEAN secondValueVisible = secondSwitched &&
					*reinterpret_cast<volatile const UINT8*>(static_cast<UINTN>(secondBase)) == 0xA5;
				const BOOLEAN returnedToKernel = VirtualMemoryManager::SwitchToKernelAddressSpace() == VirtualMemoryStatus::Success;
				const BOOLEAN firstUnmapped = firstMapped && returnedToKernel &&
					VirtualMemoryManager::UnmapUserPage(firstAddressSpace, firstBase) == VirtualMemoryStatus::Success;
				const BOOLEAN secondUnmapped = secondMapped && returnedToKernel &&
					VirtualMemoryManager::UnmapUserPage(secondAddressSpace, secondBase) == VirtualMemoryStatus::Success;
				if (firstPage.IsValid()) firstPage.Release();
				if (secondPage.IsValid()) secondPage.Release();
				const BOOLEAN firstDestroyed = firstCreated && returnedToKernel &&
					VirtualMemoryManager::DestroyAddressSpace(firstAddressSpace) == VirtualMemoryStatus::Success;
				const BOOLEAN secondDestroyed = secondCreated && returnedToKernel &&
					VirtualMemoryManager::DestroyAddressSpace(secondAddressSpace) == VirtualMemoryStatus::Success;
				const BOOLEAN userMappingsPassed = firstCreated && secondCreated && translationsIsolated &&
					firstValueVisible && secondValueVisible && firstPageReleased && secondPageReleased &&
					firstUnmapped && secondUnmapped && firstDestroyed && secondDestroyed;
				WriteResult(console, u8"40-bit user ranges isolate same-VA mappings", userMappingsPassed ? u8"PASS" : u8"FAIL");

				AddressSpace sharedAddressSpace;
				const BOOLEAN sharedCreated = VirtualMemoryManager::CreateAddressSpace(sharedAddressSpace) == VirtualMemoryStatus::Success;
				KernelVirtualRange kernelRange;
				const BOOLEAN rangeReserved = VirtualMemoryManager::ReserveKernelVirtualRange(1, kernelRange) ==
					VirtualMemoryStatus::Success && kernelRange.IsValid();
				VOID_PTR kernelPage = rangeReserved ? PageAllocator::AllocatePagesZeroed(1) : nullptr;
				const UINT64 kernelPhysicalAddress = static_cast<UINT64>(reinterpret_cast<UINTN>(kernelPage));
				const BOOLEAN kernelMapped = kernelPage != nullptr && VirtualMemoryManager::MapKernelPage(
					kernelRange, 0, kernelPhysicalAddress, PagePermissions::Writable) == VirtualMemoryStatus::Success;
				const BOOLEAN outOfRangeMappingRejected = kernelMapped && VirtualMemoryManager::MapKernelPage(
					kernelRange, 1, kernelPhysicalAddress, PagePermissions::Writable) == VirtualMemoryStatus::InvalidParameters;
				if (kernelMapped) *static_cast<volatile UINT8*>(kernelPage) = 0x5A;
				UINT64 translatedKernelAddress = 0;
				const BOOLEAN kernelTranslation = kernelMapped && VirtualMemoryManager::TranslateKernelAddress(
					kernelRange.GetUsableBaseAddress(), &translatedKernelAddress) == VirtualMemoryStatus::Success &&
					translatedKernelAddress == kernelPhysicalAddress;
				const BOOLEAN lowerGuardUnmapped = rangeReserved && VirtualMemoryManager::TranslateKernelAddress(
					kernelRange.GetReservedBaseAddress(), &translatedKernelAddress) == VirtualMemoryStatus::AddressNotMapped;
				const BOOLEAN upperGuardUnmapped = rangeReserved && VirtualMemoryManager::TranslateKernelAddress(
					kernelRange.GetUpperGuardAddress(), &translatedKernelAddress) == VirtualMemoryStatus::AddressNotMapped;
				const VirtualMemoryStatus releaseWhileMappedStatus = kernelMapped
					? VirtualMemoryManager::ReleaseKernelVirtualRange(kernelRange) : VirtualMemoryStatus::InvalidParameters;
				const BOOLEAN mappedRangeProtected = kernelMapped && releaseWhileMappedStatus == VirtualMemoryStatus::KernelRangeStillMapped;
				const BOOLEAN sharedSwitched = sharedCreated && VirtualMemoryManager::SwitchAddressSpace(sharedAddressSpace) == VirtualMemoryStatus::Success;
				const BOOLEAN sharedRead = sharedSwitched &&
					*reinterpret_cast<volatile const UINT8*>(static_cast<UINTN>(kernelRange.GetUsableBaseAddress())) == 0x5A;
				if (sharedRead) *reinterpret_cast<volatile UINT8*>(static_cast<UINTN>(kernelRange.GetUsableBaseAddress())) = 0xA5;
				const BOOLEAN sharedRootRestored = VirtualMemoryManager::SwitchToKernelAddressSpace() == VirtualMemoryStatus::Success;
				const BOOLEAN sharedWrite = sharedRootRestored && kernelMapped && *static_cast<volatile const UINT8*>(kernelPage) == 0xA5;
				const BOOLEAN sharedDestroyed = sharedCreated && sharedRootRestored &&
					VirtualMemoryManager::DestroyAddressSpace(sharedAddressSpace) == VirtualMemoryStatus::Success;
				const BOOLEAN kernelUnmapped = kernelMapped && VirtualMemoryManager::UnmapKernelPage(kernelRange, 0) == VirtualMemoryStatus::Success;
				const BOOLEAN rangeReleased = rangeReserved && (!kernelMapped || kernelUnmapped) &&
					VirtualMemoryManager::ReleaseKernelVirtualRange(kernelRange) == VirtualMemoryStatus::Success;
				const BOOLEAN kernelPageFreed = kernelPage != nullptr && (!kernelMapped || kernelUnmapped) &&
					PageAllocator::FreePages(kernelPage, 1) == Status::Success;
				const BOOLEAN sharedKernelMappingPassed = rangeReserved && kernelMapped && kernelTranslation &&
					outOfRangeMappingRejected && lowerGuardUnmapped && upperGuardUnmapped && mappedRangeProtected &&
					sharedRead && sharedWrite && sharedDestroyed && kernelUnmapped && rangeReleased && kernelPageFreed;
				WriteResult(console, u8"shared kernel mapping, translation, and guard pages",
					sharedKernelMappingPassed ? u8"PASS" : u8"FAIL");

				KernelStack stack;
				const BOOLEAN stackAllocated = stack.Allocate(2 * VirtualMemoryPageSize + 1, 64) == KernelStackStatus::Success && stack.IsAllocated();
				const UINT64 stackBase = stack.GetUsableBaseAddress();
				UINT64 translatedStackAddress = 0;
				const BOOLEAN stackMapping = stackAllocated && VirtualMemoryManager::TranslateKernelAddress(stackBase,
					&translatedStackAddress) == VirtualMemoryStatus::Success;
				const BOOLEAN stackGuards = stackAllocated && VirtualMemoryManager::TranslateKernelAddress(
					stack.GetLowerGuardAddress(), &translatedStackAddress) == VirtualMemoryStatus::AddressNotMapped &&
					VirtualMemoryManager::TranslateKernelAddress(stack.GetUpperGuardAddress(), &translatedStackAddress) == VirtualMemoryStatus::AddressNotMapped;
				const BOOLEAN stackPermissions = stackAllocated && HasSupervisorWritableNxKernelStack(
					stack.GetUsableBaseAddress(), stack.GetTopAddress());
				if (stackAllocated)
				{
					*reinterpret_cast<volatile UINT8*>(static_cast<UINTN>(stackBase)) = 0x5A;
					*reinterpret_cast<volatile UINT8*>(static_cast<UINTN>(stack.GetTopAddress() - 1)) = 0xA5;
				}
				const BOOLEAN stackReferenceRetained = stackAllocated && stack.RetainForExecutionContext() == KernelStackStatus::Success;
				const BOOLEAN activeStackReleaseRejected = stackReferenceRetained && stack.Release() == KernelStackStatus::ExecutionContextActive &&
					stack.GetExecutionContextReferenceCount() == 1;
				const BOOLEAN stackReferenceReleased = stackReferenceRetained && stack.ReleaseExecutionContextReference() == KernelStackStatus::Success;
				const BOOLEAN stackReleased = stackAllocated && stackReferenceReleased && stack.Release() == KernelStackStatus::Success;
				const BOOLEAN stackUnmapped = stackReleased && VirtualMemoryManager::TranslateKernelAddress(stackBase,
					&translatedStackAddress) == VirtualMemoryStatus::AddressNotMapped;
				const BOOLEAN stackCleanupComplete = stack.GetExecutionContextReferenceCount() == 0 && !stack.HasResources();
				const BOOLEAN guardedStackPassed = stackMapping && stackGuards && stackPermissions && activeStackReleaseRejected &&
					stackReleased && stackUnmapped && stackCleanupComplete;
				WriteResult(console, u8"guarded ARM64 stack permissions and execution lifetime",
					guardedStackPassed ? u8"PASS" : u8"FAIL");

				KernelStack partialFailureStack;
				const Status pageFailureInjectionStatus = PageAllocator::FailPageAllocationAfterForTesting(1);
				const KernelStackStatus partialFailureStatus = pageFailureInjectionStatus == Status::Success
					? partialFailureStack.Allocate(2 * VirtualMemoryPageSize) : KernelStackStatus::NotInitialized;
				PageAllocator::ClearPageAllocationFailureForTesting();
				const BOOLEAN partialFailureRolledBack = pageFailureInjectionStatus == Status::Success &&
					partialFailureStatus == KernelStackStatus::OutOfMemory && !partialFailureStack.HasResources();
				const KernelStackStatus partialFailureCleanupStatus = partialFailureStack.HasResources()
					? partialFailureStack.Release() : KernelStackStatus::Success;
				KernelStack recoveryStack;
				const KernelStackStatus recoveryAllocationStatus = recoveryStack.Allocate(2 * VirtualMemoryPageSize);
				const KernelStackStatus recoveryReleaseStatus = recoveryAllocationStatus == KernelStackStatus::Success
					? recoveryStack.Release() : KernelStackStatus::InvalidParameters;
				const BOOLEAN partialFailurePassed = partialFailureRolledBack && partialFailureCleanupStatus == KernelStackStatus::Success &&
					recoveryAllocationStatus == KernelStackStatus::Success && recoveryReleaseStatus == KernelStackStatus::Success &&
					!recoveryStack.HasResources();
				WriteResult(console, u8"partial guarded stack allocation failure reclaims mappings and pages",
					partialFailurePassed ? u8"PASS" : u8"FAIL");

				const BOOLEAN rangeReservationPassed = RunKernelRangeReservationDiagnostics(console);
				const BOOLEAN userMemoryRangePassed = RunUserMemoryRangeDiagnostics(console);
				return userMappingsPassed && sharedKernelMappingPassed && guardedStackPassed && partialFailurePassed &&
					rangeReservationPassed && userMemoryRangePassed;
			}

			BOOLEAN RunArm64ContextSwitchDiagnostics(Console& console)
			{
				using Kernel::System::Architecture::CpuArchitecture;
				using Kernel::System::Architecture::CpuArchitectureStatus;
				Arm64ContextDiagnosticState state{};
				const CpuArchitectureStatus initializeStatus = CpuArchitecture::InitializeContext(
					&g_arm64ContextDiagnosticContext, g_arm64ContextDiagnosticStack, sizeof(g_arm64ContextDiagnosticStack),
					&Arm64ContextDiagnosticEntry, &state, &g_arm64ContextDiagnosticReturnContext);
				const CpuArchitectureStatus firstSwitchStatus = initializeStatus == CpuArchitectureStatus::Success
					? CpuArchitecture::SwitchContext(&g_arm64ContextDiagnosticReturnContext, &g_arm64ContextDiagnosticContext)
					: initializeStatus;
				const CpuArchitectureStatus resumeSwitchStatus = firstSwitchStatus == CpuArchitectureStatus::Success && state.Phase == 1
					? CpuArchitecture::SwitchContext(&g_arm64ContextDiagnosticReturnContext, &g_arm64ContextDiagnosticContext)
					: CpuArchitectureStatus::InvalidParameters;
				const BOOLEAN passed = initializeStatus == CpuArchitectureStatus::Success &&
					firstSwitchStatus == CpuArchitectureStatus::Success && resumeSwitchStatus == CpuArchitectureStatus::Success &&
					state.Phase == 2 && state.EntryCount == 1 && state.ResumeCount == 1 && state.StackValid &&
					state.ResumeStatus == CpuArchitectureStatus::Success;
				WriteResult(console, u8"ARM64 context suspend/resume and execution stack", passed ? u8"PASS" : u8"FAIL");
				return passed;
			}

			BOOLEAN RunArm64TimerPreemptionDiagnostics(Console& console, BOOLEAN timerAvailable)
			{
				using Kernel::System::Processes::KernelThreadId;
				using Kernel::System::Processes::KernelThreadInformation;
				using Kernel::System::Processes::KernelThreadState;
				using Kernel::System::Processes::ThreadManager;
				using Kernel::System::Processes::ThreadManagerStatus;
				if (!timerAvailable)
				{
					WriteResult(console, u8"ARM64 timer preemption interrupts CPU-bound thread", u8"SKIP (timer unavailable)");
					return FALSE;
				}
				Arm64TimerPreemptionDiagnosticState state{};
				KernelThreadId threadIds[2]{};
				const ThreadManagerStatus firstCreateStatus = ThreadManager::CreateKernelThread(
					&Arm64TimerPreemptionFirstThreadEntry, &state, &threadIds[0]);
				const ThreadManagerStatus peerCreateStatus = firstCreateStatus == ThreadManagerStatus::Success
					? ThreadManager::CreateKernelThread(&Arm64TimerPreemptionPeerThreadEntry, &state, &threadIds[1]) : firstCreateStatus;
				const ThreadManagerStatus runStatus = firstCreateStatus == ThreadManagerStatus::Success
					? ThreadManager::Run() : firstCreateStatus;
				BOOLEAN releasePassed = TRUE;
				for (UINTN index = 0; index < 2; ++index)
				{
					if (threadIds[index] == 0)
					{
						releasePassed = FALSE;
						continue;
					}
					KernelThreadInformation information{};
					const ThreadManagerStatus informationStatus = ThreadManager::GetInformation(threadIds[index], &information);
					const ThreadManagerStatus releaseStatus = informationStatus == ThreadManagerStatus::Success &&
						information.State == KernelThreadState::Terminated
						? ThreadManager::Release(threadIds[index]) : ThreadManagerStatus::InvalidState;
					releasePassed = releasePassed && releaseStatus == ThreadManagerStatus::Success;
				}
				const BOOLEAN passed = firstCreateStatus == ThreadManagerStatus::Success &&
					peerCreateStatus == ThreadManagerStatus::Success && runStatus == ThreadManagerStatus::Success &&
					state.FirstThreadProgress != 0 && state.PeerProgress == 1 && state.FirstThreadObservedPeer &&
					!state.FirstThreadTimedOut && releasePassed;
				WriteResult(console, u8"ARM64 timer preemption interrupts CPU-bound thread", passed ? u8"PASS" : u8"FAIL");
				return passed;
			}

			namespace
			{
				struct Arm64ThreadDiagnosticState
				{
					UINTN EntryCount[2]{};
					UINTN ResumeCount[2]{};
					BOOLEAN PeerEnteredBeforeResume[2]{};
					Kernel::System::Processes::ThreadManagerStatus YieldStatus[2]
					{
						Kernel::System::Processes::ThreadManagerStatus::InvalidState,
						Kernel::System::Processes::ThreadManagerStatus::InvalidState
					};
				};

				struct Arm64ThreadDiagnosticArgument
				{
					Arm64ThreadDiagnosticState* State = nullptr;
					UINTN ThreadIndex = 0;
				};

				void Arm64CooperativeThreadDiagnosticEntry(VOID_PTR argument)
				{
					auto* threadArgument = static_cast<Arm64ThreadDiagnosticArgument*>(argument);
					if (threadArgument == nullptr || threadArgument->State == nullptr || threadArgument->ThreadIndex > 1)
						return;
					auto& state = *threadArgument->State;
					const UINTN threadIndex = threadArgument->ThreadIndex;
					++state.EntryCount[threadIndex];
					state.YieldStatus[threadIndex] = Kernel::System::Processes::ThreadManager::Yield();
					state.PeerEnteredBeforeResume[threadIndex] = state.EntryCount[threadIndex ^ 1] == 1;
					if (state.YieldStatus[threadIndex] == Kernel::System::Processes::ThreadManagerStatus::Success)
						++state.ResumeCount[threadIndex];
				}
			}

			BOOLEAN RunArm64CooperativeThreadDiagnostics(Console& console)
			{
				using Kernel::System::Processes::KernelThreadId;
				using Kernel::System::Processes::KernelThreadInformation;
				using Kernel::System::Processes::KernelThreadState;
				using Kernel::System::Processes::KernelThreadStackBoundsForTesting;
				using Kernel::System::Processes::ThreadManager;
				using Kernel::System::Processes::ThreadManagerStatus;
				const BOOLEAN schedulerStackAllocationRollbackPassed =
					RunSchedulerStackAllocationRollbackDiagnostic(console);

				const ThreadManagerStatus stackFailureArmed = ThreadManager::FailNextStackAllocationForTesting();
				KernelThreadId failedStackThreadId = 1;
				const ThreadManagerStatus stackFailureStatus = stackFailureArmed == ThreadManagerStatus::Success
					? ThreadManager::CreateKernelThread(&Arm64CooperativeThreadDiagnosticEntry, nullptr,
						&failedStackThreadId) : stackFailureArmed;
				const BOOLEAN stackFailurePassed = stackFailureArmed == ThreadManagerStatus::Success &&
					stackFailureStatus == ThreadManagerStatus::OutOfMemory && failedStackThreadId == 0;
				WriteResult(console, u8"ARM64 failed stack allocation rolls back thread state",
					stackFailurePassed ? u8"PASS" : u8"FAIL");

				const ThreadManagerStatus contextFailureArmed = ThreadManager::FailNextContextInitializationForTesting();
				KernelThreadId failedContextThreadId = 1;
				const ThreadManagerStatus contextFailureStatus = contextFailureArmed == ThreadManagerStatus::Success
					? ThreadManager::CreateKernelThread(&Arm64CooperativeThreadDiagnosticEntry, nullptr,
						&failedContextThreadId) : contextFailureArmed;
				const BOOLEAN contextFailurePassed = contextFailureArmed == ThreadManagerStatus::Success &&
					contextFailureStatus == ThreadManagerStatus::ContextFailure && failedContextThreadId == 0;
				WriteResult(console, u8"ARM64 failed context initialization releases guarded stack",
					contextFailurePassed ? u8"PASS" : u8"FAIL");

				Arm64ThreadDiagnosticState state{};
				Arm64ThreadDiagnosticArgument arguments[2] = { { &state, 0 }, { &state, 1 } };
				KernelThreadId threadIds[2]{};
				const ThreadManagerStatus firstCreateStatus = ThreadManager::CreateKernelThread(
					&Arm64CooperativeThreadDiagnosticEntry, &arguments[0], &threadIds[0]);
				const ThreadManagerStatus secondCreateStatus = firstCreateStatus == ThreadManagerStatus::Success
					? ThreadManager::CreateKernelThread(&Arm64CooperativeThreadDiagnosticEntry, &arguments[1], &threadIds[1])
					: firstCreateStatus;
				KernelThreadStackBoundsForTesting stackBounds[2]{};
				const ThreadManagerStatus firstBoundsStatus = threadIds[0] != 0
					? ThreadManager::GetStackBoundsForTesting(threadIds[0], &stackBounds[0]) : firstCreateStatus;
				const ThreadManagerStatus secondBoundsStatus = threadIds[1] != 0
					? ThreadManager::GetStackBoundsForTesting(threadIds[1], &stackBounds[1]) : secondCreateStatus;
				UINT64 translatedGuard = 0;
				const auto firstLowerGuardStatus = firstBoundsStatus == ThreadManagerStatus::Success
					? Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(stackBounds[0].StackLowerGuardAddress,
						&translatedGuard) : Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
				const auto firstUpperGuardStatus = firstBoundsStatus == ThreadManagerStatus::Success
					? Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(stackBounds[0].StackUpperGuardAddress,
						&translatedGuard) : Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
				const auto secondLowerGuardStatus = secondBoundsStatus == ThreadManagerStatus::Success
					? Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(stackBounds[1].StackLowerGuardAddress,
						&translatedGuard) : Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
				const auto secondUpperGuardStatus = secondBoundsStatus == ThreadManagerStatus::Success
					? Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(stackBounds[1].StackUpperGuardAddress,
						&translatedGuard) : Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
				const BOOLEAN guardedThreadStacksPassed = firstBoundsStatus == ThreadManagerStatus::Success &&
					secondBoundsStatus == ThreadManagerStatus::Success &&
					stackBounds[0].StackUsableBaseAddress - stackBounds[0].StackLowerGuardAddress == Kernel::Memory::VirtualMemoryPageSize &&
					stackBounds[0].StackTopAddress - stackBounds[0].StackUsableBaseAddress == 4 * Kernel::Memory::VirtualMemoryPageSize &&
					stackBounds[0].StackUpperGuardAddress == stackBounds[0].StackTopAddress &&
					stackBounds[1].StackUsableBaseAddress - stackBounds[1].StackLowerGuardAddress == Kernel::Memory::VirtualMemoryPageSize &&
					stackBounds[1].StackTopAddress - stackBounds[1].StackUsableBaseAddress == 4 * Kernel::Memory::VirtualMemoryPageSize &&
					stackBounds[1].StackUpperGuardAddress == stackBounds[1].StackTopAddress &&
					stackBounds[0].StackExecutionContextReferences == 1 && stackBounds[1].StackExecutionContextReferences == 1 &&
					firstLowerGuardStatus == Kernel::Memory::VirtualMemoryStatus::AddressNotMapped &&
					firstUpperGuardStatus == Kernel::Memory::VirtualMemoryStatus::AddressNotMapped &&
					secondLowerGuardStatus == Kernel::Memory::VirtualMemoryStatus::AddressNotMapped &&
					secondUpperGuardStatus == Kernel::Memory::VirtualMemoryStatus::AddressNotMapped &&
					HasSupervisorWritableNxKernelStack(stackBounds[0].StackUsableBaseAddress, stackBounds[0].StackTopAddress) &&
					HasSupervisorWritableNxKernelStack(stackBounds[1].StackUsableBaseAddress, stackBounds[1].StackTopAddress) &&
					GuardedStackReservationsAreDisjoint(stackBounds[0].StackLowerGuardAddress, stackBounds[0].StackUpperGuardAddress,
						stackBounds[1].StackLowerGuardAddress, stackBounds[1].StackUpperGuardAddress);
				WriteResult(console, u8"ARM64 thread stacks are distinct, guarded supervisor RW/NX mappings",
					guardedThreadStacksPassed ? u8"PASS" : u8"FAIL");
#if defined(MYOS_TEST_ARM64_GUARDED_KERNEL_STACK_FAULT)
				if (guardedThreadStacksPassed)
				{
					WriteDiagnosticText(console, u8"[M03] ARM64 lower-guard address=");
					WriteDiagnosticHex64(console, stackBounds[0].StackLowerGuardAddress);
					WriteDiagnosticText(console, u8"; triggering isolated lower thread-stack guard fault.\r\n");
					*reinterpret_cast<volatile UINT8*>(static_cast<UINTN>(stackBounds[0].StackLowerGuardAddress)) = 0xA5;
					WriteResult(console, u8"ARM64 guarded thread-stack fault probe", u8"FAIL");
				}
#endif

				const ThreadManagerStatus runStatus = firstCreateStatus == ThreadManagerStatus::Success
					? ThreadManager::Run() : firstCreateStatus;
				const BOOLEAN schedulerStackOwnershipPassed = RunSchedulerStackOwnershipDiagnostic(console);
				const BOOLEAN stacksReleasedAfterQuiescence = threadIds[0] != 0 && threadIds[1] != 0 &&
					ThreadManager::GetStackBoundsForTesting(threadIds[0], &stackBounds[0]) == ThreadManagerStatus::InvalidState &&
					ThreadManager::GetStackBoundsForTesting(threadIds[1], &stackBounds[1]) == ThreadManagerStatus::InvalidState;
				WriteResult(console, u8"ARM64 thread stacks released after context quiescence",
					stacksReleasedAfterQuiescence ? u8"PASS" : u8"FAIL");

				BOOLEAN releasePassed = TRUE;
				for (UINTN index = 0; index < 2; ++index)
				{
					KernelThreadInformation information{};
					const ThreadManagerStatus informationStatus = threadIds[index] != 0
						? ThreadManager::GetInformation(threadIds[index], &information) : ThreadManagerStatus::InvalidThread;
					const ThreadManagerStatus releaseStatus = informationStatus == ThreadManagerStatus::Success &&
						information.State == KernelThreadState::Terminated
						? ThreadManager::Release(threadIds[index]) : ThreadManagerStatus::InvalidState;
					releasePassed = releasePassed && releaseStatus == ThreadManagerStatus::Success;
				}

				const BOOLEAN passed = schedulerStackAllocationRollbackPassed && schedulerStackOwnershipPassed &&
					stackFailurePassed && contextFailurePassed && guardedThreadStacksPassed && stacksReleasedAfterQuiescence &&
					firstCreateStatus == ThreadManagerStatus::Success && secondCreateStatus == ThreadManagerStatus::Success &&
					runStatus == ThreadManagerStatus::Success && state.EntryCount[0] == 1 && state.EntryCount[1] == 1 &&
					state.ResumeCount[0] == 1 && state.ResumeCount[1] == 1 && state.PeerEnteredBeforeResume[0] &&
					state.PeerEnteredBeforeResume[1] && state.YieldStatus[0] == ThreadManagerStatus::Success &&
					state.YieldStatus[1] == ThreadManagerStatus::Success && releasePassed;
				WriteResult(console, u8"ARM64 cooperative thread create/yield/reap", passed ? u8"PASS" : u8"FAIL");
				return passed;
			}

#endif
#if defined(KERNEL_ARCH_X64)
			namespace
			{
				Kernel::System::Processes::ProcessId g_capabilityDiagnosticProcessId = 0;
				UINT64 g_capabilityDiagnosticAddressA = 0;
				UINT64 g_capabilityDiagnosticAddressC = 0;

				BOOLEAN DiagnosticCapabilityPolicy(Kernel::System::Processes::ProcessId processId,
					const Kernel::System::Processes::CapabilityRequest& request, VOID_PTR)
				{
					return processId == g_capabilityDiagnosticProcessId &&
						request.Type == Kernel::System::Processes::CapabilityType::MemoryMap &&
						request.AccessMask == static_cast<UINT32>(
							Kernel::System::Processes::MemoryMapAccess::Read) &&
						(request.ResourceId == g_capabilityDiagnosticAddressA ||
							request.ResourceId == g_capabilityDiagnosticAddressC);
				}
				alignas(16) UINT8 g_contextSwitchStack[16 * 1024]{};
				alignas(64) Kernel::System::Architecture::CpuContextX64 g_contextSwitchContext{};
				alignas(64) Kernel::System::Architecture::CpuContextX64 g_contextSwitchReturnContext{};
				volatile UINTN g_contextSwitchDiagnosticPhase = 0;
				volatile BOOLEAN g_contextSwitchDiagnosticStackValid = FALSE;

				BOOLEAN CaptureInterruptEnableState(BOOLEAN* enabled)
				{
					if (enabled == nullptr)
						return FALSE;
					Kernel::System::Architecture::CpuInterruptState state{};
					if (Kernel::System::Architecture::CpuArchitecture::SaveAndDisableInterrupts(&state) !=
						Kernel::System::Architecture::CpuArchitectureStatus::Success)
						return FALSE;
					*enabled = (state.Value & (1U << 9)) != 0;
					return Kernel::System::Architecture::CpuArchitecture::RestoreInterrupts(state) ==
						Kernel::System::Architecture::CpuArchitectureStatus::Success;
				}

				void CpuContextDiagnosticEntry(VOID_PTR)
				{
					UINT8 stackMarker = 0;
					const UINTN stackAddress = reinterpret_cast<UINTN>(&stackMarker);
					const UINTN stackStart = reinterpret_cast<UINTN>(g_contextSwitchStack);
					g_contextSwitchDiagnosticStackValid = stackAddress >= stackStart &&
						stackAddress - stackStart < sizeof(g_contextSwitchStack);
					g_contextSwitchDiagnosticPhase = 1;
					if (Kernel::System::Architecture::CpuArchitecture::SwitchContext(
						&g_contextSwitchContext, &g_contextSwitchReturnContext) !=
						Kernel::System::Architecture::CpuArchitectureStatus::Success)
					{
						g_contextSwitchDiagnosticPhase = 3;
						return;
					}
					g_contextSwitchDiagnosticPhase = 2;
				}

				void IrqLockDiagnosticHandler(UINTN, VOID_PTR, VOID_PTR)
				{}

				Kernel::System::Processes::SyscallStatus SyscallDiagnosticHandler(
					const Kernel::System::Processes::SyscallContext&, UINT64*, VOID_PTR)
				{
					return Kernel::System::Processes::SyscallStatus::Success;
				}

				void ReservedVectorDiagnosticHandler(UINTN, VOID_PTR, VOID_PTR)
				{}

				BOOLEAN HasSupervisorWritableNxKernelStack(UINT64 baseAddress, UINT64 topAddress)
				{
					if (baseAddress == 0 || topAddress <= baseAddress ||
						(baseAddress & (Kernel::Memory::VirtualMemoryPageSize - 1)) != 0 ||
						(topAddress - baseAddress) % Kernel::Memory::VirtualMemoryPageSize != 0)
						return FALSE;
					const UINTN pageCount = (topAddress - baseAddress) / Kernel::Memory::VirtualMemoryPageSize;
					for (UINTN pageIndex = 0; pageIndex < pageCount; ++pageIndex)
					{
						Kernel::Memory::PagePermissions permissions = Kernel::Memory::PagePermissions::None;
						const UINT64 pageAddress = baseAddress + pageIndex * Kernel::Memory::VirtualMemoryPageSize;
						if (Kernel::Memory::VirtualMemoryManager::GetKernelPagePermissions(pageAddress, &permissions) !=
							Kernel::Memory::VirtualMemoryStatus::Success ||
							permissions != Kernel::Memory::PagePermissions::Writable)
							return FALSE;
					}
					return TRUE;
				}

				BOOLEAN GuardedStackReservationsAreDisjoint(UINT64 firstLowerGuard, UINT64 firstUpperGuard,
					UINT64 secondLowerGuard, UINT64 secondUpperGuard)
				{
					constexpr UINT64 pageSize = Kernel::Memory::VirtualMemoryPageSize;
					constexpr UINT64 maximum = ~static_cast<UINT64>(0);
					if (firstUpperGuard <= firstLowerGuard || secondUpperGuard <= secondLowerGuard ||
						firstUpperGuard > maximum - pageSize || secondUpperGuard > maximum - pageSize)
						return FALSE;
					return firstUpperGuard + pageSize <= secondLowerGuard ||
						secondUpperGuard + pageSize <= firstLowerGuard;
				}

			}

			BOOLEAN RunGuardedEntryStackVerificationDiagnostics(Console& console,
				Kernel::Memory::KernelStack* const* stacks, UINTN stackCount, UINT64 expectedStackSize,
				BOOLEAN configured)
			{
				constexpr UINTN ExpectedStackCount = 5;
				BOOLEAN passed = configured && stacks != nullptr && stackCount == ExpectedStackCount;
				UINTN stackTops[ExpectedStackCount]{};
				for (UINTN stackIndex = 0; passed && stackIndex < stackCount; ++stackIndex)
				{
					if (stacks[stackIndex] == nullptr)
					{
						passed = FALSE;
						break;
					}
					const Kernel::Memory::KernelStack& stack = *stacks[stackIndex];
					UINT64 expectedUsableBase = 0;
					if (!stack.IsAllocated() || stack.GetMappedSize() != expectedStackSize ||
						stack.GetExecutionContextReferenceCount() != 1 || (stack.GetTopAddress() & 15) != 0 ||
						!MyOS::Common::TryAdd(stack.GetLowerGuardAddress(),
							Kernel::Memory::VirtualMemoryPageSize, expectedUsableBase) ||
						stack.GetUsableBaseAddress() != expectedUsableBase ||
						stack.GetTopAddress() <= stack.GetUsableBaseAddress() ||
						stack.GetTopAddress() - stack.GetUsableBaseAddress() != expectedStackSize ||
						stack.GetTopAddress() != stack.GetUpperGuardAddress() ||
						!HasSupervisorWritableNxKernelStack(stack.GetUsableBaseAddress(), stack.GetTopAddress()))
					{
						passed = FALSE;
						break;
					}
					stackTops[stackIndex] = static_cast<UINTN>(stack.GetTopAddress());
					UINT64 physicalAddress = 0;
					if (Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(stack.GetLowerGuardAddress(),
						&physicalAddress) != Kernel::Memory::VirtualMemoryStatus::AddressNotMapped ||
						Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(stack.GetUpperGuardAddress(),
							&physicalAddress) != Kernel::Memory::VirtualMemoryStatus::AddressNotMapped)
						passed = FALSE;
				}
				passed = passed && Kernel::System::MemoryManagement::GDT::MatchesStackTopsForTesting(
					stackTops, ExpectedStackCount);
				WriteResult(console, u8"guarded RSP0 and IST exception stacks",
					passed ? u8"PASS" : u8"FAIL");
				return passed;
			}

			BOOLEAN RunGuardedEntryStackAllocationRollbackDiagnostics(Console& console,
				const GuardedEntryStackRollbackDiagnosticInputs& inputs)
			{
				constexpr UINTN ExpectedStackCount = 5;
				BOOLEAN passed = Kernel::System::MemoryManagement::GDT::IsInitialized() &&
					Kernel::System::MemoryManagement::GDT::IsLoaded() &&
					inputs.BootstrapStackTops != nullptr && inputs.Stacks != nullptr &&
					inputs.StackCount == ExpectedStackCount && inputs.Configured != nullptr &&
					inputs.InitializeAndReportAllocationFailure != nullptr &&
					Kernel::System::MemoryManagement::GDT::MatchesStackTopsForTesting(
						inputs.BootstrapStackTops, ExpectedStackCount);
				if (passed)
				{
					const Kernel::Memory::Status injectionStatus =
						Kernel::Memory::PageAllocator::FailPageAllocationAfterForTesting(1);
					passed = injectionStatus == Kernel::Memory::Status::Success;
					if (passed)
					{
						const BOOLEAN allocationFailureReported =
							inputs.InitializeAndReportAllocationFailure(inputs.Context);
						Kernel::Memory::PageAllocator::ClearPageAllocationFailureForTesting();
						BOOLEAN allocationsRolledBack = !*inputs.Configured;
						for (UINTN stackIndex = 0; stackIndex < inputs.StackCount; ++stackIndex)
							allocationsRolledBack = allocationsRolledBack && inputs.Stacks[stackIndex] != nullptr &&
								!inputs.Stacks[stackIndex]->HasResources() &&
								inputs.Stacks[stackIndex]->GetExecutionContextReferenceCount() == 0;
						passed = allocationFailureReported && allocationsRolledBack &&
							Kernel::System::MemoryManagement::GDT::MatchesStackTopsForTesting(
								inputs.BootstrapStackTops, ExpectedStackCount);
					}
					else
						Kernel::Memory::PageAllocator::ClearPageAllocationFailureForTesting();
				}
				WriteResult(console, u8"guarded RSP0/IST allocation rollback preserves bootstrap TSS",
					passed ? u8"PASS" : u8"FAIL");
				return passed;
			}

			BOOLEAN RunAddressSpaceDiagnostics(Console& console, UINT64 firmwareCr3,
				UINT64* userAddressBase)
			{
				using namespace Kernel::Memory;
				if (userAddressBase == nullptr)
					return FALSE;
				AddressSpace addressSpace;
				const VirtualMemoryStatus createStatus = VirtualMemoryManager::CreateAddressSpace(addressSpace);
				const BOOLEAN created = createStatus == VirtualMemoryStatus::Success;
				WriteResult(console, u8"user address-space create", created ? u8"PASS" : u8"FAIL");
				if (!created)
					return FALSE;
				const UINT64 base = addressSpace.GetUserAddressBase();
				*userAddressBase = base;
				BOOLEAN passed = TRUE;

				KernelVirtualRange range;
				const VirtualMemoryStatus reserveStatus = VirtualMemoryManager::ReserveKernelVirtualRange(1, range);
				const BOOLEAN reserved = reserveStatus == VirtualMemoryStatus::Success && range.IsValid();
				const UINT64 reservedRangeBase = reserved ? range.GetReservedBaseAddress() : 0;
				const BOOLEAN guardedLayout = reserved && range.GetUsableBaseAddress() ==
					range.GetReservedBaseAddress() + VirtualMemoryPageSize &&
					range.GetUpperGuardAddress() == range.GetUsableBaseAddress() +
					range.GetUsablePageCount() * VirtualMemoryPageSize;
				WriteResult(console, u8"guarded kernel virtual-range reservation", guardedLayout ? u8"PASS" : u8"FAIL");
				passed = guardedLayout && passed;
				VOID_PTR kernelPage = reserved ? PageAllocator::AllocatePagesZeroed(1) : nullptr;
				const UINT64 physicalAddress = static_cast<UINT64>(reinterpret_cast<UINTN>(kernelPage));
				const VirtualMemoryStatus wxKernelStatus = kernelPage != nullptr
					? VirtualMemoryManager::MapKernelPage(range, 0, physicalAddress,
						PagePermissions::Writable | PagePermissions::Executable) : VirtualMemoryStatus::OutOfMemory;
				const BOOLEAN wxKernelRejected = kernelPage != nullptr && wxKernelStatus == VirtualMemoryStatus::InvalidParameters;
				const VirtualMemoryStatus mapKernelStatus = kernelPage != nullptr && reserved
					? VirtualMemoryManager::MapKernelPage(range, 0, physicalAddress, PagePermissions::Writable)
					: VirtualMemoryStatus::OutOfMemory;
				const BOOLEAN mappedKernelPage = mapKernelStatus == VirtualMemoryStatus::Success;
				const BOOLEAN boundaryRejected = mappedKernelPage && VirtualMemoryManager::MapKernelPage(
					range, 1, physicalAddress, PagePermissions::Writable) == VirtualMemoryStatus::InvalidParameters;
				const BOOLEAN duplicateMapRejected = mappedKernelPage && VirtualMemoryManager::MapKernelPage(
					range, 0, physicalAddress, PagePermissions::Writable) == VirtualMemoryStatus::AddressAlreadyMapped;
				UINT64 translated = 0;
				const BOOLEAN lowerGuardUnmapped = reserved && VirtualMemoryManager::TranslateKernelAddress(
					range.GetReservedBaseAddress(), &translated) == VirtualMemoryStatus::AddressNotMapped;
				const BOOLEAN upperGuardUnmapped = reserved && VirtualMemoryManager::TranslateKernelAddress(
					range.GetUpperGuardAddress(), &translated) == VirtualMemoryStatus::AddressNotMapped;
				const BOOLEAN kernelPageAccessible = mappedKernelPage &&
					VirtualMemoryManager::TranslateKernelAddress(range.GetUsableBaseAddress(), &translated) ==
					VirtualMemoryStatus::Success && translated == physicalAddress;
				if (mappedKernelPage)
					*static_cast<volatile UINT8*>(kernelPage) = 0x5A;
				const BOOLEAN rangeShared = mappedKernelPage &&
					VirtualMemoryManager::SwitchAddressSpace(addressSpace) == VirtualMemoryStatus::Success &&
					*reinterpret_cast<volatile const UINT8*>(static_cast<UINTN>(range.GetUsableBaseAddress())) == 0x5A;
				if (rangeShared)
					*reinterpret_cast<volatile UINT8*>(static_cast<UINTN>(range.GetUsableBaseAddress())) = 0xA5;
				const BOOLEAN kernelRestoredAfterSharedCheck =
					VirtualMemoryManager::SwitchToKernelAddressSpace() == VirtualMemoryStatus::Success;
				const BOOLEAN sharedWriteVisible = kernelRestoredAfterSharedCheck && mappedKernelPage &&
					*static_cast<volatile const UINT8*>(kernelPage) == 0xA5;
				const BOOLEAN mappedRangeProtected = mappedKernelPage &&
					VirtualMemoryManager::ReleaseKernelVirtualRange(range) == VirtualMemoryStatus::KernelRangeStillMapped;
				const VirtualMemoryStatus unmapKernelStatus = mappedKernelPage && kernelRestoredAfterSharedCheck
					? VirtualMemoryManager::UnmapKernelPage(range, 0) : VirtualMemoryStatus::InvalidParameters;
				UINT64 unmappedKernelPhysical = 0;
				const VirtualMemoryStatus unmappedKernelTranslationStatus = unmapKernelStatus ==
					VirtualMemoryStatus::Success
					? VirtualMemoryManager::TranslateKernelAddress(range.GetUsableBaseAddress(), &unmappedKernelPhysical)
					: VirtualMemoryStatus::InvalidParameters;
				const BOOLEAN kernelPageUnmapped = unmapKernelStatus == VirtualMemoryStatus::Success &&
					unmappedKernelTranslationStatus == VirtualMemoryStatus::AddressNotMapped;
				const VirtualMemoryStatus releaseRangeStatus = range.IsValid() &&
					(!mappedKernelPage || kernelPageUnmapped)
					? VirtualMemoryManager::ReleaseKernelVirtualRange(range) : VirtualMemoryStatus::InvalidParameters;
				const BOOLEAN rangeReleased = reserved && (!mappedKernelPage || kernelPageUnmapped) &&
					releaseRangeStatus == VirtualMemoryStatus::Success && !range.IsValid();
				const BOOLEAN kernelPageFreed = kernelPage != nullptr && (!mappedKernelPage ||
					kernelPageUnmapped) && PageAllocator::FreePages(kernelPage, 1) == Status::Success;
				WriteResult(console, u8"kernel mapping, guard pages, shared address-space visibility, and reclamation",
					wxKernelRejected && boundaryRejected && lowerGuardUnmapped && upperGuardUnmapped &&
					duplicateMapRejected && kernelPageAccessible && rangeShared && sharedWriteVisible && mappedRangeProtected &&
					kernelPageUnmapped && rangeReleased && kernelPageFreed ? u8"PASS" : u8"FAIL");
				passed = wxKernelRejected && boundaryRejected && duplicateMapRejected && lowerGuardUnmapped && upperGuardUnmapped &&
					kernelPageAccessible && rangeShared && sharedWriteVisible && mappedRangeProtected &&
					kernelPageUnmapped && rangeReleased && kernelPageFreed && passed;
				KernelVirtualRange reusedRange;
				const VirtualMemoryStatus reuseStatus = rangeReleased
					? VirtualMemoryManager::ReserveKernelVirtualRange(1, reusedRange) : VirtualMemoryStatus::InvalidParameters;
				const BOOLEAN rangeReused = reuseStatus == VirtualMemoryStatus::Success && reusedRange.IsValid() &&
					reusedRange.GetReservedBaseAddress() == reservedRangeBase;
				const VirtualMemoryStatus releaseReusedStatus = reusedRange.IsValid()
					? VirtualMemoryManager::ReleaseKernelVirtualRange(reusedRange) : VirtualMemoryStatus::InvalidParameters;
				WriteResult(console, u8"kernel virtual-range slot reclamation and reuse",
					rangeReused && releaseReusedStatus == VirtualMemoryStatus::Success ? u8"PASS" : u8"FAIL");
				passed = rangeReused && releaseReusedStatus == VirtualMemoryStatus::Success && passed;

				KernelStack stack;
				const BOOLEAN invalidStackParametersRejected =
					stack.Allocate(0) == KernelStackStatus::InvalidParameters &&
					stack.Allocate(VirtualMemoryPageSize, 24) == KernelStackStatus::InvalidParameters &&
					stack.Allocate(1023 * VirtualMemoryPageSize) == KernelStackStatus::InvalidParameters;
				const KernelStackStatus stackStatus = stack.Allocate(2 * VirtualMemoryPageSize + 1, 64);
				const UINT64 stackBase = stack.GetUsableBaseAddress();
				const UINT64 stackTop = stack.GetTopAddress();
				const BOOLEAN stackGeometry = stackStatus == KernelStackStatus::Success && stack.IsAllocated() &&
					invalidStackParametersRejected &&
					stack.GetRequestedSize() == 2 * VirtualMemoryPageSize + 1 &&
					stack.GetMappedSize() == 3 * VirtualMemoryPageSize && stack.GetAlignment() == 64 &&
					(stackTop & 63) == 0 && stackBase - stack.GetLowerGuardAddress() == VirtualMemoryPageSize &&
					stackTop == stack.GetUpperGuardAddress();
				WriteResult(console, u8"kernel stack allocation size, alignment and bounds",
					stackGeometry ? u8"PASS" : u8"FAIL");
				passed = stackGeometry && passed;
				UINT64 stackTranslation = 0;
				const VirtualMemoryStatus stackMapStatus = stackGeometry
					? VirtualMemoryManager::TranslateKernelAddress(stackBase, &stackTranslation)
					: VirtualMemoryStatus::InvalidParameters;
				const VirtualMemoryStatus stackLowerGuardStatus = stackGeometry
					? VirtualMemoryManager::TranslateKernelAddress(stack.GetLowerGuardAddress(), &stackTranslation)
					: VirtualMemoryStatus::InvalidParameters;
				const VirtualMemoryStatus stackUpperGuardStatus = stackGeometry
					? VirtualMemoryManager::TranslateKernelAddress(stackTop, &stackTranslation)
					: VirtualMemoryStatus::InvalidParameters;
				if (stackGeometry)
				{
					*reinterpret_cast<volatile UINT8*>(static_cast<UINTN>(stackBase)) = 0x5A;
					*reinterpret_cast<volatile UINT8*>(static_cast<UINTN>(stackTop - 1)) = 0xA5;
				}
				const BOOLEAN stackMappedAndGuarded = stackGeometry &&
					stackMapStatus == VirtualMemoryStatus::Success &&
					stackLowerGuardStatus == VirtualMemoryStatus::AddressNotMapped &&
					stackUpperGuardStatus == VirtualMemoryStatus::AddressNotMapped;
				WriteResult(console, u8"kernel stack pages mapped with unmapped guard pages",
					stackMappedAndGuarded ? u8"PASS" : u8"FAIL");
				passed = stackMappedAndGuarded && passed;
				const BOOLEAN stackPermissions = stackGeometry && HasSupervisorWritableNxKernelStack(stackBase, stackTop);
				WriteResult(console, u8"kernel stack pages are supervisor writable and NX",
					stackPermissions ? u8"PASS" : u8"FAIL");
				passed = stackPermissions && passed;
				const BOOLEAN retained = stackGeometry && stack.RetainForExecutionContext() == KernelStackStatus::Success;
				const BOOLEAN activeReleaseRejected = retained &&
					stack.Release() == KernelStackStatus::ExecutionContextActive &&
					stack.GetExecutionContextReferenceCount() == 1;
				const BOOLEAN referenceReleased = retained &&
					stack.ReleaseExecutionContextReference() == KernelStackStatus::Success;
				const BOOLEAN stackReleased = stackGeometry && referenceReleased &&
					stack.Release() == KernelStackStatus::Success && !stack.HasResources();
				const VirtualMemoryStatus stackUnmappedStatus = stackReleased
					? VirtualMemoryManager::TranslateKernelAddress(stackBase, &stackTranslation)
					: VirtualMemoryStatus::InvalidParameters;
				const KernelStackStatus finalStackCleanupStatus = stack.GetExecutionContextReferenceCount() == 0
					? stack.Release() : KernelStackStatus::ExecutionContextActive;
				const BOOLEAN stackCleanupComplete = finalStackCleanupStatus == KernelStackStatus::Success &&
					!stack.HasResources();
				WriteResult(console, u8"active execution context prevents stack reclamation",
					activeReleaseRejected && stackReleased &&
					stackUnmappedStatus == VirtualMemoryStatus::AddressNotMapped && stackCleanupComplete
					? u8"PASS" : u8"FAIL");
				passed = activeReleaseRejected && stackReleased &&
					stackUnmappedStatus == VirtualMemoryStatus::AddressNotMapped && stackCleanupComplete && passed;
				passed = RunKernelRangeReservationDiagnostics(console) && passed;
				passed = RunUserMemoryRangeDiagnostics(console) && passed;

				UserPage wxPage;
				const BOOLEAN wxAllocated = PageAllocator::AllocateUserPage(wxPage) == Status::Success;
				const VOID_PTR wxPageAddress = wxAllocated ? wxPage.GetAddress() : nullptr;
				const VirtualMemoryStatus wxStatus = wxAllocated
					? VirtualMemoryManager::MapUserPage(addressSpace, base, static_cast<UserPage&&>(wxPage),
						PagePermissions::Writable | PagePermissions::Executable) : VirtualMemoryStatus::OutOfMemory;
				const BOOLEAN wxRejected = wxAllocated && wxStatus == VirtualMemoryStatus::InvalidParameters;
				const BOOLEAN wxCleanup = wxStatus == VirtualMemoryStatus::Success
					? VirtualMemoryManager::UnmapUserPage(addressSpace, base) == VirtualMemoryStatus::Success
					: !wxAllocated || PageAllocator::FreePages(wxPageAddress, 1) == Status::Success;
				WriteResult(console, u8"W^X mapping rejection", wxRejected ? u8"PASS" : u8"FAIL");
				passed = wxRejected && wxCleanup && passed;

				UserPage userPage;
				const BOOLEAN userPageAllocated = PageAllocator::AllocateUserPage(userPage) == Status::Success;
				const VOID_PTR userPageAddress = userPageAllocated ? userPage.GetAddress() : nullptr;
				const UINT64 expectedPhysical = userPageAllocated ? userPage.GetPhysicalAddress() : 0;
				if (userPageAllocated)
					*static_cast<volatile UINT8*>(userPage.GetAddress()) = 0xA5;
				const VirtualMemoryStatus mapUserStatus = userPageAllocated
					? VirtualMemoryManager::MapUserPage(addressSpace, base, static_cast<UserPage&&>(userPage),
						PagePermissions::None) : VirtualMemoryStatus::OutOfMemory;
				const BOOLEAN userMapped = mapUserStatus == VirtualMemoryStatus::Success;
				if (userPageAllocated && !userMapped)
					passed = PageAllocator::FreePages(userPageAddress, 1) == Status::Success && passed;
				UINT64 translatedAddress = 0;
				const BOOLEAN translationMatches = userMapped && VirtualMemoryManager::TranslateUserAddress(
					addressSpace, base, &translatedAddress) == VirtualMemoryStatus::Success &&
					translatedAddress == expectedPhysical;
				const UINT64 kernelRootBeforeSwitch = VirtualMemoryManager::GetCurrentPageTableRoot();
				const VirtualMemoryStatus switchStatus = userMapped
					? VirtualMemoryManager::SwitchAddressSpace(addressSpace) : VirtualMemoryStatus::InvalidParameters;
				const UINT64 activeRoot = ReadCurrentPageTableRoot() & ~static_cast<UINT64>(0xFFF);
				const BOOLEAN pageVisible = switchStatus == VirtualMemoryStatus::Success && activeRoot != 0 &&
					activeRoot != kernelRootBeforeSwitch &&
					*reinterpret_cast<volatile const UINT8*>(static_cast<UINTN>(base)) == 0xA5;
				const VirtualMemoryStatus unmapUserStatus = userMapped
					? VirtualMemoryManager::UnmapUserPage(addressSpace, base) : VirtualMemoryStatus::InvalidParameters;
				const BOOLEAN staleTranslationRejected = unmapUserStatus == VirtualMemoryStatus::Success &&
					VirtualMemoryManager::TranslateUserAddress(addressSpace, base, &translatedAddress) ==
					VirtualMemoryStatus::AddressNotMapped;
				const BOOLEAN returnedToKernel = VirtualMemoryManager::SwitchToKernelAddressSpace() ==
					VirtualMemoryStatus::Success &&
					(ReadCurrentPageTableRoot() & ~static_cast<UINT64>(0xFFF)) ==
					VirtualMemoryManager::GetKernelPageTableRoot();
				const VirtualMemoryStatus destroyStatus = returnedToKernel
					? VirtualMemoryManager::DestroyAddressSpace(addressSpace) : VirtualMemoryStatus::AddressSpaceActive;
				const BOOLEAN addressSpaceDestroyed = destroyStatus == VirtualMemoryStatus::Success &&
					!addressSpace.IsInitialized();
				WriteResult(console, u8"user mapping, translation, address-space switch, and cleanup",
					translationMatches && pageVisible && staleTranslationRejected && returnedToKernel && addressSpaceDestroyed
					? u8"PASS" : u8"FAIL");
				passed = translationMatches && pageVisible && staleTranslationRejected && returnedToKernel &&
					addressSpaceDestroyed && passed;

				const UINT64 kernelRoot = VirtualMemoryManager::GetKernelPageTableRoot();
				const UINT64 currentRoot = ReadCurrentPageTableRoot() & ~static_cast<UINT64>(0xFFF);
				const BOOLEAN rootHandoff = firmwareCr3 != 0 && firmwareCr3 != kernelRoot &&
					kernelRoot == currentRoot && VirtualMemoryManager::GetCurrentPageTableRoot() == currentRoot;
				WriteDiagnosticText(console, u8"[KTEST] CR3 firmware=");
				WriteDiagnosticHex64(console, firmwareCr3);
				WriteDiagnosticText(console, u8" kernel=");
				WriteDiagnosticHex64(console, kernelRoot);
				WriteDiagnosticText(console, u8"\r\n");
				WriteResult(console, u8"firmware-to-kernel CR3 handoff", rootHandoff ? u8"PASS" : u8"FAIL");
				return rootHandoff && passed;
			}

			BOOLEAN RunCapabilityDiagnostics(Console& console, UINT64 userAddressBase)
			{
				using namespace Kernel::System::Processes;
				using Kernel::System::Time::KernelClock;
				using Kernel::System::Time::MonotonicClockReading;
				using Kernel::System::Time::MonotonicClockStatus;
				constexpr UINT32 ReadAccess = static_cast<UINT32>(MemoryMapAccess::Read);
				MonotonicClockReading initialClock{};
				if (KernelClock::ReadMonotonicClock(&initialClock) != MonotonicClockStatus::Success ||
					initialClock.FrequencyHz == 0 || initialClock.FrequencyHz > ~static_cast<UINT64>(0) / 60 ||
					initialClock.Ticks > ~static_cast<UINT64>(0) - initialClock.FrequencyHz * 60)
				{
					WriteResult(console, u8"capability expiry clock available", u8"FAIL");
					return FALSE;
				}
				WriteResult(console, u8"capability expiry clock available", u8"PASS");
				const UINT64 longExpiryTicks = initialClock.Ticks + initialClock.FrequencyHz * 60;
				const CapabilityRequest requests[] = {
					{ CapabilityType::MemoryMap, userAddressBase + 0x1000, ReadAccess },
					{ CapabilityType::MemoryMap, userAddressBase + 0x2000, ReadAccess },
					{ CapabilityType::MemoryMap, userAddressBase + 0x3000, ReadAccess }
				};
				const ProcessCreateRequest createRequest = {
					ProcessEnvironment::UserMode, SyscallAbi::NativeMyOS, 0,
					0x4D4F534149414701ULL, requests, sizeof(requests) / sizeof(requests[0])
				};
				ProcessId processId = 0;
				const BOOLEAN processCreated = ProcessManager::Create(createRequest, &processId) == ProcessStatus::Success;
				WriteResult(console, u8"capability diagnostic process create", processCreated ? u8"PASS" : u8"FAIL");
				if (!processCreated)
					return FALSE;
				ProcessId otherProcessId = 0;
				const BOOLEAN otherProcessCreated = ProcessManager::Create(createRequest, &otherProcessId) ==
					ProcessStatus::Success;
				WriteResult(console, u8"second capability test process create",
					otherProcessCreated ? u8"PASS" : u8"FAIL");
				if (!otherProcessCreated)
				{
					ProcessManager::Destroy(processId);
					return FALSE;
				}

				g_capabilityDiagnosticProcessId = processId;
				g_capabilityDiagnosticAddressA = requests[0].ResourceId;
				g_capabilityDiagnosticAddressC = requests[2].ResourceId;
				const BOOLEAN policyInstalled = SecurityManager::InstallCapabilityPolicy(
					DiagnosticCapabilityPolicy, nullptr) == SecurityStatus::Success;
				WriteResult(console, u8"scoped diagnostic authorization policy",
					policyInstalled ? u8"PASS" : u8"FAIL");
				Kernel::Memory::VirtualMemoryStatus memoryStatus =
					Kernel::Memory::VirtualMemoryStatus::InvalidParameters;
				auto expectDeniedMap = [&](UINT64 address, Kernel::Memory::PagePermissions permissions) -> BOOLEAN
				{
					Kernel::Memory::UserPage page;
					if (Kernel::Memory::PageAllocator::AllocateUserPage(page) != Kernel::Memory::Status::Success)
						return FALSE;
					const VOID_PTR pageAddress = page.GetAddress();
					const ProcessStatus status = ProcessManager::MapUserPage(processId, address,
						static_cast<Kernel::Memory::UserPage&&>(page), permissions, &memoryStatus);
					const ProcessStatus cleanupStatus = status == ProcessStatus::Success
						? ProcessManager::UnmapUserPage(processId, address, &memoryStatus) : ProcessStatus::Success;
					const BOOLEAN pageClean = status == ProcessStatus::Success
						? cleanupStatus == ProcessStatus::Success
						: Kernel::Memory::PageAllocator::FreePages(pageAddress, 1) == Kernel::Memory::Status::Success;
					return status == ProcessStatus::CapabilityDenied && pageClean;
				};

				const BOOLEAN automaticGrantDenied = expectDeniedMap(requests[0].ResourceId,
					Kernel::Memory::PagePermissions::None);
				WriteResult(console, u8"requested capability is not auto-granted",
					automaticGrantDenied ? u8"PASS" : u8"FAIL");
				const SecurityStatus installStatus = policyInstalled ? SecurityStatus::Success : SecurityStatus::PolicyDenied;
				CapabilityGrantId exactGrantId = 0, expiredGrantId = 0;
				SecurityStatus accessGrantStatus = SecurityStatus::NotInitialized;
				SecurityStatus scopeGrantStatus = SecurityStatus::NotInitialized;
				BOOLEAN accessAndScopeDenied = FALSE;
				if (policyInstalled)
				{
					const CapabilityRequest excessiveAccess = { CapabilityType::MemoryMap, requests[0].ResourceId,
						ReadAccess | static_cast<UINT32>(MemoryMapAccess::Write) };
					accessGrantStatus = SecurityManager::GrantCapability(processId, excessiveAccess,
						longExpiryTicks, &exactGrantId);
					scopeGrantStatus = SecurityManager::GrantCapability(processId, requests[1],
						longExpiryTicks, &exactGrantId);
					accessAndScopeDenied = accessGrantStatus == SecurityStatus::CapabilityNotRequested &&
						scopeGrantStatus == SecurityStatus::PolicyDenied;
				}
				WriteResult(console, u8"unrequested access and other resource scope denied",
					accessAndScopeDenied ? u8"PASS" : u8"FAIL");
				const SecurityStatus grantStatus = policyInstalled
					? SecurityManager::GrantCapability(processId, requests[0], longExpiryTicks, &exactGrantId)
					: installStatus;
				Kernel::Memory::UserPage writePage;
				const BOOLEAN writePageAllocated = Kernel::Memory::PageAllocator::AllocateUserPage(writePage) ==
					Kernel::Memory::Status::Success;
				const ProcessStatus writeMapStatus = writePageAllocated
					? ProcessManager::MapUserPage(processId, requests[0].ResourceId,
						static_cast<Kernel::Memory::UserPage&&>(writePage), Kernel::Memory::PagePermissions::Writable,
						&memoryStatus) : ProcessStatus::AddressSpaceFailure;
				if (writeMapStatus == ProcessStatus::Success)
					ProcessManager::UnmapUserPage(processId, requests[0].ResourceId, &memoryStatus);
				const BOOLEAN writeDenied = grantStatus == SecurityStatus::Success && writePageAllocated &&
					writeMapStatus == ProcessStatus::CapabilityDenied;
				const BOOLEAN writePageReleased = !writePage.IsValid() ||
					writePage.Release() == Kernel::Memory::Status::Success;
				WriteResult(console, u8"read-only grant rejects writable mapping",
					writeDenied && writePageReleased ? u8"PASS" : u8"FAIL");
				const BOOLEAN otherScopeDenied = grantStatus == SecurityStatus::Success &&
					expectDeniedMap(requests[1].ResourceId, Kernel::Memory::PagePermissions::None);
				WriteResult(console, u8"grant does not authorize another requested address",
					otherScopeDenied ? u8"PASS" : u8"FAIL");

				Kernel::Memory::UserPage otherProcessPage;
				const BOOLEAN otherPageAllocated = Kernel::Memory::PageAllocator::AllocateUserPage(otherProcessPage) ==
					Kernel::Memory::Status::Success;
				const ProcessStatus otherProcessMapStatus = otherPageAllocated
					? ProcessManager::MapUserPage(otherProcessId, requests[0].ResourceId,
						static_cast<Kernel::Memory::UserPage&&>(otherProcessPage), Kernel::Memory::PagePermissions::None,
						&memoryStatus) : ProcessStatus::AddressSpaceFailure;
				const BOOLEAN otherProcessDenied = otherProcessMapStatus == ProcessStatus::CapabilityDenied;
				const BOOLEAN otherProcessPageReleased = !otherProcessPage.IsValid() ||
					otherProcessPage.Release() == Kernel::Memory::Status::Success;
				WriteResult(console, u8"grant does not authorize another process",
					otherProcessDenied && otherProcessPageReleased ? u8"PASS" : u8"FAIL");

				Kernel::Memory::UserPage mappedPage;
				const BOOLEAN mappedPageAllocated = Kernel::Memory::PageAllocator::AllocateUserPage(mappedPage) ==
					Kernel::Memory::Status::Success;
				const UINT64 expectedPhysical = mappedPageAllocated ? mappedPage.GetPhysicalAddress() : 0;
				const ProcessStatus mappedStatus = grantStatus == SecurityStatus::Success && mappedPageAllocated
					? ProcessManager::MapUserPage(processId, requests[0].ResourceId,
						static_cast<Kernel::Memory::UserPage&&>(mappedPage), Kernel::Memory::PagePermissions::None,
						&memoryStatus) : ProcessStatus::CapabilityDenied;
				if (mappedStatus == ProcessStatus::Success && mappedPage.IsValid())
					mappedPage.Release();
				UINT64 translatedPhysical = 0;
				const ProcessStatus translatedStatus = mappedStatus == ProcessStatus::Success
					? ProcessManager::TranslateUserAddress(processId, requests[0].ResourceId,
						&translatedPhysical, &memoryStatus) : ProcessStatus::AddressSpaceFailure;
				const BOOLEAN mappedAndTranslated = mappedStatus == ProcessStatus::Success &&
					translatedStatus == ProcessStatus::Success && translatedPhysical == expectedPhysical;
				if (mappedPage.IsValid())
					mappedPage.Release();
				const ProcessStatus unmapStatus = mappedAndTranslated
					? ProcessManager::UnmapUserPage(processId, requests[0].ResourceId, &memoryStatus)
					: ProcessStatus::AddressSpaceFailure;
				WriteResult(console, u8"authorized read-only mapping and unmapping",
					mappedAndTranslated && unmapStatus == ProcessStatus::Success ? u8"PASS" : u8"FAIL");

				const BOOLEAN revoked = grantStatus == SecurityStatus::Success &&
					SecurityManager::RevokeCapability(processId, exactGrantId) == SecurityStatus::Success;
				const BOOLEAN revokedGrantDenied = revoked && expectDeniedMap(requests[0].ResourceId,
					Kernel::Memory::PagePermissions::None);
				WriteResult(console, u8"revocation immediately denies subsequent mapping",
					revokedGrantDenied ? u8"PASS" : u8"FAIL");

				MonotonicClockReading expiryClock{};
				const BOOLEAN expiryClockReadable = KernelClock::ReadMonotonicClock(&expiryClock) ==
					MonotonicClockStatus::Success && expiryClock.FrequencyHz != 0;
				const UINT64 expiryDurationTicks = expiryClock.FrequencyHz / 10 == 0 ? 1 : expiryClock.FrequencyHz / 10;
				const BOOLEAN expiryClockAvailable = expiryClockReadable &&
					expiryClock.Ticks <= ~static_cast<UINT64>(0) - expiryDurationTicks;
				const UINT64 shortExpiryTicks = expiryClockAvailable ? expiryClock.Ticks + expiryDurationTicks : 0;
				const SecurityStatus expiredGrantStatus = policyInstalled && expiryClockAvailable
					? SecurityManager::GrantCapability(processId, requests[2], shortExpiryTicks, &expiredGrantId)
					: installStatus;
				BOOLEAN expiryReached = FALSE;
				Kernel::System::Architecture::CpuInterruptState expiryInterruptState{};
				const BOOLEAN interruptsMasked = expiredGrantStatus == SecurityStatus::Success &&
					Kernel::System::Architecture::CpuArchitecture::SaveAndDisableInterrupts(&expiryInterruptState) ==
					Kernel::System::Architecture::CpuArchitectureStatus::Success;
				if (interruptsMasked)
				{
					for (UINTN spin = 0; spin < 100000000 && !expiryReached; ++spin)
					{
						MonotonicClockReading currentClock{};
						if (KernelClock::ReadMonotonicClock(&currentClock) != MonotonicClockStatus::Success)
							break;
						expiryReached = currentClock.Ticks >= shortExpiryTicks;
					}
					if (Kernel::System::Architecture::CpuArchitecture::RestoreInterrupts(expiryInterruptState) !=
						Kernel::System::Architecture::CpuArchitectureStatus::Success)
						expiryReached = FALSE;
				}
				const BOOLEAN expiredDenied = interruptsMasked && expiryReached &&
					expectDeniedMap(requests[2].ResourceId, Kernel::Memory::PagePermissions::None);
				WriteResult(console, u8"capability expiry remains enforced after prolonged interrupt masking",
					expiredDenied ? u8"PASS" : u8"FAIL");

				g_capabilityDiagnosticProcessId = 0;
				const BOOLEAN destroyed = ProcessManager::Destroy(processId) == ProcessStatus::Success;
				WriteResult(console, u8"capability diagnostic process cleanup", destroyed ? u8"PASS" : u8"FAIL");
				const BOOLEAN otherProcessDestroyed = ProcessManager::Destroy(otherProcessId) == ProcessStatus::Success;
				WriteResult(console, u8"second capability test process cleanup",
					otherProcessDestroyed ? u8"PASS" : u8"FAIL");
				return automaticGrantDenied && policyInstalled && accessAndScopeDenied && writeDenied &&
					writePageReleased && otherScopeDenied && otherProcessDenied && otherProcessPageReleased &&
					mappedAndTranslated && unmapStatus == ProcessStatus::Success && revokedGrantDenied &&
					expiredDenied && destroyed && otherProcessDestroyed;
			}


			BOOLEAN RunSyscallSafetyDiagnostics(Console& console)
			{
				using Kernel::System::Interrupts::InterruptDispatcher;
				using Kernel::System::Interrupts::InterruptStatus;
				using Kernel::System::Processes::SyscallAbi;
				using Kernel::System::Processes::SyscallDispatcher;
				using Kernel::System::Processes::SyscallStatus;
				const SyscallStatus entryDisabled = SyscallDispatcher::InstallAbiHandler(
					SyscallAbi::NativeMyOS, &SyscallDiagnosticHandler, nullptr);
				const SyscallStatus invalidAbi = SyscallDispatcher::InstallAbiHandler(
					static_cast<SyscallAbi>(0xFF), &SyscallDiagnosticHandler, nullptr);
				const InterruptStatus reservedRegistration = InterruptDispatcher::RegisterHandler(
					Kernel::System::Processes::SyscallInterruptVector, &ReservedVectorDiagnosticHandler, nullptr);
				const InterruptStatus reservedRemoval = InterruptDispatcher::UnregisterHandler(
					Kernel::System::Processes::SyscallInterruptVector);
				const BOOLEAN passed = entryDisabled == SyscallStatus::EntryDisabled &&
					invalidAbi == SyscallStatus::InvalidParameters &&
					reservedRegistration == InterruptStatus::ReservedVector &&
					reservedRemoval == InterruptStatus::ReservedVector;
				WriteResult(console, u8"user syscall entry remains disabled and vector 0x80 is reserved",
					passed ? u8"PASS" : u8"FAIL");
				return passed;
			}

			BOOLEAN RunCpuContextDiagnostics(Console& console)
			{
				using Kernel::System::Architecture::CpuArchitecture;
				using Kernel::System::Architecture::CpuArchitectureStatus;
				g_contextSwitchDiagnosticPhase = 0;
				g_contextSwitchDiagnosticStackValid = FALSE;
				const BOOLEAN overlappingStackRejected = CpuArchitecture::InitializeContext(&g_contextSwitchContext,
					&g_contextSwitchContext, 1024, CpuContextDiagnosticEntry, nullptr,
					&g_contextSwitchReturnContext) == CpuArchitectureStatus::InvalidParameters;
				WriteResult(console, u8"context initializer rejects overlapping stack",
					overlappingStackRejected ? u8"PASS" : u8"FAIL");
				const BOOLEAN initialized = CpuArchitecture::InitializeContext(&g_contextSwitchContext,
					g_contextSwitchStack, sizeof(g_contextSwitchStack), CpuContextDiagnosticEntry, nullptr,
					&g_contextSwitchReturnContext) == CpuArchitectureStatus::Success;
				WriteResult(console, u8"cooperative x64 context initialization",
					initialized ? u8"PASS" : u8"FAIL");
				if (!initialized)
					return FALSE;

				const BOOLEAN firstSwitchReturned = CpuArchitecture::SwitchContext(&g_contextSwitchReturnContext,
					&g_contextSwitchContext) == CpuArchitectureStatus::Success;
				const BOOLEAN yieldedOnDedicatedStack = firstSwitchReturned &&
					g_contextSwitchDiagnosticPhase == 1 && g_contextSwitchDiagnosticStackValid;
				WriteResult(console, u8"cooperative context enters and yields from dedicated stack",
					yieldedOnDedicatedStack ? u8"PASS" : u8"FAIL");
				const BOOLEAN resumedAndReturned = yieldedOnDedicatedStack &&
					CpuArchitecture::SwitchContext(&g_contextSwitchReturnContext, &g_contextSwitchContext) ==
					CpuArchitectureStatus::Success && g_contextSwitchDiagnosticPhase == 2;
				WriteResult(console, u8"cooperative context resumes and returns to caller",
					resumedAndReturned ? u8"PASS" : u8"FAIL");
				return overlappingStackRejected && initialized && yieldedOnDedicatedStack && resumedAndReturned;
			}

			BOOLEAN RunIrqSpinLockDiagnostics(Console& console)
			{
				using Kernel::System::Architecture::CpuArchitecture;
				using Kernel::System::Architecture::CpuArchitectureStatus;
				using Kernel::System::Architecture::CpuInterruptState;
				using Kernel::System::Interrupts::InterruptDispatcher;
				using Kernel::System::Interrupts::InterruptStatus;
				constexpr UINT32 InterruptEnableFlag = 1U << 9;
				constexpr UINTN DiagnosticVector = 0xF2;

				CpuInterruptState originalState{};
				const BOOLEAN initialStateSaved = CpuArchitecture::SaveAndDisableInterrupts(&originalState) ==
					CpuArchitectureStatus::Success;
				const BOOLEAN initialRestoreSucceeded = initialStateSaved &&
					CpuArchitecture::RestoreInterrupts(originalState) == CpuArchitectureStatus::Success;
				const BOOLEAN originallyEnabled = (originalState.Value & InterruptEnableFlag) != 0;
				const auto registrationStatus = initialRestoreSucceeded
					? InterruptDispatcher::RegisterHandler(DiagnosticVector, IrqLockDiagnosticHandler, nullptr)
					: InterruptStatus::UnsupportedArchitecture;
				BOOLEAN enabledStateRestored = FALSE;
				BOOLEAN dispatchSucceeded = FALSE;
				if (registrationStatus == InterruptStatus::Success)
				{
					BOOLEAN registrationStateEnabled = FALSE;
					enabledStateRestored = CaptureInterruptEnableState(&registrationStateEnabled) &&
						registrationStateEnabled == originallyEnabled;
					dispatchSucceeded = InterruptDispatcher::Dispatch(DiagnosticVector, nullptr) ==
						InterruptStatus::Success;
					BOOLEAN dispatchStateEnabled = FALSE;
					dispatchSucceeded = dispatchSucceeded && CaptureInterruptEnableState(&dispatchStateEnabled) &&
						dispatchStateEnabled == originallyEnabled;
				}

				CpuInterruptState outerState{};
				const BOOLEAN outerStateSaved = CpuArchitecture::SaveAndDisableInterrupts(&outerState) ==
					CpuArchitectureStatus::Success;
				BOOLEAN remainedDisabled = FALSE;
				BOOLEAN unregistered = FALSE;
				if (outerStateSaved && registrationStatus == InterruptStatus::Success)
				{
					unregistered = InterruptDispatcher::UnregisterHandler(DiagnosticVector) == InterruptStatus::Success;
					CpuInterruptState afterDisabledScope{};
					const BOOLEAN disabledStateCaptured = CpuArchitecture::SaveAndDisableInterrupts(&afterDisabledScope) ==
						CpuArchitectureStatus::Success;
					remainedDisabled = disabledStateCaptured && (afterDisabledScope.Value & InterruptEnableFlag) == 0;
					if (disabledStateCaptured)
						CpuArchitecture::RestoreInterrupts(afterDisabledScope);
					CpuArchitecture::RestoreInterrupts(outerState);
				}
				else if (outerStateSaved)
					CpuArchitecture::RestoreInterrupts(outerState);
				if (initialStateSaved)
					CpuArchitecture::RestoreInterrupts(originalState);

				const BOOLEAN passed = registrationStatus == InterruptStatus::Success &&
					enabledStateRestored && dispatchSucceeded && unregistered && remainedDisabled;
				WriteResult(console, u8"IRQ-safe handler registry preserves prior interrupt state",
					registrationStatus == InterruptStatus::Success && enabledStateRestored && dispatchSucceeded
						? u8"PASS" : u8"FAIL");
				WriteResult(console, u8"IRQ-safe handler registry preserves disabled interrupt state",
					unregistered && remainedDisabled ? u8"PASS" : u8"FAIL");
				return passed;
			}

			BOOLEAN RunLocalTimerDiagnostics(Console& console, BOOLEAN* interruptWaitPassed)
			{
				if (interruptWaitPassed == nullptr)
				{
					WriteResult(console, u8"PIT-calibrated local APIC periodic timer", u8"FAIL (invalid output)");
					return FALSE;
				}
				using Kernel::System::Interrupts::InterruptArchitecture;
				const auto startStatus = InterruptArchitecture::StartPeriodicLocalTimer(100);
				const BOOLEAN timerStartedHere = startStatus ==
					Kernel::System::Interrupts::InterruptArchitectureStatus::Success;
				if (!timerStartedHere && startStatus !=
					Kernel::System::Interrupts::InterruptArchitectureStatus::TimerAlreadyRunning)
				{
					WriteResult(console, u8"PIT-calibrated local APIC periodic timer", u8"FAIL (setup)");
					return FALSE;
				}

				UINT64 initialTicks = 0;
				UINT64 currentTicks = 0;
				BOOLEAN ticksReadable = InterruptArchitecture::ReadLocalTimerTicks(&initialTicks) ==
					Kernel::System::Interrupts::InterruptArchitectureStatus::Success;
				InterruptArchitecture::EnableInterrupts();
				for (UINTN spin = 0; ticksReadable && spin < 100000000 && currentTicks < initialTicks + 2; ++spin)
					ticksReadable = InterruptArchitecture::ReadLocalTimerTicks(&currentTicks) ==
						Kernel::System::Interrupts::InterruptArchitectureStatus::Success;

				const BOOLEAN ticksDelivered = ticksReadable && currentTicks >= initialTicks + 2;
				BOOLEAN atomicWaitPassed = FALSE;
				if (ticksDelivered)
				{
					using Kernel::System::Architecture::CpuArchitecture;
					using Kernel::System::Architecture::CpuArchitectureStatus;
					using Kernel::System::Architecture::CpuInterruptState;
					CpuInterruptState beforeWaitState{};
					const BOOLEAN beforeStateSaved = CpuArchitecture::SaveAndDisableInterrupts(&beforeWaitState) ==
						CpuArchitectureStatus::Success;
					UINT64 ticksBeforeWait = 0;
					const BOOLEAN ticksBeforeReadable = beforeStateSaved &&
						InterruptArchitecture::ReadLocalTimerTicks(&ticksBeforeWait) ==
						Kernel::System::Interrupts::InterruptArchitectureStatus::Success;
					const auto waitStatus = ticksBeforeReadable ? CpuArchitecture::EnableInterruptsAndWait()
						: CpuArchitectureStatus::InvalidParameters;
					CpuInterruptState wakeState{};
					const BOOLEAN wakeStateSaved = waitStatus == CpuArchitectureStatus::Success &&
						CpuArchitecture::SaveAndDisableInterrupts(&wakeState) == CpuArchitectureStatus::Success;
					const BOOLEAN interruptsEnabledOnWake = wakeStateSaved && (wakeState.Value & 0x200) != 0;
					UINT64 ticksAfterWait = 0;
					const BOOLEAN ticksAfterReadable = wakeStateSaved &&
						InterruptArchitecture::ReadLocalTimerTicks(&ticksAfterWait) ==
						Kernel::System::Interrupts::InterruptArchitectureStatus::Success;
					if (wakeStateSaved)
						CpuArchitecture::RestoreInterrupts(wakeState);
					if (beforeStateSaved)
						CpuArchitecture::RestoreInterrupts(beforeWaitState);
					atomicWaitPassed = ticksBeforeReadable && waitStatus == CpuArchitectureStatus::Success &&
						wakeStateSaved && interruptsEnabledOnWake && ticksAfterReadable && ticksAfterWait > ticksBeforeWait;
				}
				*interruptWaitPassed = atomicWaitPassed;
				WriteResult(console, u8"atomic x86/x64 enable-and-wait wakes on APIC timer",
					atomicWaitPassed ? u8"PASS" : u8"FAIL");
				const auto stopStatus = timerStartedHere ? InterruptArchitecture::StopPeriodicLocalTimer()
					: Kernel::System::Interrupts::InterruptArchitectureStatus::Success;
				const BOOLEAN timerPassed = ticksDelivered &&
					stopStatus == Kernel::System::Interrupts::InterruptArchitectureStatus::Success;
				WriteResult(console, u8"PIT-calibrated local APIC periodic timer",
					timerPassed ? u8"PASS (two ticks)" : u8"FAIL (interrupt or shutdown)");
				return timerPassed;
			}
#endif
#endif
		}
	}
}