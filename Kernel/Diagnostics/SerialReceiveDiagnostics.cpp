#include "SerialReceiveDiagnostics.h"

#if defined(_DEBUG) && (defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64))
#include <KTest/KTest.h>

namespace Kernel::System::Diagnostics
{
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
		return TRUE;
	}

	BOOLEAN receiveSupported = FALSE;
	const auto receiveSupportStatus = Kernel::System::KernelSerial::IsReceiveSupported(&receiveSupported);
	if (receiveSupportStatus == Kernel::System::KernelSerialStatus::UnsupportedDevice && !receiveSupported)
	{
		KTest::WriteResult(console,
			u8"serial polling receive capability, empty state, and input validation",
			unavailableResult);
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
	return passed;
}
}
#endif