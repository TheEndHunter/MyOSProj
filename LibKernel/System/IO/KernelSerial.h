#pragma once

#include <System/Boot/BootInformation.h>
#include <TypeDefs.h>

namespace Kernel::System
{
	enum class KernelSerialStatus : UINT8
	{
		Success,
		AlreadyInitialized,
		NotInitialized,
		InvalidParameters,
		UnsupportedDevice,
		DeviceNotMapped,
		TransmitTimeout,
		ReceiveBufferEmpty,
		ReceiveTimeout,
		ReceiveOverrun,
		ReceiveError,
		ClockUnavailable,
		TimerUnavailable,
		InterruptUnavailable,
		InvalidExecutionContext,
		AccessDenied,
		DeviceError,
		ReceiveUnavailable,
		Cancelled,
		ReceivePollingPaused
	};

	constexpr BOOLEAN IsKernelSerialReceiveServiceStatusRecoverable(KernelSerialStatus status)
	{
		switch (status)
		{
		case KernelSerialStatus::Success:
		case KernelSerialStatus::ReceiveBufferEmpty:
		case KernelSerialStatus::ReceiveError:
		case KernelSerialStatus::ReceiveOverrun:
		case KernelSerialStatus::ReceivePollingPaused:
			return TRUE;
		default:
			return FALSE;
		}
	}

	enum class KernelSerialReceiveError : UINT8
	{
		None = 0,
		Overrun = 1u << 0,
		Parity = 1u << 1,
		Framing = 1u << 2,
		Break = 1u << 3,
		Fifo = 1u << 4
	};

	inline constexpr UINT32 KernelSerialUnknownFifoCapacity = 0xFFFFFFFFu;
	inline constexpr UINTN KernelSerialReceiveBufferCapacity = 4096;

	struct KernelSerialCapabilities
	{
		BOOLEAN TransmitSupported = FALSE;
		BOOLEAN ReceiveSupported = FALSE;
		BOOLEAN ReceiveEnabled = FALSE;
		BOOLEAN ReceiveInterruptSupported = FALSE;
		BOOLEAN ReceiveInterruptEnabled = FALSE;
		BOOLEAN TransmitInterruptSupported = FALSE;
		BOOLEAN TransmitInterruptEnabled = FALSE;
		BOOLEAN PollingSupported = FALSE;
		BOOLEAN HardwareFlowControlSupported = FALSE;
		BOOLEAN HardwareFlowControlEnabled = FALSE;
		BOOLEAN SoftwareFlowControlSupported = FALSE;
		BOOLEAN SoftwareFlowControlEnabled = FALSE;
		BOOLEAN ConfigurableBaudRateSupported = FALSE;
		BOOLEAN DmaSupported = FALSE;
		BOOLEAN DmaEnabled = FALSE;
		UINT32 ReceiveFifoCapacity = KernelSerialUnknownFifoCapacity;
		UINT32 TransmitFifoCapacity = KernelSerialUnknownFifoCapacity;
	};

	struct KernelSerialStatistics
	{
		UINT64 BytesReceived = 0;
		UINT64 BytesTransmitted = 0;
		UINT64 DroppedBytes = 0;
		UINT64 HardwareOverruns = 0;
		UINT64 SoftwareBufferOverruns = 0;
		UINT64 ParityErrors = 0;
		UINT64 FramingErrors = 0;
		UINT64 BreakEvents = 0;
		UINT64 ReceiveInterruptCount = 0;
		UINT64 ReceiveTimeoutCount = 0;
		UINT32 ReceiveBufferHighWaterMark = 0;
	};

	enum class KernelSerialInterruptIdentityKind : UINT8
	{
		NotDescribed,
		DeviceTreeGicSpecifier,
		AcpiSpcrGlobalSystemInterrupt
	};

	struct KernelSerialInterruptSource
	{
		UINT32 HardwareId = 0;
		UINT32 FirmwareNumber = 0;
		UINT32 FirmwareFlags = 0;
		UINT32 InterruptParentPhandle = 0;
		UINT8 FirmwareType = 0;
		KernelSerialInterruptIdentityKind IdentityKind = KernelSerialInterruptIdentityKind::NotDescribed;
		BOOLEAN TriggerSpecified = FALSE;
		BOOLEAN LevelTriggered = FALSE;
		BOOLEAN PolaritySpecified = FALSE;
		BOOLEAN ActiveHigh = FALSE;
	};

	struct KernelSerialReceiveInterruptState
	{
		UINT32 SupportedMask = 0;
		UINT32 Mask = 0;
		UINT32 RawStatus = 0;
		UINT32 MaskedStatus = 0;
		BOOLEAN ReceiveFifoEmpty = FALSE;
	};

	class KernelSerial
	{
	public:
		static KernelSerialStatus InitializeEarly(const Kernel::System::Boot::BootInformation* bootInformation);
		static KernelSerialStatus Initialize(const Kernel::System::Boot::BootInformation* bootInformation);
		static KernelSerialStatus InitializeReceive();
		static KernelSerialStatus EnableReceiveService();
		static KernelSerialStatus ServiceReceive(UINTN* bytesReceived);
		static KernelSerialStatus PauseReceivePolling();
		static KernelSerialStatus ResumeReceivePolling();
		static BOOLEAN IsReceiveServiceEnabled();
		static KernelSerialStatus IsReceiveSupported(BOOLEAN* supported);
		// TryReadByte polls the hardware FIFO; Read consumes bytes queued in the common receive buffer.
		static KernelSerialStatus TryReadByte(UINT8* value, UINT8* errorFlags = nullptr);
		static KernelSerialStatus EnqueueReceivedByte(UINT8 value, UINT8 errorFlags = 0);
		static KernelSerialStatus EnqueueReceivedBytes(const UINT8* buffer, UINTN length, UINTN* bytesQueued);
		static KernelSerialStatus Read(UINT8* buffer, UINTN capacity, UINTN* bytesRead);
		static KernelSerialStatus ReadWithTimeout(UINT8* buffer, UINTN capacity, UINTN* bytesRead,
			UINT64 timeoutMilliseconds);
		static KernelSerialStatus GetReceiveBufferCapacity(UINTN* capacity);
		static KernelSerialStatus GetAvailableBytes(UINTN* availableBytes);
		static KernelSerialStatus EnableReceiveInterrupts();
		static KernelSerialStatus DisableReceiveInterrupts();
		static KernelSerialStatus GetReceiveInterruptSource(KernelSerialInterruptSource* source);
		static KernelSerialStatus GetReceiveInterruptState(KernelSerialReceiveInterruptState* state);
		static KernelSerialStatus ClearReceiveInterruptConditions();
		static KernelSerialStatus ReadByteForReceiveInterrupt(UINT8* value, UINT8* errorFlags,
			UINT32* rawStatus, UINT32* maskedStatus, BOOLEAN* receiveFifoEmpty);
		static KernelSerialStatus IsReceiveInterruptSourceCleared(BOOLEAN* cleared);
		static KernelSerialStatus RestoreReceiveInterruptEnableState(BOOLEAN enabled);
		static KernelSerialStatus FlushReceiveBuffer();
		static KernelSerialStatus GetCapabilities(KernelSerialCapabilities* capabilities);
		static KernelSerialStatus GetStatistics(KernelSerialStatistics* statistics);
		static KernelSerialStatus Write(const CHAR8* text, UINTN length);
		static BOOLEAN IsInitialized();
#if defined(_DEBUG)
		static BOOLEAN VerifyHardwareErrorDecodingForTesting();
#if defined(KERNEL_ARCH_ARM64)
		static BOOLEAN VerifyArm64UartDiscoveryForTesting();
#endif
#endif
	};
}
