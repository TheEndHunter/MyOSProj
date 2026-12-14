#include "SerialReceiveDiagnostics.h"

#if defined(_DEBUG) && (defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64))
#include <KTest/KTest.h>

namespace Kernel::System::Diagnostics
{
namespace
{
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

		const BOOLEAN statisticsCorrect = statisticsAfterStatus == KernelSerialStatus::Success &&
			statisticsAfter.BytesReceived - statisticsBefore.BytesReceived ==
			static_cast<UINT64>(3 + capacity + capacity + 2) &&
			statisticsAfter.DroppedBytes - statisticsBefore.DroppedBytes == 6 &&
			statisticsAfter.SoftwareBufferOverruns - statisticsBefore.SoftwareBufferOverruns == 1 &&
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
			wrappedEnqueueCorrect && wrappedReadCorrect && errorByteCorrect &&
			flushEnqueueStatus == KernelSerialStatus::Success && flushStatus == KernelSerialStatus::Success &&
			finalAvailableStatus == KernelSerialStatus::Success && availableBytes == 0 && statisticsCorrect &&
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
			failureMask |= wrappedEnqueueCorrect && wrappedReadCorrect ? 0 : 1ull << 6;
			failureMask |= errorByteCorrect ? 0 : 1ull << 7;
			failureMask |= flushEnqueueStatus == KernelSerialStatus::Success &&
				flushStatus == KernelSerialStatus::Success && finalAvailableStatus == KernelSerialStatus::Success &&
				availableBytes == 0 ? 0 : 1ull << 8;
			failureMask |= statisticsCorrect ? 0 : 1ull << 9;
			failureMask |= capabilitiesStatus == KernelSerialStatus::Success &&
				!capabilities.ReceiveInterruptEnabled &&
				interruptEnableStatus == KernelSerialStatus::InterruptUnavailable ? 0 : 1ull << 10;
			KTest::WriteDiagnosticText(console, u8"serial receive ring failure mask:");
			KTest::WriteDiagnosticHex64(console, failureMask);
			KTest::WriteDiagnosticText(console, u8"serial receive ring wrap status/queued/read/count:");
			KTest::WriteDiagnosticHex64(console, static_cast<UINT64>(wrappedEnqueueStatus));
			KTest::WriteDiagnosticHex64(console, bytesQueued);
			KTest::WriteDiagnosticHex64(console, static_cast<UINT64>(wrappedReadStatus));
			KTest::WriteDiagnosticHex64(console, wrappedBytesRead);
			KTest::WriteDiagnosticText(console, u8"serial receive ring byte-count/dropped/overruns/high-water deltas:");
			KTest::WriteDiagnosticHex64(console,
				statisticsAfter.BytesReceived - statisticsBefore.BytesReceived);
			KTest::WriteDiagnosticHex64(console, statisticsAfter.DroppedBytes - statisticsBefore.DroppedBytes);
			KTest::WriteDiagnosticHex64(console,
				statisticsAfter.SoftwareBufferOverruns - statisticsBefore.SoftwareBufferOverruns);
			KTest::WriteDiagnosticHex64(console, statisticsAfter.ReceiveBufferHighWaterMark);
			KTest::WriteDiagnosticText(console, u8"serial receive ring capacity/fill/prefix/remaining:");
			KTest::WriteDiagnosticHex64(console, capacity);
			KTest::WriteDiagnosticHex64(console, availableAfterFill);
			KTest::WriteDiagnosticHex64(console, prefixBytesRead);
			KTest::WriteDiagnosticHex64(console, availableAfterPrefix);
		}
		KTest::WriteResult(console,
			u8"serial receive ring ordering, wraparound, overflow and statistics",
			passed ? u8"PASS" : u8"FAIL");
		return passed;
	}
}

BOOLEAN RunSerialReceiveDiagnostics(Console& console,
	Kernel::System::KernelSerialStatus serialInitializationStatus)
{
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
		return TRUE;
	}

	BOOLEAN receiveSupported = FALSE;
	const auto receiveSupportStatus = Kernel::System::KernelSerial::IsReceiveSupported(&receiveSupported);
	if (receiveSupportStatus == Kernel::System::KernelSerialStatus::UnsupportedDevice && !receiveSupported)
	{
		KTest::WriteResult(console,
			u8"serial polling receive capability, empty state, and input validation",
			unavailableResult);
		RunSerialReceiveBufferDiagnostics(console, unavailableResult);
		return TRUE;
	}
	const auto receiveInitializeStatus = receiveSupportStatus ==
		Kernel::System::KernelSerialStatus::Success && receiveSupported
		? Kernel::System::KernelSerial::InitializeReceive() : receiveSupportStatus;
	UINT8 receivedByte = 0xA5;
	UINT8 receiveErrors = 0xFF;
	const auto emptyReadStatus = receiveInitializeStatus == Kernel::System::KernelSerialStatus::Success
		? Kernel::System::KernelSerial::TryReadByte(&receivedByte, &receiveErrors) : receiveInitializeStatus;
	UINTN zeroLengthRead = 1;
	UINTN invalidRead = 0;
	const auto zeroLengthStatus = Kernel::System::KernelSerial::Read(nullptr, 0, &zeroLengthRead);
	const auto invalidReadStatus = Kernel::System::KernelSerial::Read(nullptr, 1, &invalidRead);
	const auto invalidByteStatus = Kernel::System::KernelSerial::TryReadByte(nullptr);
	Kernel::System::KernelSerialCapabilities receiveCapabilities{};
	const auto capabilityStatus = Kernel::System::KernelSerial::GetCapabilities(&receiveCapabilities);
	const BOOLEAN passed = receiveInitializeStatus == Kernel::System::KernelSerialStatus::Success &&
		emptyReadStatus == Kernel::System::KernelSerialStatus::ReceiveBufferEmpty &&
		receivedByte == 0 && receiveErrors == 0 &&
		zeroLengthStatus == Kernel::System::KernelSerialStatus::Success && zeroLengthRead == 0 &&
		invalidReadStatus == Kernel::System::KernelSerialStatus::InvalidParameters &&
		invalidByteStatus == Kernel::System::KernelSerialStatus::InvalidParameters &&
		capabilityStatus == Kernel::System::KernelSerialStatus::Success &&
		receiveCapabilities.ReceiveSupported && receiveCapabilities.ReceiveEnabled &&
		receiveCapabilities.PollingSupported;
	KTest::WriteResult(console, u8"serial polling receive capability, empty state, and input validation",
		passed ? u8"PASS" : u8"FAIL");
	const BOOLEAN bufferPassed = receiveInitializeStatus == Kernel::System::KernelSerialStatus::Success
		? RunSerialReceiveBufferDiagnostics(console, unavailableResult) : FALSE;
	return passed && bufferPassed;
}
}
#endif