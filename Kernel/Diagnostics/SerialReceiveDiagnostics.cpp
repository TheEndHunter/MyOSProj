#include "SerialReceiveDiagnostics.h"

#if defined(_DEBUG) && (defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64))
#include <KTest/KTest.h>
#include <System/Architecture/CpuArchitecture.h>
#include <System/Interrupts/InterruptArchitecture.h>
#include <System/Interrupts/InterruptDispatcher.h>
#include <System/Processes/ThreadManager.h>

namespace Kernel::System::Diagnostics
{
namespace
{
#if defined(KERNEL_ARCH_ARM64)
	struct Arm64Pl011InterruptDiagnosticState
	{
		UINT32 HardwareId = 0;
		UINT32 ExpectedVector = 0;
		volatile UINT32 InvocationCount = 0;
		volatile UINT32 ObservedVector = 0xFFFFFFFF;
		volatile UINT32 ReceivedValue = 0;
		volatile UINT32 ErrorFlags = 0xFFFFFFFF;
		volatile UINT32 RawStatus = 0;
		volatile UINT32 MaskedStatus = 0;
		volatile UINT32 ReceiveFifoEmpty = 0;
		volatile UINT32 ReadStatus = static_cast<UINT32>(Kernel::System::KernelSerialStatus::DeviceError);
	};

	void Arm64Pl011InterruptDiagnosticHandler(UINTN vector, VOID_PTR, VOID_PTR context)
	{
		auto* state = static_cast<Arm64Pl011InterruptDiagnosticState*>(context);
		if (state == nullptr || state->InvocationCount != 0)
			return;
		UINT8 value = 0;
		UINT8 errors = 0;
		UINT32 rawStatus = 0;
		UINT32 maskedStatus = 0;
		BOOLEAN fifoEmpty = FALSE;
		const auto status = Kernel::System::KernelSerial::ReadByteForReceiveInterrupt(
			&value, &errors, &rawStatus, &maskedStatus, &fifoEmpty);
		state->ObservedVector = static_cast<UINT32>(vector);
		state->ReceivedValue = value;
		state->ErrorFlags = errors;
		state->RawStatus = rawStatus;
		state->MaskedStatus = maskedStatus;
		state->ReceiveFifoEmpty = fifoEmpty;
		state->ReadStatus = static_cast<UINT32>(status);
		state->InvocationCount = 1;
	}

	BOOLEAN Arm64Pl011InterruptPrepareCompletion(UINT32 hardwareId, VOID_PTR context)
	{
		auto* state = static_cast<Arm64Pl011InterruptDiagnosticState*>(context);
		if (state == nullptr || hardwareId != state->HardwareId)
			return FALSE;
		BOOLEAN cleared = FALSE;
		return Kernel::System::KernelSerial::IsReceiveInterruptSourceCleared(&cleared) ==
			Kernel::System::KernelSerialStatus::Success && cleared;
	}

	BOOLEAN RunArm64Pl011InterruptDeliveryDiagnostic(Console& console)
	{
		using namespace Kernel::System;
		using namespace Kernel::System::Interrupts;
		constexpr UINT8 ExpectedByte = 0xA5;
		KernelSerialInterruptSource firmwareSource{};
		Arm64GicInterruptSourceState previousControllerState{};
		KernelSerialReceiveInterruptState previousUartState{};
		Arm64Pl011InterruptDiagnosticState handlerState{};
		InterruptSourceDescriptor source{};
		UINTN existingVector = 0;
		UINTN vector = 0;
		BOOLEAN controllerStateCaptured = FALSE;
		BOOLEAN pollingPaused = FALSE;
		BOOLEAN controllerTouched = FALSE;
		BOOLEAN handlerRegistered = FALSE;
		BOOLEAN uartInterruptEnableAttempted = FALSE;
		BOOLEAN readyWritten = FALSE;
		BOOLEAN deliveryPassed = FALSE;
		BOOLEAN cleanupPassed = TRUE;
		BOOLEAN previousUartReceiveInterruptEnabled = FALSE;
		InterruptStatus unregisterStatus = InterruptStatus::Success;
		InterruptArchitectureStatus configureStatus = InterruptArchitectureStatus::UnsupportedArchitecture;
		UINT32 failureStage = 1;

		BOOLEAN setupPassed = KernelSerial::GetReceiveInterruptSource(&firmwareSource) ==
			KernelSerialStatus::Success && firmwareSource.HardwareId >= 32 &&
			firmwareSource.HardwareId < 1020 &&
			InterruptArchitecture::IsInterruptSourceSupported(firmwareSource.HardwareId) ==
				InterruptArchitectureStatus::Success &&
			!InterruptDispatcher::FindVectorForHardwareSource(firmwareSource.HardwareId, &existingVector);
		if (setupPassed)
			failureStage = 2;
		InterruptTriggerMode trigger = InterruptTriggerMode::Level;
		if (setupPassed)
		{
			if (firmwareSource.TriggerSpecified)
			{
				trigger = firmwareSource.LevelTriggered
					? InterruptTriggerMode::Level : InterruptTriggerMode::Edge;
				setupPassed = firmwareSource.PolaritySpecified && firmwareSource.ActiveHigh;
			}
			else
			{
				setupPassed = InterruptArchitecture::CaptureGicInterruptSourceStateForTesting(
					firmwareSource.HardwareId, &previousControllerState) ==
					InterruptArchitectureStatus::Success;
				controllerStateCaptured = setupPassed;
				if (setupPassed)
				{
					const UINT32 shift = (firmwareSource.HardwareId % 16) * 2 + 1;
					trigger = (previousControllerState.ConfigurationRegister & (1U << shift)) != 0
						? InterruptTriggerMode::Edge : InterruptTriggerMode::Level;
				}
			}
		}
		if (setupPassed)
			failureStage = 3;
		if (setupPassed && !controllerStateCaptured)
		{
			setupPassed = InterruptArchitecture::CaptureGicInterruptSourceStateForTesting(
				firmwareSource.HardwareId, &previousControllerState) ==
				InterruptArchitectureStatus::Success;
			controllerStateCaptured = setupPassed;
		}
		if (setupPassed)
			failureStage = 4;
		if (setupPassed)
			setupPassed = !previousControllerState.Pending && !previousControllerState.Active;
		if (setupPassed)
			failureStage = 5;
		if (setupPassed)
		{
			setupPassed = KernelSerial::PauseReceivePolling() == KernelSerialStatus::Success;
			pollingPaused = setupPassed;
		}
		if (setupPassed)
			failureStage = 6;
		if (setupPassed)
		{
			setupPassed = KernelSerial::GetReceiveInterruptState(&previousUartState) ==
				KernelSerialStatus::Success;
			previousUartReceiveInterruptEnabled =
				(previousUartState.Mask & (1U << 4)) != 0;
			setupPassed = setupPassed && !previousUartReceiveInterruptEnabled &&
				previousUartState.ReceiveFifoEmpty;
		}
		if (setupPassed)
			failureStage = 7;
		if (setupPassed)
		{
			setupPassed = KernelSerial::ClearReceiveInterruptConditions() == KernelSerialStatus::Success &&
				KernelSerial::GetReceiveInterruptState(&previousUartState) == KernelSerialStatus::Success &&
				(previousUartState.RawStatus & (1U << 4)) == 0 &&
				(previousUartState.MaskedStatus & (1U << 4)) == 0;
		}
		if (setupPassed)
			failureStage = 8;
		if (setupPassed)
		{
			setupPassed = InterruptArchitecture::MaskInterruptSource(firmwareSource.HardwareId) ==
				InterruptArchitectureStatus::Success;
			controllerTouched = setupPassed;
		}
		if (setupPassed)
			failureStage = 9;
		if (setupPassed)
		{
			source.Controller = InterruptArchitecture::GetControllerType();
			source.HardwareId = firmwareSource.HardwareId;
			source.Trigger = trigger;
			source.Polarity = InterruptPolarity::ActiveHigh;
			source.Maskable = TRUE;
			source.AffinityMask = 1;
			source.DeviceOwner = 0x493130504C303131ULL;
			source.Delivery = InterruptDeliveryType::GicSpi;
			source.PrepareCompletion = &Arm64Pl011InterruptPrepareCompletion;
			source.CompletionContext = &handlerState;
			handlerState.HardwareId = firmwareSource.HardwareId;
			const auto registrationStatus = InterruptDispatcher::RegisterSourceHandler(
				&source, &Arm64Pl011InterruptDiagnosticHandler, &handlerState);
			handlerRegistered = registrationStatus == InterruptStatus::Success;
			setupPassed = handlerRegistered;
		}
		if (setupPassed)
			failureStage = 10;
		if (setupPassed)
		{
			vector = source.Vector;
			handlerState.ExpectedVector = static_cast<UINT32>(vector);
			configureStatus = InterruptArchitecture::ConfigureInterruptSource(source);
			setupPassed = configureStatus == InterruptArchitectureStatus::Success;
		}
		if (setupPassed)
			failureStage = 11;
		if (setupPassed)
		{
			setupPassed = InterruptArchitecture::UnmaskInterruptSource(firmwareSource.HardwareId) ==
				InterruptArchitectureStatus::Success;
			controllerTouched = TRUE;
		}
		if (setupPassed)
			failureStage = 12;
		if (setupPassed)
		{
			uartInterruptEnableAttempted = TRUE;
			setupPassed = KernelSerial::EnableReceiveInterrupts() == KernelSerialStatus::Success;
		}
		if (setupPassed)
			failureStage = 13;
		if (setupPassed)
		{
			if (console.Write(u8"[I10-SPI] firmware identity kind/number/flags/GIC INTID:\r\n") !=
				Console::Status::Success)
				setupPassed = FALSE;
			else
			{
				KTest::WriteDiagnosticHex64(console, static_cast<UINT64>(firmwareSource.IdentityKind));
				KTest::WriteDiagnosticHex64(console, firmwareSource.FirmwareNumber);
				KTest::WriteDiagnosticHex64(console, firmwareSource.FirmwareFlags);
				KTest::WriteDiagnosticHex64(console, firmwareSource.HardwareId);
				setupPassed = console.Write(u8"\r\n[I10-SPI] READY\r\n") == Console::Status::Success;
				readyWritten = setupPassed;
			}
		}
		if (setupPassed)
			failureStage = 14;
		if (setupPassed)
		{
			UINT64 startTicks = 0;
			UINT64 frequency = 0;
			setupPassed = Kernel::System::Architecture::CpuArchitecture::ReadMonotonicCounter(
				&startTicks, &frequency) ==
				Kernel::System::Architecture::CpuArchitectureStatus::Success &&
				frequency != 0 && frequency <= ~static_cast<UINT64>(0) / 5 &&
				startTicks <= ~static_cast<UINT64>(0) - frequency * 5;
			if (setupPassed)
			{
				failureStage = 15;
				const UINT64 deadline = startTicks + frequency * 5;
				UINT64 currentTicks = startTicks;
				while (handlerState.InvocationCount == 0 && currentTicks < deadline &&
					Kernel::System::Architecture::CpuArchitecture::ReadMonotonicTicks(&currentTicks) ==
						Kernel::System::Architecture::CpuArchitectureStatus::Success)
				{}
				deliveryPassed = handlerState.InvocationCount == 1 &&
					handlerState.ObservedVector == handlerState.ExpectedVector &&
					handlerState.ReceivedValue == ExpectedByte && handlerState.ErrorFlags == 0 &&
					handlerState.ReceiveFifoEmpty != 0 &&
					handlerState.ReadStatus == static_cast<UINT32>(KernelSerialStatus::Success) &&
					(handlerState.RawStatus & (1U << 4)) != 0 &&
					(handlerState.MaskedStatus & (1U << 4)) != 0;
			}
			setupPassed = setupPassed && deliveryPassed;
		}

		if (pollingPaused)
		{
			if (uartInterruptEnableAttempted && KernelSerial::DisableReceiveInterrupts() !=
				KernelSerialStatus::Success)
				cleanupPassed = FALSE;
			if (KernelSerial::ClearReceiveInterruptConditions() != KernelSerialStatus::Success)
				cleanupPassed = FALSE;
		}
		if (controllerTouched && InterruptArchitecture::MaskInterruptSource(firmwareSource.HardwareId) !=
			InterruptArchitectureStatus::Success)
			cleanupPassed = FALSE;
		if (handlerRegistered)
		{
			unregisterStatus = InterruptDispatcher::UnregisterHandler(vector);
			if (unregisterStatus != InterruptStatus::Success)
				cleanupPassed = FALSE;
		}
		if (controllerStateCaptured && controllerTouched &&
			InterruptArchitecture::RestoreGicInterruptSourceStateForTesting(previousControllerState) !=
				InterruptArchitectureStatus::Success)
			cleanupPassed = FALSE;
		if (pollingPaused)
		{
			if (uartInterruptEnableAttempted && KernelSerial::RestoreReceiveInterruptEnableState(
				previousUartReceiveInterruptEnabled) != KernelSerialStatus::Success)
				cleanupPassed = FALSE;
			if (KernelSerial::ResumeReceivePolling() != KernelSerialStatus::Success)
				cleanupPassed = FALSE;
		}
		if (setupPassed && !cleanupPassed)
			failureStage = 16;

		const BOOLEAN passed = setupPassed && readyWritten && deliveryPassed && cleanupPassed;
		if (!passed)
		{
			KTest::WriteDiagnosticText(console,
				u8"I10 SPI failure stage/configure-status/INTID/identity-kind/firmware-number/flags/ready/delivered/cleanup:");
			KTest::WriteDiagnosticHex64(console, failureStage);
			KTest::WriteDiagnosticHex64(console, static_cast<UINT64>(configureStatus));
			KTest::WriteDiagnosticHex64(console, firmwareSource.HardwareId);
			KTest::WriteDiagnosticHex64(console, static_cast<UINT64>(firmwareSource.IdentityKind));
			KTest::WriteDiagnosticHex64(console, firmwareSource.FirmwareNumber);
			KTest::WriteDiagnosticHex64(console, firmwareSource.FirmwareFlags);
			KTest::WriteDiagnosticHex64(console, readyWritten);
			KTest::WriteDiagnosticHex64(console, deliveryPassed);
			KTest::WriteDiagnosticHex64(console, cleanupPassed);
		}
		KTest::WriteResult(console,
			u8"ARM64 PL011 firmware-described SPI delivery, acknowledgment, cleanup and polling restoration",
			passed ? u8"PASS" : u8"FAIL");
		console.Write(passed ? u8"[I10-SPI] PASS\r\n" : u8"[I10-SPI] FAIL\r\n");
		return passed;
	}
#endif

	BOOLEAN RunSerialStdioHostInputDiagnostic(Console& console, UINT8* pendingBytes,
		UINT8* pendingErrors, UINTN pendingCapacity, UINTN& pendingCount)
	{
		using Kernel::System::KernelSerial;
		using Kernel::System::KernelSerialStatus;
		UINT8 activationByte = 0;
		UINTN activationBytesRead = 0;
		UINTN activationBytesPolled = 0;
		const KernelSerialStatus activationPollStatus = KernelSerial::ServiceReceive(
			&activationBytesPolled);
		if (!Kernel::System::IsKernelSerialReceiveServiceStatusRecoverable(activationPollStatus))
			return FALSE;
		const auto activationStatus = KernelSerial::Read(&activationByte, 1, &activationBytesRead);
		if (activationStatus == KernelSerialStatus::ReceiveBufferEmpty)
			return TRUE;
		if (activationStatus != KernelSerialStatus::Success || activationBytesRead != 1)
			return FALSE;
		if (activationByte != 0)
		{
			if (pendingCount == pendingCapacity)
				return FALSE;
			pendingBytes[pendingCount] = activationByte;
			pendingErrors[pendingCount] = 0;
			++pendingCount;
			return TRUE;
		}

#if defined(KERNEL_ARCH_ARM64)
		if (!RunArm64Pl011InterruptDeliveryDiagnostic(console))
			return FALSE;
#endif

		static constexpr CHAR8 expectedPayload[] = u8"SER05-PING";
		UINT8 receivedPayload[sizeof(expectedPayload) - 1]{};

		if (console.Write(u8"[SER05] READY\r\n") != Console::Status::Success)
		{
			KTest::WriteResult(console, u8"QemuRunner serial stdio host input echo", u8"FAIL");
			return FALSE;
		}

		BOOLEAN payloadMatches = TRUE;
		for (UINTN index = 0; index < sizeof(receivedPayload); ++index)
		{
			KernelSerialStatus status = KernelSerialStatus::ReceiveBufferEmpty;
			UINTN bytesRead = 0;
			for (UINTN attempt = 0; attempt < 1000000; ++attempt)
			{
				UINTN serviceBytes = 0;
				const KernelSerialStatus serviceStatus = KernelSerial::ServiceReceive(&serviceBytes);
				if (!Kernel::System::IsKernelSerialReceiveServiceStatusRecoverable(serviceStatus))
				{
					status = serviceStatus;
					break;
				}
				status = KernelSerial::Read(&receivedPayload[index], 1, &bytesRead);
				if (status != KernelSerialStatus::ReceiveBufferEmpty)
					break;
			}
			if (status != KernelSerialStatus::Success || bytesRead != 1)
			{
				payloadMatches = FALSE;
				break;
			}
			payloadMatches = payloadMatches &&
				receivedPayload[index] == static_cast<UINT8>(expectedPayload[index]);
		}

		if (!payloadMatches)
		{
			KTest::WriteResult(console, u8"QemuRunner serial stdio host input echo", u8"FAIL");
			return FALSE;
		}

		static constexpr CHAR8 responsePrefix[] = u8"[SER05] ECHO:";
		CHAR8 response[sizeof(responsePrefix) + sizeof(receivedPayload)]{};
		for (UINTN index = 0; index < sizeof(responsePrefix) - 1; ++index)
			response[index] = responsePrefix[index];
		for (UINTN index = 0; index < sizeof(receivedPayload); ++index)
			response[sizeof(responsePrefix) - 1 + index] = static_cast<CHAR8>(receivedPayload[index]);
		BOOLEAN responseWritten = console.Write(response) == Console::Status::Success;
		responseWritten = console.Write(u8"\r\n") == Console::Status::Success && responseWritten;
		KTest::WriteResult(console, u8"QemuRunner serial stdio host input echo",
			responseWritten ? u8"PASS" : u8"FAIL");
		return responseWritten;
	}

	Kernel::System::KernelSerialStatus DrainPendingSerialInput(UINT8* pendingBytes,
		UINT8* pendingErrors, UINTN pendingCapacity, UINTN& pendingCount,
		UINT8& receivedByte, UINT8& receiveErrors)
	{
		using Kernel::System::KernelSerial;
		using Kernel::System::KernelSerialStatus;
		for (;;)
		{
			UINT8 byte = 0;
			UINTN bytesRead = 0;
			const auto status = KernelSerial::Read(&byte, 1, &bytesRead);
			if (status == KernelSerialStatus::ReceiveBufferEmpty)
			{
				receivedByte = byte;
				receiveErrors = 0;
				return status;
			}
			if (status != KernelSerialStatus::Success || bytesRead != 1)
				return status;
			if (pendingCount == pendingCapacity)
				return KernelSerialStatus::ReceiveOverrun;
			pendingBytes[pendingCount] = byte;
			pendingErrors[pendingCount] = 0;
			++pendingCount;
		}
	}

	BOOLEAN RunSerialReceiveBufferDiagnostics(Console& console, const CHAR8* unavailableResult)
	{
		using Kernel::System::KernelSerial;
		using Kernel::System::KernelSerialReceiveError;
		using Kernel::System::KernelSerialStatus;

		static UINT8 input[Kernel::System::KernelSerialReceiveBufferCapacity]{};
		static UINT8 output[Kernel::System::KernelSerialReceiveBufferCapacity]{};
		constexpr UINTN wrappedPrefixLength = Kernel::System::KernelSerialReceiveBufferCapacity - 6;

		if (!KernelSerial::IsInitialized())
		{
			KTest::WriteResult(console,
				u8"serial receive ring ordering, wraparound, overflow and statistics", unavailableResult);
			return TRUE;
		}

		const auto initialFlushStatus = KernelSerial::FlushReceiveBuffer();
		UINTN capacity = 0;
		const auto capacityStatus = KernelSerial::GetReceiveBufferCapacity(&capacity);
		Kernel::System::KernelSerialStatistics statisticsBefore{};
		const auto statisticsBeforeStatus = KernelSerial::GetStatistics(&statisticsBefore);
		if (initialFlushStatus != KernelSerialStatus::Success ||
			capacityStatus != KernelSerialStatus::Success ||
			statisticsBeforeStatus != KernelSerialStatus::Success ||
			capacity != Kernel::System::KernelSerialReceiveBufferCapacity)
		{
			KTest::WriteResult(console,
				u8"serial receive ring ordering, wraparound, overflow and statistics", u8"FAIL");
			return FALSE;
		}

		UINTN availableBytes = 1;
		UINTN bytesQueued = 0;
		UINTN bytesRead = 0;
		const auto emptyReadStatus = KernelSerial::Read(output, 1, &bytesRead);
		const BOOLEAN emptyReadCorrect = emptyReadStatus == KernelSerialStatus::ReceiveBufferEmpty && bytesRead == 0;
		const auto emptyAvailableStatus = KernelSerial::GetAvailableBytes(&availableBytes);
		UINTN zeroLengthQueued = 1;
		const auto zeroLengthEnqueueStatus = KernelSerial::EnqueueReceivedBytes(nullptr, 0, &zeroLengthQueued);
		UINTN invalidEnqueueCount = 1;
		const auto invalidEnqueueStatus = KernelSerial::EnqueueReceivedBytes(nullptr, 1, &invalidEnqueueCount);
		const auto invalidCapacityStatus = KernelSerial::GetReceiveBufferCapacity(nullptr);
		const UINT8 firstByte = 0x31;
		const UINT8 secondByte = 0x42;
		const UINT8 thirdByte = 0x53;
		const auto firstEnqueueStatus = KernelSerial::EnqueueReceivedByte(firstByte);
		const auto secondEnqueueStatus = KernelSerial::EnqueueReceivedByte(secondByte);
		const auto thirdEnqueueStatus = KernelSerial::EnqueueReceivedByte(thirdByte);
		const auto partialReadStatus = KernelSerial::Read(output, 2, &bytesRead);
		const BOOLEAN partialReadCorrect = partialReadStatus == KernelSerialStatus::Success && bytesRead == 2 &&
			output[0] == firstByte && output[1] == secondByte;
		const auto remainingReadStatus = KernelSerial::Read(output, 1, &bytesRead);
		const BOOLEAN remainingReadCorrect = remainingReadStatus == KernelSerialStatus::Success &&
			bytesRead == 1 && output[0] == thirdByte;

		for (UINTN index = 0; index < capacity; ++index)
			input[index] = static_cast<UINT8>(index & 0xFFu);
		const auto fillStatus = KernelSerial::EnqueueReceivedBytes(input, capacity, &bytesQueued);
		const BOOLEAN filled = fillStatus == KernelSerialStatus::Success && bytesQueued == capacity;
		UINTN availableAfterFill = 0;
		const auto availableAfterFillStatus = KernelSerial::GetAvailableBytes(&availableAfterFill);
		const auto prefixReadStatus = KernelSerial::Read(output, wrappedPrefixLength, &bytesRead);
		const UINTN prefixBytesRead = bytesRead;
		UINTN availableAfterPrefix = 0;
		const auto availableAfterPrefixStatus = KernelSerial::GetAvailableBytes(&availableAfterPrefix);
		BOOLEAN prefixMatches = prefixReadStatus == KernelSerialStatus::Success &&
			bytesRead == wrappedPrefixLength;
		for (UINTN index = 0; prefixMatches && index < wrappedPrefixLength; ++index)
			prefixMatches = output[index] == static_cast<UINT8>(index & 0xFFu);

		const auto wrappedEnqueueStatus = KernelSerial::EnqueueReceivedBytes(
			input, capacity, &bytesQueued);
		const BOOLEAN wrappedEnqueueCorrect = wrappedEnqueueStatus == KernelSerialStatus::ReceiveOverrun &&
			bytesQueued == capacity - 6;
		constexpr UINTN repeatedOverflowAttempts = 3;
		BOOLEAN repeatedOverflowsCorrect = TRUE;
		for (UINTN attempt = 0; attempt < repeatedOverflowAttempts; ++attempt)
		{
			const KernelSerialStatus overflowStatus = KernelSerial::EnqueueReceivedByte(
				static_cast<UINT8>(0xD0u + attempt));
			repeatedOverflowsCorrect = repeatedOverflowsCorrect &&
				overflowStatus == KernelSerialStatus::ReceiveOverrun;
		}
		const auto wrappedReadStatus = KernelSerial::Read(output, capacity, &bytesRead);
		const UINTN wrappedBytesRead = bytesRead;
		BOOLEAN wrappedReadCorrect = wrappedReadStatus == KernelSerialStatus::Success && wrappedBytesRead == capacity;
		for (UINTN index = 0; wrappedReadCorrect && index < 6; ++index)
			wrappedReadCorrect = output[index] == static_cast<UINT8>((wrappedPrefixLength + index) & 0xFFu);
		for (UINTN index = 6; wrappedReadCorrect && index < capacity; ++index)
			wrappedReadCorrect = output[index] == input[index - 6];

		const UINT8 errorFlags = static_cast<UINT8>(KernelSerialReceiveError::Overrun) |
			static_cast<UINT8>(KernelSerialReceiveError::Parity);
		const auto errorEnqueueStatus = KernelSerial::EnqueueReceivedByte(0x5A, errorFlags);
		const auto errorReadStatus = KernelSerial::Read(output, 1, &bytesRead);
		const BOOLEAN errorByteCorrect = errorEnqueueStatus == KernelSerialStatus::Success &&
			errorReadStatus == KernelSerialStatus::Success && bytesRead == 1 && output[0] == 0x5A;
		const auto flushEnqueueStatus = KernelSerial::EnqueueReceivedByte(0x6B);
		const auto flushStatus = KernelSerial::FlushReceiveBuffer();
		const auto finalAvailableStatus = KernelSerial::GetAvailableBytes(&availableBytes);
		Kernel::System::KernelSerialStatistics statisticsAfter{};
		const auto statisticsAfterStatus = KernelSerial::GetStatistics(&statisticsAfter);
		Kernel::System::KernelSerialCapabilities capabilities{};
		const auto capabilitiesStatus = KernelSerial::GetCapabilities(&capabilities);
		const auto interruptEnableStatus = KernelSerial::EnableReceiveInterrupts();
		const BOOLEAN serviceStatusClassificationCorrect =
			Kernel::System::IsKernelSerialReceiveServiceStatusRecoverable(KernelSerialStatus::Success) &&
			Kernel::System::IsKernelSerialReceiveServiceStatusRecoverable(KernelSerialStatus::ReceiveBufferEmpty) &&
			Kernel::System::IsKernelSerialReceiveServiceStatusRecoverable(KernelSerialStatus::ReceiveError) &&
			Kernel::System::IsKernelSerialReceiveServiceStatusRecoverable(KernelSerialStatus::ReceiveOverrun) &&
			Kernel::System::IsKernelSerialReceiveServiceStatusRecoverable(KernelSerialStatus::ReceivePollingPaused) &&
			!Kernel::System::IsKernelSerialReceiveServiceStatusRecoverable(KernelSerialStatus::DeviceError) &&
			!Kernel::System::IsKernelSerialReceiveServiceStatusRecoverable(KernelSerialStatus::ReceiveUnavailable) &&
			!Kernel::System::IsKernelSerialReceiveServiceStatusRecoverable(KernelSerialStatus::UnsupportedDevice);

		const BOOLEAN statisticsCorrect = statisticsAfterStatus == KernelSerialStatus::Success &&
			statisticsAfter.BytesReceived - statisticsBefore.BytesReceived ==
			static_cast<UINT64>(3 + capacity + capacity + repeatedOverflowAttempts + 2) &&
			statisticsAfter.DroppedBytes - statisticsBefore.DroppedBytes == 6 + repeatedOverflowAttempts &&
			statisticsAfter.SoftwareBufferOverruns - statisticsBefore.SoftwareBufferOverruns ==
			1 + repeatedOverflowAttempts &&
			statisticsAfter.HardwareOverruns - statisticsBefore.HardwareOverruns == 1 &&
			statisticsAfter.ParityErrors - statisticsBefore.ParityErrors == 1 &&
			statisticsAfter.ReceiveBufferHighWaterMark == capacity;
		const BOOLEAN passed = emptyReadCorrect &&
			emptyAvailableStatus == KernelSerialStatus::Success && availableBytes == 0 &&
			zeroLengthEnqueueStatus == KernelSerialStatus::Success && zeroLengthQueued == 0 &&
			invalidEnqueueStatus == KernelSerialStatus::InvalidParameters && invalidEnqueueCount == 0 &&
			invalidCapacityStatus == KernelSerialStatus::InvalidParameters &&
			firstEnqueueStatus == KernelSerialStatus::Success &&
			secondEnqueueStatus == KernelSerialStatus::Success &&
			thirdEnqueueStatus == KernelSerialStatus::Success && partialReadCorrect && remainingReadCorrect &&
			filled && availableAfterFillStatus == KernelSerialStatus::Success &&
			availableAfterFill == capacity && prefixMatches &&
			availableAfterPrefixStatus == KernelSerialStatus::Success && availableAfterPrefix == 6 &&
			wrappedEnqueueCorrect && repeatedOverflowsCorrect && wrappedReadCorrect && errorByteCorrect &&
			flushEnqueueStatus == KernelSerialStatus::Success && flushStatus == KernelSerialStatus::Success &&
			finalAvailableStatus == KernelSerialStatus::Success && availableBytes == 0 && statisticsCorrect &&
			serviceStatusClassificationCorrect &&
			capabilitiesStatus == KernelSerialStatus::Success && !capabilities.ReceiveInterruptEnabled &&
			interruptEnableStatus == KernelSerialStatus::InterruptUnavailable;
		if (!passed)
		{
			UINT64 failureMask = 0;
			failureMask |= emptyReadCorrect ? 0 : 1ull << 0;
			failureMask |= emptyAvailableStatus == KernelSerialStatus::Success && availableBytes == 0 ? 0 : 1ull << 1;
			failureMask |= zeroLengthEnqueueStatus == KernelSerialStatus::Success && zeroLengthQueued == 0 ? 0 : 1ull << 2;
			failureMask |= invalidEnqueueStatus == KernelSerialStatus::InvalidParameters && invalidEnqueueCount == 0 &&
				invalidCapacityStatus == KernelSerialStatus::InvalidParameters ? 0 : 1ull << 3;
			failureMask |= firstEnqueueStatus == KernelSerialStatus::Success &&
				secondEnqueueStatus == KernelSerialStatus::Success && thirdEnqueueStatus == KernelSerialStatus::Success &&
				partialReadCorrect && remainingReadCorrect ? 0 : 1ull << 4;
			failureMask |= filled && availableAfterFillStatus == KernelSerialStatus::Success &&
				availableAfterFill == capacity && prefixMatches &&
				availableAfterPrefixStatus == KernelSerialStatus::Success &&
				availableAfterPrefix == 6 ? 0 : 1ull << 5;
			failureMask |= wrappedEnqueueCorrect && repeatedOverflowsCorrect && wrappedReadCorrect ? 0 : 1ull << 6;
			failureMask |= errorByteCorrect ? 0 : 1ull << 7;
			failureMask |= flushEnqueueStatus == KernelSerialStatus::Success &&
				flushStatus == KernelSerialStatus::Success && finalAvailableStatus == KernelSerialStatus::Success &&
				availableBytes == 0 ? 0 : 1ull << 8;
			failureMask |= statisticsCorrect ? 0 : 1ull << 9;
			failureMask |= capabilitiesStatus == KernelSerialStatus::Success &&
				!capabilities.ReceiveInterruptEnabled &&
				interruptEnableStatus == KernelSerialStatus::InterruptUnavailable ? 0 : 1ull << 10;
			failureMask |= serviceStatusClassificationCorrect ? 0 : 1ull << 11;
			KTest::WriteDiagnosticText(console, u8"serial receive ring failure mask:");
			KTest::WriteDiagnosticHex64(console, failureMask);
			KTest::WriteDiagnosticText(console, u8"serial receive ring wrap status/queued/read/count:");
			KTest::WriteDiagnosticHex64(console, static_cast<UINT64>(wrappedEnqueueStatus));
			KTest::WriteDiagnosticHex64(console, bytesQueued);
			KTest::WriteDiagnosticHex64(console, static_cast<UINT64>(wrappedReadStatus));
			KTest::WriteDiagnosticHex64(console, wrappedBytesRead);
			KTest::WriteDiagnosticText(console, u8"serial receive ring capacity/fill/prefix/remaining:");
			KTest::WriteDiagnosticHex64(console, capacity);
			KTest::WriteDiagnosticHex64(console, availableAfterFill);
			KTest::WriteDiagnosticHex64(console, prefixBytesRead);
			KTest::WriteDiagnosticHex64(console, availableAfterPrefix);
		}
		if (statisticsBeforeStatus == KernelSerialStatus::Success &&
			statisticsAfterStatus == KernelSerialStatus::Success)
		{
			KTest::WriteDiagnosticText(console, u8"serial receive ring byte-count/dropped/overruns/high-water deltas:");
			KTest::WriteDiagnosticHex64(console,
				statisticsAfter.BytesReceived - statisticsBefore.BytesReceived);
			KTest::WriteDiagnosticHex64(console, statisticsAfter.DroppedBytes - statisticsBefore.DroppedBytes);
			KTest::WriteDiagnosticHex64(console,
				statisticsAfter.SoftwareBufferOverruns - statisticsBefore.SoftwareBufferOverruns);
			KTest::WriteDiagnosticHex64(console, statisticsAfter.ReceiveBufferHighWaterMark);
			KTest::WriteDiagnosticText(console, u8"\r\n");
		}
		KTest::WriteResult(console,
			u8"serial receive ring ordering, wraparound, overflow and statistics",
			passed ? u8"PASS" : u8"FAIL");
		return passed;
	}

	struct BlockingReadDiagnosticState
	{
		UINT8 Buffer[4]{};
		UINTN Capacity = 1;
		UINTN BytesRead = 0;
		UINT64 TimeoutMilliseconds = 0;
		Kernel::System::KernelSerialStatus ReadStatus = Kernel::System::KernelSerialStatus::DeviceError;
		Kernel::System::Processes::ThreadManagerStatus ArmStatus =
			Kernel::System::Processes::ThreadManagerStatus::InvalidState;
		BOOLEAN FailClockRead = FALSE;
		BOOLEAN FailTimerRead = FALSE;
	};

	void BlockingReadDiagnosticEntry(VOID_PTR argument)
	{
		auto* state = static_cast<BlockingReadDiagnosticState*>(argument);
		if (state == nullptr)
			return;
		if (state->FailClockRead)
			state->ArmStatus = Kernel::System::Processes::ThreadManager::FailNextWakeDeadlineClockReadForTesting();
		else if (state->FailTimerRead)
			state->ArmStatus = Kernel::System::Processes::ThreadManager::FailNextWakeDeadlineTimerReadForTesting();
		state->ReadStatus = Kernel::System::KernelSerial::ReadWithTimeout(
			state->Buffer, state->Capacity, &state->BytesRead, state->TimeoutMilliseconds);
	}

	BOOLEAN RunBlockingReadWorker(BlockingReadDiagnosticState& state)
	{
		using namespace Kernel::System::Processes;
		KernelThreadId threadId = 0;
		const ThreadManagerStatus createStatus = ThreadManager::CreateKernelThread(
			&BlockingReadDiagnosticEntry, &state, &threadId);
		if (createStatus != ThreadManagerStatus::Success)
			return FALSE;
		const ThreadManagerStatus runStatus = ThreadManager::Run();
		KernelThreadInformation information{};
		const ThreadManagerStatus informationStatus = ThreadManager::GetInformation(threadId, &information);
		const ThreadManagerStatus releaseStatus = informationStatus == ThreadManagerStatus::Success &&
			information.State == KernelThreadState::Terminated
			? ThreadManager::Release(threadId) : ThreadManagerStatus::InvalidState;
		return runStatus == ThreadManagerStatus::Success &&
			informationStatus == ThreadManagerStatus::Success &&
			information.State == KernelThreadState::Terminated &&
			releaseStatus == ThreadManagerStatus::Success;
	}

	struct RepeatedBlockingReadDiagnosticState
	{
		Kernel::System::Processes::KernelEvent FirstReadCompleted{};
		UINT8 FirstByte = 0;
		UINT8 SecondByte = 0;
		UINTN FirstBytesRead = 0;
		UINTN SecondBytesRead = 0;
		Kernel::System::KernelSerialStatus FirstReadStatus = Kernel::System::KernelSerialStatus::DeviceError;
		Kernel::System::KernelSerialStatus SecondReadStatus = Kernel::System::KernelSerialStatus::DeviceError;
		Kernel::System::KernelSerialStatus FirstEnqueueStatus = Kernel::System::KernelSerialStatus::DeviceError;
		Kernel::System::KernelSerialStatus SecondEnqueueStatus = Kernel::System::KernelSerialStatus::DeviceError;
		Kernel::System::Processes::ThreadManagerStatus CompletionSignalStatus =
			Kernel::System::Processes::ThreadManagerStatus::InvalidState;
		Kernel::System::Processes::ThreadManagerStatus ProducerWaitStatus =
			Kernel::System::Processes::ThreadManagerStatus::InvalidState;
	};

	struct ConcurrentBlockingReadDiagnosticState
	{
		UINT8 FirstByte = 0;
		UINT8 SecondByte = 0;
		UINTN FirstBytesRead = 0;
		UINTN SecondBytesRead = 0;
		Kernel::System::KernelSerialStatus FirstReadStatus = Kernel::System::KernelSerialStatus::DeviceError;
		Kernel::System::KernelSerialStatus SecondReadStatus = Kernel::System::KernelSerialStatus::DeviceError;
		Kernel::System::KernelSerialStatus EnqueueStatus = Kernel::System::KernelSerialStatus::DeviceError;
	};

	struct ConcurrentBlockingReadArgument
	{
		ConcurrentBlockingReadDiagnosticState* State = nullptr;
		BOOLEAN FirstReader = FALSE;
	};

	void RepeatedBlockingReadEntry(VOID_PTR argument)
	{
		auto* state = static_cast<RepeatedBlockingReadDiagnosticState*>(argument);
		if (state == nullptr)
			return;
		state->FirstReadStatus = Kernel::System::KernelSerial::ReadWithTimeout(
			&state->FirstByte, 1, &state->FirstBytesRead, 500);
		state->CompletionSignalStatus = Kernel::System::Processes::ThreadManager::SignalEvent(
			state->FirstReadCompleted);
		state->SecondReadStatus = Kernel::System::KernelSerial::ReadWithTimeout(
			&state->SecondByte, 1, &state->SecondBytesRead, 500);
	}

	void RepeatedBlockingReadProducerEntry(VOID_PTR argument)
	{
		auto* state = static_cast<RepeatedBlockingReadDiagnosticState*>(argument);
		if (state == nullptr)
			return;
		state->FirstEnqueueStatus = Kernel::System::KernelSerial::EnqueueReceivedByte(0x31);
		state->ProducerWaitStatus = Kernel::System::Processes::ThreadManager::WaitForEventFor(
			state->FirstReadCompleted, 500);
		state->SecondEnqueueStatus = Kernel::System::KernelSerial::EnqueueReceivedByte(0x32);
	}

	void ConcurrentBlockingReadEntry(VOID_PTR argument)
	{
		auto* reader = static_cast<ConcurrentBlockingReadArgument*>(argument);
		if (reader == nullptr || reader->State == nullptr)
			return;
		auto& state = *reader->State;
		UINT8* byte = reader->FirstReader ? &state.FirstByte : &state.SecondByte;
		UINTN* bytesRead = reader->FirstReader ? &state.FirstBytesRead : &state.SecondBytesRead;
		Kernel::System::KernelSerialStatus* readStatus = reader->FirstReader
			? &state.FirstReadStatus : &state.SecondReadStatus;
		*readStatus = Kernel::System::KernelSerial::ReadWithTimeout(byte, 1, bytesRead, 500);
	}

	void ConcurrentBlockingReadProducerEntry(VOID_PTR argument)
	{
		auto* state = static_cast<ConcurrentBlockingReadDiagnosticState*>(argument);
		if (state != nullptr)
			state->EnqueueStatus = Kernel::System::KernelSerial::EnqueueReceivedByte(0x41);
	}

	struct BlockingReadBoundaryState
	{
		Kernel::System::KernelSerialStatus EnqueueStatus = Kernel::System::KernelSerialStatus::DeviceError;
		UINT8 Value = 0x71;
	};

	void EnqueueAtBlockingReadBoundary(VOID_PTR argument)
	{
		auto* state = static_cast<BlockingReadBoundaryState*>(argument);
		if (state != nullptr)
			state->EnqueueStatus = Kernel::System::KernelSerial::EnqueueReceivedByte(state->Value);
	}

	BOOLEAN RunSerialBlockingReadDiagnostics(Console& console, const CHAR8* unavailableResult)
	{
		using Kernel::System::KernelSerial;
		using Kernel::System::KernelSerialStatus;
		using Kernel::System::Processes::KernelThreadId;
		using Kernel::System::Processes::KernelThreadInformation;
		using Kernel::System::Processes::KernelThreadState;
		using Kernel::System::Processes::ThreadManager;
		using Kernel::System::Processes::ThreadManagerStatus;
		if (!KernelSerial::IsReceiveServiceEnabled())
		{
			KTest::WriteResult(console, u8"serial blocking receive timeout and wake protocol", unavailableResult);
			return TRUE;
		}

		const KernelSerialStatus initialFlushStatus = KernelSerial::FlushReceiveBuffer();
		UINT8 zeroTimeoutByte = 0;
		UINTN zeroTimeoutBytesRead = 1;
		const KernelSerialStatus zeroTimeoutStatus = KernelSerial::ReadWithTimeout(
			&zeroTimeoutByte, 1, &zeroTimeoutBytesRead, 0);
		const BOOLEAN zeroTimeoutPassed = initialFlushStatus == KernelSerialStatus::Success &&
			zeroTimeoutStatus == KernelSerialStatus::ReceiveBufferEmpty &&
			zeroTimeoutBytesRead == 0;
		KTest::WriteResult(console, u8"serial blocking read preserves zero-timeout polling",
			zeroTimeoutPassed ? u8"PASS" : u8"FAIL");

		BlockingReadDiagnosticState timeoutState{};
		timeoutState.TimeoutMilliseconds = 5;
		Kernel::System::KernelSerialStatistics timeoutStatisticsBefore{};
		const KernelSerialStatus timeoutStatisticsBeforeStatus = KernelSerial::GetStatistics(
			&timeoutStatisticsBefore);
		const BOOLEAN timeoutWorkerCompleted = RunBlockingReadWorker(timeoutState);
		Kernel::System::KernelSerialStatistics timeoutStatisticsAfter{};
		const KernelSerialStatus timeoutStatisticsAfterStatus = KernelSerial::GetStatistics(
			&timeoutStatisticsAfter);
		const UINT64 maximumTimeoutCount = ~static_cast<UINT64>(0);
		const UINT64 expectedTimeoutCount = timeoutStatisticsBefore.ReceiveTimeoutCount == maximumTimeoutCount
			? maximumTimeoutCount : timeoutStatisticsBefore.ReceiveTimeoutCount + 1;
		const BOOLEAN timeoutPassed = timeoutWorkerCompleted &&
			timeoutState.ReadStatus == KernelSerialStatus::ReceiveTimeout && timeoutState.BytesRead == 0 &&
			timeoutStatisticsBeforeStatus == KernelSerialStatus::Success &&
			timeoutStatisticsAfterStatus == KernelSerialStatus::Success &&
			timeoutStatisticsAfter.ReceiveTimeoutCount == expectedTimeoutCount;
		KTest::WriteResult(console, u8"serial blocking read returns timeout without data",
			timeoutPassed ? u8"PASS" : u8"FAIL");

		BlockingReadDiagnosticState clockFailureState{};
		clockFailureState.TimeoutMilliseconds = 100;
		clockFailureState.FailClockRead = TRUE;
		const BOOLEAN clockFailureWorkerCompleted = RunBlockingReadWorker(clockFailureState);
		const BOOLEAN clockFailurePassed = clockFailureWorkerCompleted &&
			clockFailureState.ArmStatus == ThreadManagerStatus::Success &&
			clockFailureState.ReadStatus == KernelSerialStatus::ClockUnavailable;
		BlockingReadDiagnosticState timerFailureState{};
		timerFailureState.TimeoutMilliseconds = 100;
		timerFailureState.FailTimerRead = TRUE;
		const BOOLEAN timerFailureWorkerCompleted = RunBlockingReadWorker(timerFailureState);
		const BOOLEAN timerFailurePassed = timerFailureWorkerCompleted &&
			timerFailureState.ArmStatus == ThreadManagerStatus::Success &&
			timerFailureState.ReadStatus == KernelSerialStatus::TimerUnavailable;
		KTest::WriteResult(console, u8"serial blocking read reports clock and timer failures",
			clockFailurePassed && timerFailurePassed ? u8"PASS" : u8"FAIL");

		UINT8 invalidContextByte = 0;
		UINTN invalidContextBytesRead = 0;
		const KernelSerialStatus invalidContextStatus = KernelSerial::ReadWithTimeout(
			&invalidContextByte, 1, &invalidContextBytesRead, 100);
		KTest::WriteResult(console, u8"serial blocking read rejects unscheduled execution context",
			invalidContextStatus == KernelSerialStatus::InvalidExecutionContext
				? u8"PASS" : u8"FAIL");

		BlockingReadBoundaryState boundaryState{};
		BlockingReadDiagnosticState boundaryReadState{};
		boundaryReadState.Capacity = sizeof(boundaryReadState.Buffer);
		boundaryReadState.TimeoutMilliseconds = 500;
		KernelThreadId boundaryThreadId = 0;
		const ThreadManagerStatus boundaryHookStatus = ThreadManager::SetTimedWaitContextSwitchHookForTesting(
			&EnqueueAtBlockingReadBoundary, &boundaryState);
		const ThreadManagerStatus boundaryCreateStatus = boundaryHookStatus == ThreadManagerStatus::Success
			? ThreadManager::CreateKernelThread(&BlockingReadDiagnosticEntry, &boundaryReadState, &boundaryThreadId)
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
			boundaryState.EnqueueStatus == KernelSerialStatus::Success &&
			boundaryReadState.ReadStatus == KernelSerialStatus::Success && boundaryReadState.BytesRead == 1 &&
			boundaryReadState.Buffer[0] == boundaryState.Value &&
			boundaryReleaseStatus == ThreadManagerStatus::Success;
		KTest::WriteResult(console, u8"serial blocking read returns partial data without a lost wake",
			boundaryPassed ? u8"PASS" : u8"FAIL");

		const KernelSerialStatus repeatedReadFlushStatus = KernelSerial::FlushReceiveBuffer();
		RepeatedBlockingReadDiagnosticState repeatedState{};
		KernelThreadId readerThreadId = 0;
		KernelThreadId producerThreadId = 0;
		const ThreadManagerStatus readerCreateStatus = ThreadManager::CreateKernelThread(
			&RepeatedBlockingReadEntry, &repeatedState, &readerThreadId);
		const ThreadManagerStatus producerCreateStatus = readerCreateStatus == ThreadManagerStatus::Success
			? ThreadManager::CreateKernelThread(&RepeatedBlockingReadProducerEntry, &repeatedState, &producerThreadId)
			: readerCreateStatus;
		const ThreadManagerStatus repeatedRunStatus = producerCreateStatus == ThreadManagerStatus::Success
			? ThreadManager::Run() : producerCreateStatus;
		KernelThreadInformation readerInformation{}, producerInformation{};
		const ThreadManagerStatus readerInformationStatus = readerThreadId != 0
			? ThreadManager::GetInformation(readerThreadId, &readerInformation) : readerCreateStatus;
		const ThreadManagerStatus producerInformationStatus = producerThreadId != 0
			? ThreadManager::GetInformation(producerThreadId, &producerInformation) : producerCreateStatus;
		const ThreadManagerStatus readerReleaseStatus = readerInformationStatus == ThreadManagerStatus::Success &&
			readerInformation.State == KernelThreadState::Terminated
			? ThreadManager::Release(readerThreadId) : ThreadManagerStatus::InvalidState;
		const ThreadManagerStatus producerReleaseStatus = producerInformationStatus == ThreadManagerStatus::Success &&
			producerInformation.State == KernelThreadState::Terminated
			? ThreadManager::Release(producerThreadId) : ThreadManagerStatus::InvalidState;
		const BOOLEAN repeatedPassed = repeatedReadFlushStatus == KernelSerialStatus::Success &&
			readerCreateStatus == ThreadManagerStatus::Success &&
			producerCreateStatus == ThreadManagerStatus::Success && repeatedRunStatus == ThreadManagerStatus::Success &&
			repeatedState.FirstReadStatus == KernelSerialStatus::Success && repeatedState.FirstBytesRead == 1 &&
			repeatedState.FirstByte == 0x31 && repeatedState.CompletionSignalStatus == ThreadManagerStatus::Success &&
			repeatedState.ProducerWaitStatus == ThreadManagerStatus::Success &&
			repeatedState.FirstEnqueueStatus == KernelSerialStatus::Success &&
			repeatedState.SecondEnqueueStatus == KernelSerialStatus::Success &&
			repeatedState.SecondReadStatus == KernelSerialStatus::Success && repeatedState.SecondBytesRead == 1 &&
			repeatedState.SecondByte == 0x32 && readerReleaseStatus == ThreadManagerStatus::Success &&
			producerReleaseStatus == ThreadManagerStatus::Success;
		const KernelSerialStatus cleanupFlushStatus = KernelSerial::FlushReceiveBuffer();

		const KernelSerialStatus concurrentFlushStatus = KernelSerial::FlushReceiveBuffer();
		ConcurrentBlockingReadDiagnosticState concurrentState{};
		ConcurrentBlockingReadArgument firstReader{ &concurrentState, TRUE };
		ConcurrentBlockingReadArgument secondReader{ &concurrentState, FALSE };
		KernelThreadId firstReaderThreadId = 0;
		KernelThreadId secondReaderThreadId = 0;
		KernelThreadId concurrentProducerThreadId = 0;
		const ThreadManagerStatus firstReaderCreateStatus = ThreadManager::CreateKernelThread(
			&ConcurrentBlockingReadEntry, &firstReader, &firstReaderThreadId);
		const ThreadManagerStatus secondReaderCreateStatus = firstReaderCreateStatus == ThreadManagerStatus::Success
			? ThreadManager::CreateKernelThread(&ConcurrentBlockingReadEntry, &secondReader, &secondReaderThreadId)
			: firstReaderCreateStatus;
		const ThreadManagerStatus concurrentProducerCreateStatus = secondReaderCreateStatus ==
			ThreadManagerStatus::Success
			? ThreadManager::CreateKernelThread(&ConcurrentBlockingReadProducerEntry, &concurrentState,
				&concurrentProducerThreadId)
			: secondReaderCreateStatus;
		const BOOLEAN concurrentThreadsCreated = firstReaderThreadId != 0 || secondReaderThreadId != 0 ||
			concurrentProducerThreadId != 0;
		const ThreadManagerStatus concurrentRunStatus = concurrentThreadsCreated
			? ThreadManager::Run() : concurrentProducerCreateStatus;
		KernelThreadInformation firstReaderInformation{}, secondReaderInformation{}, concurrentProducerInformation{};
		const ThreadManagerStatus firstReaderInformationStatus = firstReaderThreadId != 0
			? ThreadManager::GetInformation(firstReaderThreadId, &firstReaderInformation) : firstReaderCreateStatus;
		const ThreadManagerStatus secondReaderInformationStatus = secondReaderThreadId != 0
			? ThreadManager::GetInformation(secondReaderThreadId, &secondReaderInformation) : secondReaderCreateStatus;
		const ThreadManagerStatus concurrentProducerInformationStatus = concurrentProducerThreadId != 0
			? ThreadManager::GetInformation(concurrentProducerThreadId, &concurrentProducerInformation)
			: concurrentProducerCreateStatus;
		const ThreadManagerStatus firstReaderReleaseStatus = firstReaderInformationStatus ==
			ThreadManagerStatus::Success && firstReaderInformation.State == KernelThreadState::Terminated
			? ThreadManager::Release(firstReaderThreadId) : ThreadManagerStatus::InvalidState;
		const ThreadManagerStatus secondReaderReleaseStatus = secondReaderInformationStatus ==
			ThreadManagerStatus::Success && secondReaderInformation.State == KernelThreadState::Terminated
			? ThreadManager::Release(secondReaderThreadId) : ThreadManagerStatus::InvalidState;
		const ThreadManagerStatus concurrentProducerReleaseStatus = concurrentProducerInformationStatus ==
			ThreadManagerStatus::Success && concurrentProducerInformation.State == KernelThreadState::Terminated
			? ThreadManager::Release(concurrentProducerThreadId) : ThreadManagerStatus::InvalidState;
		const BOOLEAN firstReaderReceivedByte = concurrentState.FirstReadStatus == KernelSerialStatus::Success &&
			concurrentState.FirstBytesRead == 1 && concurrentState.FirstByte == 0x41;
		const BOOLEAN secondReaderReceivedByte = concurrentState.SecondReadStatus == KernelSerialStatus::Success &&
			concurrentState.SecondBytesRead == 1 && concurrentState.SecondByte == 0x41;
		const BOOLEAN firstReaderTimedOut = concurrentState.FirstReadStatus == KernelSerialStatus::ReceiveTimeout &&
			concurrentState.FirstBytesRead == 0;
		const BOOLEAN secondReaderTimedOut = concurrentState.SecondReadStatus == KernelSerialStatus::ReceiveTimeout &&
			concurrentState.SecondBytesRead == 0;
		const BOOLEAN exactlyOneReaderReceivedByte =
			(firstReaderReceivedByte && secondReaderTimedOut) ||
			(secondReaderReceivedByte && firstReaderTimedOut);
		const BOOLEAN concurrentReadersPassed = concurrentFlushStatus == KernelSerialStatus::Success &&
			concurrentProducerCreateStatus == ThreadManagerStatus::Success &&
			concurrentRunStatus == ThreadManagerStatus::Success &&
			concurrentState.EnqueueStatus == KernelSerialStatus::Success && exactlyOneReaderReceivedByte &&
			firstReaderInformationStatus == ThreadManagerStatus::Success &&
			secondReaderInformationStatus == ThreadManagerStatus::Success &&
			concurrentProducerInformationStatus == ThreadManagerStatus::Success &&
			firstReaderReleaseStatus == ThreadManagerStatus::Success &&
			secondReaderReleaseStatus == ThreadManagerStatus::Success &&
			concurrentProducerReleaseStatus == ThreadManagerStatus::Success;
		const KernelSerialStatus concurrentCleanupFlushStatus = KernelSerial::FlushReceiveBuffer();
		const BOOLEAN blockingReadWakeAndConcurrencyPassed = repeatedPassed && concurrentReadersPassed;
		KTest::WriteResult(console, u8"serial blocking read handles repeated wake and retry",
			blockingReadWakeAndConcurrencyPassed ? u8"PASS" : u8"FAIL");

		return zeroTimeoutPassed && timeoutPassed && clockFailurePassed && timerFailurePassed &&
			invalidContextStatus == KernelSerialStatus::InvalidExecutionContext && boundaryPassed &&
			blockingReadWakeAndConcurrencyPassed && cleanupFlushStatus == KernelSerialStatus::Success &&
			concurrentCleanupFlushStatus == KernelSerialStatus::Success;
	}
}

BOOLEAN RunSerialReceiveDiagnostics(Console& console,
	Kernel::System::KernelSerialStatus serialInitializationStatus)
{
	const BOOLEAN hardwareErrorDecodingPassed =
		Kernel::System::KernelSerial::VerifyHardwareErrorDecodingForTesting();
	BOOLEAN uartDiscoveryPassed = TRUE;
	#if defined(KERNEL_ARCH_X64)
	KTest::WriteResult(console, u8"x64 COM1 hardware error decoding",
		hardwareErrorDecodingPassed ? u8"PASS" : u8"FAIL");
	#elif defined(KERNEL_ARCH_ARM64)
	KTest::WriteResult(console, u8"ARM64 PL011 hardware error decoding",
		hardwareErrorDecodingPassed ? u8"PASS" : u8"FAIL");
	uartDiscoveryPassed = Kernel::System::KernelSerial::VerifyArm64UartDiscoveryForTesting();
	KTest::WriteResult(console, u8"ARM64 missing and malformed PL011 descriptions rejected",
		uartDiscoveryPassed ? u8"PASS" : u8"FAIL");
	#endif
	const BOOLEAN backendDiagnosticsPassed = hardwareErrorDecodingPassed && uartDiscoveryPassed;
	const CHAR8* unavailableResult = nullptr;
#if defined(KERNEL_ARCH_X64)
	unavailableResult = u8"SKIP (COM1 unavailable)";
#elif defined(KERNEL_ARCH_ARM64)
	unavailableResult = u8"SKIP (PL011 unavailable)";
#endif
	if (!Kernel::System::KernelSerial::IsInitialized() &&
		serialInitializationStatus == Kernel::System::KernelSerialStatus::UnsupportedDevice)
	{
		KTest::WriteResult(console,
			u8"serial polling receive capability, empty state, and input validation",
			unavailableResult);
		RunSerialReceiveBufferDiagnostics(console, unavailableResult);
		RunSerialBlockingReadDiagnostics(console, unavailableResult);
		return backendDiagnosticsPassed;
	}

	BOOLEAN receiveSupported = FALSE;
	const auto receiveSupportStatus = Kernel::System::KernelSerial::IsReceiveSupported(&receiveSupported);
	if (receiveSupportStatus == Kernel::System::KernelSerialStatus::UnsupportedDevice && !receiveSupported)
	{
		KTest::WriteResult(console,
			u8"serial polling receive capability, empty state, and input validation",
			unavailableResult);
		RunSerialReceiveBufferDiagnostics(console, unavailableResult);
		RunSerialBlockingReadDiagnostics(console, unavailableResult);
		return backendDiagnosticsPassed;
	}
	const auto receiveInitializeStatus = receiveSupportStatus ==
		Kernel::System::KernelSerialStatus::Success && receiveSupported
		? Kernel::System::KernelSerial::InitializeReceive() : receiveSupportStatus;
	const BOOLEAN receiveInitialized = receiveInitializeStatus ==
		Kernel::System::KernelSerialStatus::Success || receiveInitializeStatus ==
		Kernel::System::KernelSerialStatus::AlreadyInitialized;
	static UINT8 pendingInputBytes[Kernel::System::KernelSerialReceiveBufferCapacity]{};
	static UINT8 pendingInputErrors[Kernel::System::KernelSerialReceiveBufferCapacity]{};
	UINTN pendingInputCount = 0;
	const BOOLEAN serialInputTestPassed = receiveInitialized
		? RunSerialStdioHostInputDiagnostic(console, pendingInputBytes, pendingInputErrors,
			Kernel::System::KernelSerialReceiveBufferCapacity, pendingInputCount) : FALSE;
	UINT8 receivedByte = 0;
	UINT8 receiveErrors = 0;
	const auto emptyReadStatus = receiveInitialized
		? DrainPendingSerialInput(pendingInputBytes, pendingInputErrors,
			Kernel::System::KernelSerialReceiveBufferCapacity, pendingInputCount,
			receivedByte, receiveErrors) : receiveInitializeStatus;
	UINTN zeroLengthRead = 1;
	UINTN invalidRead = 0;
	const auto zeroLengthStatus = Kernel::System::KernelSerial::Read(nullptr, 0, &zeroLengthRead);
	const auto invalidReadStatus = Kernel::System::KernelSerial::Read(nullptr, 1, &invalidRead);
	const auto invalidByteStatus = Kernel::System::KernelSerial::TryReadByte(nullptr);
	Kernel::System::KernelSerialCapabilities receiveCapabilities{};
	const auto capabilityStatus = Kernel::System::KernelSerial::GetCapabilities(&receiveCapabilities);
	const BOOLEAN passed = receiveInitialized &&
		emptyReadStatus == Kernel::System::KernelSerialStatus::ReceiveBufferEmpty &&
		receivedByte == 0 && receiveErrors == 0 &&
		zeroLengthStatus == Kernel::System::KernelSerialStatus::Success && zeroLengthRead == 0 &&
		invalidReadStatus == Kernel::System::KernelSerialStatus::InvalidParameters &&
		invalidByteStatus == Kernel::System::KernelSerialStatus::InvalidParameters &&
		capabilityStatus == Kernel::System::KernelSerialStatus::Success &&
		receiveCapabilities.ReceiveSupported && receiveCapabilities.ReceiveEnabled &&
		receiveCapabilities.PollingSupported;
	if (!passed)
	{
		UINT64 failureMask = 0;
		failureMask |= receiveInitialized ? 0 : 1ull << 0;
		failureMask |= emptyReadStatus == Kernel::System::KernelSerialStatus::ReceiveBufferEmpty &&
			receivedByte == 0 && receiveErrors == 0 ? 0 : 1ull << 1;
		failureMask |= zeroLengthStatus == Kernel::System::KernelSerialStatus::Success &&
			zeroLengthRead == 0 ? 0 : 1ull << 2;
		failureMask |= invalidReadStatus == Kernel::System::KernelSerialStatus::InvalidParameters &&
			invalidByteStatus == Kernel::System::KernelSerialStatus::InvalidParameters ? 0 : 1ull << 3;
		failureMask |= capabilityStatus == Kernel::System::KernelSerialStatus::Success &&
			receiveCapabilities.ReceiveSupported && receiveCapabilities.ReceiveEnabled &&
			receiveCapabilities.PollingSupported ? 0 : 1ull << 4;
		KTest::WriteDiagnosticText(console, u8"serial receive capability failure mask:");
		KTest::WriteDiagnosticHex64(console, failureMask);
	}
	KTest::WriteResult(console, u8"serial polling receive capability, empty state, and input validation",
		passed ? u8"PASS" : u8"FAIL");
	const BOOLEAN bufferPassed = receiveInitialized
		? RunSerialReceiveBufferDiagnostics(console, unavailableResult) : FALSE;
	const BOOLEAN blockingReadPassed = receiveInitialized
		? RunSerialBlockingReadDiagnostics(console, unavailableResult) : FALSE;
	auto pendingInputStatus = Kernel::System::KernelSerialStatus::Success;
	for (UINTN index = 0; index < pendingInputCount; ++index)
	{
		pendingInputStatus = Kernel::System::KernelSerial::EnqueueReceivedByte(
			pendingInputBytes[index], pendingInputErrors[index]);
		if (pendingInputStatus != Kernel::System::KernelSerialStatus::Success)
			break;
	}
	return backendDiagnosticsPassed && passed && bufferPassed && blockingReadPassed && serialInputTestPassed &&
		pendingInputStatus == Kernel::System::KernelSerialStatus::Success;
}
}
#endif