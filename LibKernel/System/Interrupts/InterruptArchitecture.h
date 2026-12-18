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
	TimerCallbackNotRegistered,
	RollbackFailed
	};

	enum class InterruptControllerType : UINT8
	{
		Unknown,
		LApic,
		XApic,
		X2Apic,
		ArmGicV2,
		ArmGicV3,
		ArmGicV3_1,
		ArmGicV4,
		ArmGicV5,
		NVIC,
		VIC,
		Virtual,
	};

	struct Arm64GicCapabilities
	{
		UINT8 ArchitectureRevision = 0;
		UINT8 FirmwareReportedVersion = 0;
		BOOLEAN SecurityExtensionsEnabled = FALSE;
		UINT8 PhysicalPriorityBits = 0;
		UINT32 StandardSpiLimitExclusive = 32;
		UINT32 ExtendedPpiLimitExclusive = 0;
		UINT32 ExtendedSpiLimitExclusive = 0;
		BOOLEAN ExtendedPpiAdvertised = FALSE;
		BOOLEAN ExtendedSpiAdvertised = FALSE;
		BOOLEAN ExtendedPpiAccessible = FALSE;
		BOOLEAN ExtendedSpiAccessible = FALSE;
		BOOLEAN SystemRegisterInterfaceEnabled = FALSE;
		BOOLEAN NonSecureGroup1Enabled = FALSE;
	};

	constexpr BOOLEAN IsGicSpecialInterruptId(UINT32 interruptId)
	{
		return interruptId >= 1020 && interruptId <= 1023;
	}

	constexpr BOOLEAN IsValidGicPhysicalInterruptId(UINT32 interruptId)
	{
		return interruptId < 1020 ||
			(interruptId >= 1056 && interruptId <= 1119) ||
			(interruptId >= 4096 && interruptId <= 5119);
	}

	enum class InterruptTriggerMode : UINT8
	{
	Edge,
	Level
	};

	enum class InterruptPolarity : UINT8
	{
	ActiveHigh,
	ActiveLow
	};

	enum class InterruptDeliveryType : UINT8
	{
	LegacyVector,
	Msi,
	IoApicGsi,
	GicSpi,
	GicPpi,
	LocalTimer,
	GicSgi
	};

#if defined(_DEBUG) && defined(KERNEL_ARCH_ARM64)
	struct Arm64GicInterruptSourceState
	{
		UINT32 HardwareId = 0;
		UINT32 GroupRegister = 0;
		UINT32 ConfigurationRegister = 0;
		UINT8 Priority = 0;
		BOOLEAN Enabled = FALSE;
		BOOLEAN Pending = FALSE;
		BOOLEAN Active = FALSE;
	};

	struct Arm64GicSgiCompletionEvidence
	{
		UINT32 ReadToken = 0;
		UINT32 CompletedToken = 0;
		UINT64 CompletionCount = 0;
	};
#endif

#if defined(_DEBUG) && defined(KERNEL_ARCH_X64)
	struct X64IoApicInterruptSourceState
	{
		UINT32 HardwareId = 0;
		UINT32 RedirectionLow = 0;
		UINT32 RedirectionHigh = 0;
	};
#endif

	using InterruptSourcePrepareCompletion = BOOLEAN (*)(UINT32 hardwareId, VOID_PTR context);

	struct InterruptSourceDescriptor
	{
		InterruptControllerType Controller = InterruptControllerType::Unknown;
		UINT32 HardwareId = 0;
		UINT8 Vector = 0;
		InterruptTriggerMode Trigger = InterruptTriggerMode::Edge;
		InterruptPolarity Polarity = InterruptPolarity::ActiveHigh;
		BOOLEAN Maskable = FALSE;
		UINT64 AffinityMask = 0;
		UINT64 DeviceOwner = 0;
		InterruptDeliveryType Delivery = InterruptDeliveryType::LegacyVector;
		InterruptSourcePrepareCompletion PrepareCompletion = nullptr;
		VOID_PTR CompletionContext = nullptr;
	};

	struct InterruptCompletionPlan
	{
		BOOLEAN MaskSource;
		BOOLEAN Complete;
	};

	using InterruptMaskOperation = InterruptArchitectureStatus (*)(UINT32 hardwareId, VOID_PTR context);
	using InterruptConfigureOperation = InterruptArchitectureStatus (*)(
		const InterruptSourceDescriptor& source, VOID_PTR context);
	using InterruptAcknowledgeOperation = InterruptArchitectureStatus (*)(
		UINT32* hardwareId, UINT32* acknowledgeToken, VOID_PTR context);
	using InterruptCompleteOperation = InterruptArchitectureStatus (*)(UINT32 hardwareId,
		UINT32 acknowledgeToken, VOID_PTR context);
	using InterruptQueryOperation = InterruptArchitectureStatus (*)(
		UINT32 hardwareId, BOOLEAN* enabled, VOID_PTR context);

	struct InterruptControllerOperations
	{
		InterruptMaskOperation Mask = nullptr;
		InterruptMaskOperation Unmask = nullptr;
		InterruptConfigureOperation Configure = nullptr;
		InterruptAcknowledgeOperation Acknowledge = nullptr;
		InterruptCompleteOperation Complete = nullptr;
		InterruptQueryOperation Query = nullptr;
		VOID_PTR Context = nullptr;
	};

	constexpr InterruptCompletionPlan BuildInterruptCompletionPlan(
		const InterruptSourceDescriptor* source, BOOLEAN sourceKnown,
		BOOLEAN handlerSucceeded, BOOLEAN sourceCleared, BOOLEAN spurious)
	{
		if (spurious)
			return { FALSE, FALSE };
		const BOOLEAN levelSourceUnsafe = sourceKnown && source != nullptr &&
			source->Trigger == InterruptTriggerMode::Level && !sourceCleared;
		return { !sourceKnown || !handlerSucceeded || levelSourceUnsafe, TRUE };
	}

	inline InterruptArchitectureStatus ApplyInterruptCompletionPlan(
		const InterruptCompletionPlan& plan, UINT32 hardwareId, UINT32 acknowledgeToken,
		const InterruptControllerOperations& operations)
	{
		InterruptArchitectureStatus maskStatus = InterruptArchitectureStatus::Success;
		if (plan.MaskSource)
			maskStatus = operations.Mask == nullptr
				? InterruptArchitectureStatus::UnsupportedArchitecture
				: operations.Mask(hardwareId, operations.Context);
		if (maskStatus != InterruptArchitectureStatus::Success)
			return maskStatus;
		if (!plan.Complete)
			return maskStatus;
		const auto completeStatus = operations.Complete == nullptr
			? InterruptArchitectureStatus::UnsupportedArchitecture
			: operations.Complete(hardwareId, acknowledgeToken, operations.Context);
		return completeStatus == InterruptArchitectureStatus::Success ? maskStatus : completeStatus;
	}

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
#if defined(KERNEL_ARCH_X64)
		static InterruptArchitectureStatus InitializeX64IoApicRouting(
			const Kernel::System::Boot::BootInformation* bootInformation);
#endif
		static InterruptArchitectureStatus GetPciMsiMessage(UINT8 vector, UINT64* messageAddress, UINT32* messageData);
		static InterruptArchitectureStatus GetCurrentLocalApicId(UINT32* apicId);
		static InterruptArchitectureStatus GetArm64GicCapabilities(Arm64GicCapabilities* capabilities);
		static InterruptArchitectureStatus IsInterruptSourceSupported(UINT32 interruptId);
		static InterruptArchitectureStatus IsInterruptSourceConfigured(UINT32 interruptId,
			BOOLEAN* configured);
		static InterruptArchitectureStatus IsInterruptSourceInFlight(UINT32 interruptId,
			UINT8 vector, BOOLEAN* inFlight);
		static InterruptArchitectureStatus ResolveLegacyInterruptSource(UINT8 legacyIrq,
			UINT32* hardwareId, InterruptTriggerMode* trigger, InterruptPolarity* polarity);
		static InterruptArchitectureStatus GenerateSelfDirectedSgi(UINT32 interruptId);
		static VOID EnableInterrupts();
		static VOID AcknowledgeInterrupt(UINT32 interruptId = 0, UINT32 acknowledgeToken = 0);
		static BOOLEAN IsInterruptInService(UINT32 vector);
		static InterruptArchitectureStatus ConfigureInterruptSource(
			const InterruptSourceDescriptor& source);
		static InterruptArchitectureStatus MaskInterruptSource(UINT32 interruptId);
		static InterruptArchitectureStatus UnmaskInterruptSource(UINT32 interruptId);
		static InterruptArchitectureStatus QueryInterruptSource(UINT32 interruptId, BOOLEAN* enabled);
		static BOOLEAN IsLocalTimerInterrupt(UINT32 interruptId);
		static BOOLEAN DispatchLocalTimerInterrupt();
		static InterruptArchitectureStatus ReadPendingInterrupt(UINT32* interruptId,
			UINT32* acknowledgeToken);
		static InterruptControllerType GetControllerType();
		static BOOLEAN VerifyBspExceptionStack();
		static BOOLEAN IsInitialized();
		static UINT8 GetExtendedStateFeatureMask();
#if defined(_DEBUG) && defined(KERNEL_ARCH_ARM64)
		static InterruptArchitectureStatus CaptureGicInterruptSourceStateForTesting(
			UINT32 hardwareId, Arm64GicInterruptSourceState* state);
		static InterruptArchitectureStatus RestoreGicInterruptSourceStateForTesting(
			const Arm64GicInterruptSourceState& state);
		static BOOLEAN GetGicSgiCompletionEvidenceForTesting(UINT32 interruptId,
			Arm64GicSgiCompletionEvidence* evidence);
#endif
#if defined(_DEBUG) && defined(KERNEL_ARCH_X64)
		static InterruptArchitectureStatus VerifyX64IoApicRoutingForTesting(UINT32* failureStage,
			UINT32* expectedValue, UINT32* observedValue);
		static InterruptArchitectureStatus CaptureX64IoApicInterruptSourceStateForTesting(
			UINT32 hardwareId, X64IoApicInterruptSourceState* state);
		static InterruptArchitectureStatus RestoreX64IoApicInterruptSourceStateForTesting(
			const X64IoApicInterruptSourceState& state);
#endif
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
