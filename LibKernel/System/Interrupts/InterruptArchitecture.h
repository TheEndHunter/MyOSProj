#pragma once

#include <TypeDefs.h>
#include <System/Boot/BootInformation.h>

namespace Kernel::System::Interrupts
{
	inline constexpr UINTN LocalTimerInterruptVector = 0x30;

	enum class InterruptArchitectureStatus : UINT8
	{
		Success,
		AlreadyInitialized,
		UnsupportedArchitecture,
		InvalidParameters,
		LoadFailed,
		TimerAlreadyRunning,
		TimerNotRunning,
		TimerCalibrationFailed,
		InvalidTimerFrequency,
		TimerCallbackAlreadyRegistered,
		TimerCallbackNotRegistered
	};

	enum class InterruptControllerType : UINT8
	{
		Unknown,
		Apic,
		ArmGicV2,
		ArmGicV3
	};

	using LocalTimerCallback = void (*)(VOID_PTR context);

	enum class ExtendedStateFeature : UINT8
	{
		X87 = 1u << 0,
		Sse = 1u << 1,
		Xsave = 1u << 2,
		Avx = 1u << 3
	};

	class InterruptArchitecture
	{
	public:
		// xAPIC MMIO and AHCI DMA currently rely on firmware-preserved identity mappings.
		static InterruptArchitectureStatus Initialize(
			const Kernel::System::Boot::BootInformation* bootInformation = nullptr);
		static InterruptArchitectureStatus GetPciMsiMessage(UINT8 vector, UINT64* messageAddress, UINT32* messageData);
		static InterruptArchitectureStatus GetCurrentLocalApicId(UINT32* apicId);
		static VOID EnableInterrupts();
		static VOID AcknowledgeInterrupt(UINT32 interruptId = 0, UINT32 acknowledgeToken = 0);
		static InterruptArchitectureStatus ReadPendingInterrupt(UINT32* interruptId,
			UINT32* acknowledgeToken);
		static InterruptControllerType GetControllerType();
		static BOOLEAN VerifyBspExceptionStack();
		static BOOLEAN IsInitialized();
		static UINT8 GetExtendedStateFeatureMask();
		// x64-only, single-CPU boot-time timer; stop it outside interrupt handlers.
		static InterruptArchitectureStatus StartPeriodicLocalTimer(UINT32 frequencyHz);
		static InterruptArchitectureStatus StopPeriodicLocalTimer();
		// The callback runs in the local timer interrupt and must be nonblocking and allocation-free.
		static InterruptArchitectureStatus RegisterLocalTimerCallback(LocalTimerCallback callback,
			VOID_PTR context);
		static InterruptArchitectureStatus UnregisterLocalTimerCallback();
		static InterruptArchitectureStatus ReadLocalTimerTicks(UINT64* ticks);
	};
}
