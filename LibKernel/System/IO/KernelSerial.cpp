#include <System/IO/KernelSerial.h>
#include <System/Boot/DeviceTree.h>
#include <System/Interrupts/InterruptArchitecture.h>
#include <System/Interrupts/InterruptDispatcher.h>
#include <System/Memory/PageAllocator.h>
#include <System/Memory/VirtualMemoryManager.h>
#include <System/Processes/ThreadManager.h>
#include <System/Synchronization/IrqSpinLock.h>
#include <System/Time/KernelClock.h>

#if defined(KERNEL_ARCH_X64)
extern "C" UINT32 CDECL KernelSerialX64Initialize();
extern "C" UINT32 CDECL KernelSerialX64WriteByte(UINT8 value);
extern "C" UINT32 CDECL KernelSerialX64TryReadByte(UINT8* value, UINT8* lineStatus);
#elif defined(KERNEL_ARCH_ARM64)
extern "C" BOOLEAN VmmArm64IsDeviceMemoryRange(UINT64 virtualAddress, UINT64 byteCount);
#endif

namespace
{
	BOOLEAN IsSerialInitialized = FALSE;
	BOOLEAN IsReceiveInitialized = FALSE;
	UINT8 ReceiveBuffer[Kernel::System::KernelSerialReceiveBufferCapacity]{};
	UINTN ReceiveBufferReadIndex = 0;
	UINTN ReceiveBufferWriteIndex = 0;
	UINTN ReceiveBufferCount = 0;
	Kernel::System::KernelSerialStatistics ReceiveStatistics{};
	Kernel::System::Synchronization::SpinLock ReceiveBufferLock;
	Kernel::System::Synchronization::SpinLock HardwareReceiveLock;
	Kernel::System::Processes::KernelEvent ReceiveDataAvailableEvent;
	BOOLEAN ReceiveServiceEnabled = FALSE;
	BOOLEAN ReceivePollingPaused = FALSE;
	constexpr UINTN MaximumReceivePollsPerService = 32;
#if defined(KERNEL_ARCH_X64)
	BOOLEAN X64UartAvailable = FALSE;

	UINT8 Decode16550LineStatusErrors(UINT8 lineStatus)
	{
		using Kernel::System::KernelSerialReceiveError;
		UINT8 errors = 0;
		if ((lineStatus & (1u << 1)) != 0)
			errors |= static_cast<UINT8>(KernelSerialReceiveError::Overrun);
		if ((lineStatus & (1u << 2)) != 0)
			errors |= static_cast<UINT8>(KernelSerialReceiveError::Parity);
		if ((lineStatus & (1u << 3)) != 0)
			errors |= static_cast<UINT8>(KernelSerialReceiveError::Framing);
		if ((lineStatus & (1u << 4)) != 0)
			errors |= static_cast<UINT8>(KernelSerialReceiveError::Break);
		if ((lineStatus & (1u << 7)) != 0)
			errors |= static_cast<UINT8>(KernelSerialReceiveError::Fifo);
		return errors;
	}

#elif defined(KERNEL_ARCH_ARM64)
	UINT8 DecodePl011ReceiveErrors(UINT32 data, UINT32 receiveStatus)
	{
		using Kernel::System::KernelSerialReceiveError;
		UINT8 errors = 0;
		if (((data & (1u << 11)) != 0) || ((receiveStatus & (1u << 3)) != 0))
			errors |= static_cast<UINT8>(KernelSerialReceiveError::Overrun);
		if (((data & (1u << 10)) != 0) || ((receiveStatus & (1u << 2)) != 0))
			errors |= static_cast<UINT8>(KernelSerialReceiveError::Break);
		if (((data & (1u << 9)) != 0) || ((receiveStatus & (1u << 1)) != 0))
			errors |= static_cast<UINT8>(KernelSerialReceiveError::Parity);
		if (((data & (1u << 8)) != 0) || ((receiveStatus & (1u << 0)) != 0))
			errors |= static_cast<UINT8>(KernelSerialReceiveError::Framing);
		return errors;
	}
#endif

	Kernel::System::KernelSerialStatus TranslateWaitStatus(
		Kernel::System::Processes::ThreadManagerStatus status)
	{
		using Kernel::System::KernelSerialStatus;
		using Kernel::System::Processes::ThreadManagerStatus;
		switch (status)
		{
		case ThreadManagerStatus::Success: return KernelSerialStatus::Success;
		case ThreadManagerStatus::TimedOut: return KernelSerialStatus::ReceiveTimeout;
		case ThreadManagerStatus::ClockUnavailable: return KernelSerialStatus::ClockUnavailable;
		case ThreadManagerStatus::TimerUnavailable: return KernelSerialStatus::TimerUnavailable;
		case ThreadManagerStatus::InvalidParameters: return KernelSerialStatus::InvalidParameters;
		case ThreadManagerStatus::InterruptContext:
		case ThreadManagerStatus::PreemptionDisabled:
		case ThreadManagerStatus::InvalidExecutionContext:
		case ThreadManagerStatus::InvalidState:
			return KernelSerialStatus::InvalidExecutionContext;
		case ThreadManagerStatus::NotInitialized:
		case ThreadManagerStatus::UnsupportedArchitecture:
			return KernelSerialStatus::ReceiveUnavailable;
		default:
			return KernelSerialStatus::DeviceError;
		}
	}

	Kernel::System::KernelSerialStatus SignalReceiveDataAvailable()
	{
		if (!ReceiveServiceEnabled)
			return Kernel::System::KernelSerialStatus::Success;
		return Kernel::System::Processes::ThreadManager::SignalEvent(ReceiveDataAvailableEvent) ==
			Kernel::System::Processes::ThreadManagerStatus::Success
			? Kernel::System::KernelSerialStatus::Success
			: Kernel::System::KernelSerialStatus::DeviceError;
	}

	void AddSaturated(UINT64& value, UINT64 amount)
	{
		const UINT64 maximum = ~static_cast<UINT64>(0);
		value = amount > maximum - value ? maximum : value + amount;
	}

	BOOLEAN RecordReceiveTimeout()
	{
		Kernel::System::Synchronization::ScopedIrqSpinLock lock(ReceiveBufferLock);
		if (!lock.Acquired())
			return FALSE;
		AddSaturated(ReceiveStatistics.ReceiveTimeoutCount, 1);
		return TRUE;
	}

	void AddHardwareErrors(Kernel::System::KernelSerialStatistics& statistics, UINT8 errors)
	{
		using Kernel::System::KernelSerialReceiveError;
		if ((errors & static_cast<UINT8>(KernelSerialReceiveError::Overrun)) != 0)
			AddSaturated(statistics.HardwareOverruns, 1);
		if ((errors & static_cast<UINT8>(KernelSerialReceiveError::Parity)) != 0)
			AddSaturated(statistics.ParityErrors, 1);
		if ((errors & static_cast<UINT8>(KernelSerialReceiveError::Framing)) != 0)
			AddSaturated(statistics.FramingErrors, 1);
		if ((errors & static_cast<UINT8>(KernelSerialReceiveError::Break)) != 0)
			AddSaturated(statistics.BreakEvents, 1);
	}

	void RecordHardwareErrors(UINT8 errors)
	{
		if (errors == 0)
			return;

		Kernel::System::Synchronization::ScopedIrqSpinLock lock(ReceiveBufferLock);
		if (lock.Acquired())
			AddHardwareErrors(ReceiveStatistics, errors);
	}

	void RecordTransmittedByte()
	{
		if (!Kernel::System::Synchronization::Preemption::CanSchedule())
			return;
		Kernel::System::Synchronization::ScopedIrqSpinLock lock(ReceiveBufferLock);
		if (lock.Acquired())
			AddSaturated(ReceiveStatistics.BytesTransmitted, 1);
	}

	void RecordQueuedBytes(UINT64 count)
	{
		AddSaturated(ReceiveStatistics.BytesReceived, count);
	}

	void RecordSoftwareDrop(UINT64 count)
	{
		if (count == 0)
			return;
		AddSaturated(ReceiveStatistics.DroppedBytes, count);
		AddSaturated(ReceiveStatistics.SoftwareBufferOverruns, 1);
	}
	constexpr Kernel::System::KernelSerialStatus ExistingStatusValues[] = {
		Kernel::System::KernelSerialStatus::Success,
		Kernel::System::KernelSerialStatus::AlreadyInitialized,
		Kernel::System::KernelSerialStatus::NotInitialized,
		Kernel::System::KernelSerialStatus::InvalidParameters,
		Kernel::System::KernelSerialStatus::UnsupportedDevice,
		Kernel::System::KernelSerialStatus::DeviceNotMapped,
		Kernel::System::KernelSerialStatus::TransmitTimeout
	};
	static_assert(static_cast<UINT8>(ExistingStatusValues[0]) == 0 &&
		static_cast<UINT8>(ExistingStatusValues[1]) == 1 &&
		static_cast<UINT8>(ExistingStatusValues[2]) == 2 &&
		static_cast<UINT8>(ExistingStatusValues[3]) == 3 &&
		static_cast<UINT8>(ExistingStatusValues[4]) == 4 &&
		static_cast<UINT8>(ExistingStatusValues[5]) == 5 &&
		static_cast<UINT8>(ExistingStatusValues[6]) == 6);

#if defined(KERNEL_ARCH_ARM64)
	constexpr UINT64 UartDataRegister = 0x00;
	constexpr UINT64 UartReceiveStatusRegister = 0x04;
	constexpr UINT64 UartFlagRegister = 0x18;
	constexpr UINT64 UartControlRegister = 0x30;
	constexpr UINT64 UartInterruptMaskRegister = 0x38;
	constexpr UINT64 UartRawInterruptStatusRegister = 0x3C;
	constexpr UINT64 UartMaskedInterruptStatusRegister = 0x40;
	constexpr UINT64 UartInterruptClearRegister = 0x44;
	constexpr UINT64 UartMinimumRegionSize = UartInterruptClearRegister + sizeof(UINT32);
	constexpr UINT32 UartTransmitFifoFull = 1u << 5;
	constexpr UINT32 UartReceiveFifoEmpty = 1u << 4;
	constexpr UINT32 UartReceiveInterruptMask = 1u << 4;
	constexpr UINT32 UartReceiveTimeoutInterruptMask = 1u << 6;
	constexpr UINT32 UartSupportedInterruptMask = 0x7FF;
	constexpr UINT32 UartEnable = 1u << 0;
	constexpr UINT32 UartTransmitEnable = 1u << 8;
	constexpr UINT32 UartReceiveEnable = 1u << 9;
	constexpr UINTN UartTransmitPollLimit = 1000000;
	volatile UINT32* Arm64UartRegisters = nullptr;
	UINT64 Arm64UartPhysicalAddress = 0;
	UINT64 Arm64UartRegionSize = 0;
	Kernel::System::KernelSerialInterruptSource Arm64UartInterruptSource{};

	struct UartRegion
	{
		UINT64 BaseAddress;
		UINT64 Size;
		Kernel::System::KernelSerialInterruptSource InterruptSource;
		BOOLEAN HasInterruptSource;
	};

	constexpr UINTN AcpiHeaderSize = 36;
	constexpr UINTN MaximumAcpiTableSize = 16 * 1024 * 1024;

	UINT32 ReadAcpi32(const UINT8* bytes)
	{
		return static_cast<UINT32>(bytes[0]) |
			(static_cast<UINT32>(bytes[1]) << 8) |
			(static_cast<UINT32>(bytes[2]) << 16) |
			(static_cast<UINT32>(bytes[3]) << 24);
	}

	UINT64 ReadAcpi64(const UINT8* bytes)
	{
		return static_cast<UINT64>(ReadAcpi32(bytes)) |
			(static_cast<UINT64>(ReadAcpi32(bytes + 4)) << 32);
	}

	BOOLEAN HasAcpiSignature(const UINT8* bytes, const CHAR* signature)
	{
		for (UINTN index = 0; index < 4; ++index)
			if (bytes[index] != static_cast<UINT8>(signature[index]))
				return FALSE;
		return TRUE;
	}

	BOOLEAN HasAcpiChecksum(const UINT8* bytes, UINTN length)
	{
		UINT8 checksum = 0;
		for (UINTN index = 0; index < length; ++index)
			checksum = static_cast<UINT8>(checksum + bytes[index]);
		return checksum == 0;
	}

	BOOLEAN FindSpcrInRoot(UINT64 rootAddress, BOOLEAN isXsdt, UartRegion* region)
	{
		const UINTN pointerSize = isXsdt ? sizeof(UINT64) : sizeof(UINT32);
		if (rootAddress == 0 || rootAddress > static_cast<UINT64>(static_cast<UINTN>(-1)))
			return FALSE;

		const auto* root = reinterpret_cast<const UINT8*>(static_cast<UINTN>(rootAddress));
		const UINT32 rootLength = ReadAcpi32(root + 4);
		if (!HasAcpiSignature(root, isXsdt ? "XSDT" : "RSDT") || rootLength < AcpiHeaderSize ||
			rootLength > MaximumAcpiTableSize || (rootLength - AcpiHeaderSize) % pointerSize != 0 ||
			!HasAcpiChecksum(root, rootLength))
			return FALSE;

		for (UINTN offset = AcpiHeaderSize; offset < rootLength; offset += pointerSize)
		{
			const UINT64 tableAddress = isXsdt
				? ReadAcpi64(root + offset) : ReadAcpi32(root + offset);
			if (tableAddress == 0 || tableAddress > static_cast<UINT64>(static_cast<UINTN>(-1)))
				continue;

			const auto* table = reinterpret_cast<const UINT8*>(static_cast<UINTN>(tableAddress));
			if (!HasAcpiSignature(table, "SPCR"))
				continue;

			const UINT32 tableLength = ReadAcpi32(table + 4);
			if (tableLength < AcpiHeaderSize + 16 || tableLength > MaximumAcpiTableSize ||
				!HasAcpiChecksum(table, tableLength) || table[36] != 3)
				return FALSE;
			if (table[37] != 0 || table[38] != 0 || table[39] != 0)
				return FALSE;

			const UINT8* gas = table + 40;
			const UINT64 baseAddress = ReadAcpi64(gas + 4);
			if (gas[0] != 0 || (gas[1] != 0 && gas[1] != 32) || gas[2] != 0 ||
				(gas[3] != 0 && gas[3] != 3) || baseAddress == 0 || (baseAddress & 3) != 0 ||
				baseAddress > static_cast<UINT64>(static_cast<UINTN>(-1)) - (UartMinimumRegionSize - 1))
				return FALSE;

			*region = {};
			region->BaseAddress = baseAddress;
			region->Size = UartMinimumRegionSize;
			const UINT8 interruptType = tableLength >= 58 ? table[52] : 0;
			const UINT32 globalSystemInterrupt = tableLength >= 58 ? ReadAcpi32(table + 54) : 0;
			if ((interruptType & (1u << 3)) != 0)
			{
				if ((interruptType & 0xE0) != 0 || (interruptType & 0x07) != 0 ||
					globalSystemInterrupt < 32 || globalSystemInterrupt >= 1020)
					return FALSE;
				region->InterruptSource.HardwareId = globalSystemInterrupt;
				region->InterruptSource.FirmwareNumber = globalSystemInterrupt;
				region->InterruptSource.FirmwareFlags = interruptType;
				region->InterruptSource.IdentityKind =
					Kernel::System::KernelSerialInterruptIdentityKind::AcpiSpcrGlobalSystemInterrupt;
				region->HasInterruptSource = TRUE;
			}
			return TRUE;
		}
		return FALSE;
	}

	BOOLEAN FindAcpiPl011Region(UINT64 rsdpAddress, UartRegion* region)
	{
		if (rsdpAddress == 0 || rsdpAddress > static_cast<UINT64>(static_cast<UINTN>(-1)))
			return FALSE;

		const auto* rsdp = reinterpret_cast<const UINT8*>(static_cast<UINTN>(rsdpAddress));
		static constexpr CHAR RsdpSignature[] = "RSD PTR ";
		for (UINTN index = 0; index < sizeof(RsdpSignature) - 1; ++index)
			if (rsdp[index] != static_cast<UINT8>(RsdpSignature[index]))
				return FALSE;
		if (!HasAcpiChecksum(rsdp, 20))
			return FALSE;

		const UINT32 rsdtAddress = ReadAcpi32(rsdp + 16);
		if (rsdp[15] >= 2)
		{
			const UINT32 rsdpLength = ReadAcpi32(rsdp + 20);
			if (rsdpLength < 36 || rsdpLength > 4096 || !HasAcpiChecksum(rsdp, rsdpLength))
				return FALSE;
			const UINT64 xsdtAddress = ReadAcpi64(rsdp + 24);
			if (xsdtAddress != 0 && FindSpcrInRoot(xsdtAddress, TRUE, region))
				return TRUE;
		}
		return FindSpcrInRoot(rsdtAddress, FALSE, region);
	}

	Kernel::System::KernelSerialStatus FindArm64UartRegion(
		const Kernel::System::Boot::BootInformation* bootInformation,
		UartRegion* uartRegion)
	{
		if (bootInformation == nullptr || uartRegion == nullptr ||
			bootInformation->CpuArchitecture != Kernel::System::Boot::Architecture::Arm64)
			return Kernel::System::KernelSerialStatus::InvalidParameters;

		Kernel::System::Boot::DeviceTreePl011UartRegion deviceTreeUart{};
		if (Kernel::System::Boot::FindDeviceTreePl011UartRegion(
			bootInformation->DeviceTreeAddress, &deviceTreeUart))
		{
			*uartRegion = {};
			uartRegion->BaseAddress = deviceTreeUart.BaseAddress;
			uartRegion->Size = deviceTreeUart.Size;
			if (deviceTreeUart.HasInterrupt)
			{
				uartRegion->InterruptSource.HardwareId = deviceTreeUart.InterruptHardwareId;
				uartRegion->InterruptSource.FirmwareNumber = deviceTreeUart.InterruptNumber;
				uartRegion->InterruptSource.FirmwareFlags = deviceTreeUart.InterruptFlags;
				uartRegion->InterruptSource.InterruptParentPhandle =
					deviceTreeUart.InterruptParentPhandle;
				uartRegion->InterruptSource.FirmwareType = deviceTreeUart.InterruptType;
				uartRegion->InterruptSource.IdentityKind =
					Kernel::System::KernelSerialInterruptIdentityKind::DeviceTreeGicSpecifier;
				uartRegion->InterruptSource.TriggerSpecified = TRUE;
				uartRegion->InterruptSource.LevelTriggered =
					deviceTreeUart.InterruptFlags == 4 || deviceTreeUart.InterruptFlags == 8;
				uartRegion->InterruptSource.PolaritySpecified = TRUE;
				uartRegion->InterruptSource.ActiveHigh =
					deviceTreeUart.InterruptFlags == 1 || deviceTreeUart.InterruptFlags == 4;
				uartRegion->HasInterruptSource = TRUE;
			}
			else
			{
				UartRegion acpiRegion{};
				if (FindAcpiPl011Region(bootInformation->AcpiRootPointer, &acpiRegion) &&
					acpiRegion.BaseAddress == deviceTreeUart.BaseAddress &&
					acpiRegion.HasInterruptSource)
				{
					uartRegion->InterruptSource = acpiRegion.InterruptSource;
					uartRegion->HasInterruptSource = TRUE;
				}
			}
		}
		else if (!FindAcpiPl011Region(bootInformation->AcpiRootPointer, uartRegion))
			return Kernel::System::KernelSerialStatus::UnsupportedDevice;

		if ((uartRegion->BaseAddress & (sizeof(UINT32) - 1)) != 0 ||
			uartRegion->Size < UartMinimumRegionSize ||
			uartRegion->BaseAddress > static_cast<UINT64>(static_cast<UINTN>(-1)) -
				(uartRegion->Size - 1))
			return Kernel::System::KernelSerialStatus::UnsupportedDevice;
		return Kernel::System::KernelSerialStatus::Success;
	}

	BOOLEAN HasValidatedArm64UartMappingForInterrupt()
	{
		return Arm64UartRegisters != nullptr && Arm64UartRegionSize >= UartMinimumRegionSize &&
			Arm64UartPhysicalAddress != 0 &&
			Arm64UartPhysicalAddress <= static_cast<UINT64>(static_cast<UINTN>(-1)) -
				(UartMinimumRegionSize - 1);
	}

	Kernel::System::KernelSerialStatus VerifyArm64UartMapping()
	{
		if (Arm64UartRegisters == nullptr || Arm64UartRegionSize < UartMinimumRegionSize ||
			Arm64UartPhysicalAddress > static_cast<UINT64>(static_cast<UINTN>(-1)) -
				(UartMinimumRegionSize - 1))
			return Kernel::System::KernelSerialStatus::DeviceNotMapped;

		constexpr UINT64 registerOffsets[] = {
			UartDataRegister, UartReceiveStatusRegister, UartFlagRegister,
			UartControlRegister, UartInterruptMaskRegister, UartRawInterruptStatusRegister,
			UartMaskedInterruptStatusRegister, UartInterruptClearRegister
		};
		for (const UINT64 offset : registerOffsets)
		{
			UINT64 mappedPhysicalAddress = 0;
			if (offset > Arm64UartRegionSize - sizeof(UINT32) ||
				Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(
					Arm64UartPhysicalAddress + offset, &mappedPhysicalAddress) !=
					Kernel::Memory::VirtualMemoryStatus::Success ||
				mappedPhysicalAddress != Arm64UartPhysicalAddress + offset)
				return Kernel::System::KernelSerialStatus::DeviceNotMapped;
		}
		if (!VmmArm64IsDeviceMemoryRange(Arm64UartPhysicalAddress, UartMinimumRegionSize))
			return Kernel::System::KernelSerialStatus::DeviceNotMapped;
		return Kernel::System::KernelSerialStatus::Success;
	}

	Kernel::System::KernelSerialStatus ConfigureArm64Uart(
		const Kernel::System::Boot::BootInformation* bootInformation,
		BOOLEAN requireKernelMapping)
	{
		UartRegion uartRegion{};
		const Kernel::System::KernelSerialStatus regionStatus = FindArm64UartRegion(bootInformation, &uartRegion);
		if (regionStatus != Kernel::System::KernelSerialStatus::Success)
			return regionStatus;

		Arm64UartPhysicalAddress = uartRegion.BaseAddress;
		Arm64UartRegionSize = uartRegion.Size;
		Arm64UartInterruptSource = uartRegion.InterruptSource;
		Arm64UartRegisters = reinterpret_cast<volatile UINT32*>(static_cast<UINTN>(uartRegion.BaseAddress));
		if (requireKernelMapping && VerifyArm64UartMapping() != Kernel::System::KernelSerialStatus::Success)
		{
			Arm64UartRegisters = nullptr;
			Arm64UartPhysicalAddress = 0;
			Arm64UartRegionSize = 0;
			Arm64UartInterruptSource = {};
			return Kernel::System::KernelSerialStatus::DeviceNotMapped;
		}
		if (Kernel::Memory::CacheMaintenance::DataMemoryBarrier() !=
			Kernel::Memory::CacheMaintenanceStatus::Success)
		{
			Arm64UartRegisters = nullptr;
			Arm64UartPhysicalAddress = 0;
			Arm64UartRegionSize = 0;
			Arm64UartInterruptSource = {};
			return Kernel::System::KernelSerialStatus::DeviceError;
		}
		const UINT32 originalControl = Arm64UartRegisters[UartControlRegister / sizeof(UINT32)];
		Arm64UartRegisters[UartControlRegister / sizeof(UINT32)] =
			originalControl | UartEnable | UartTransmitEnable;
		if (Kernel::Memory::CacheMaintenance::DataMemoryBarrier() !=
			Kernel::Memory::CacheMaintenanceStatus::Success)
		{
			Arm64UartRegisters[UartControlRegister / sizeof(UINT32)] = originalControl;
			Arm64UartRegisters = nullptr;
			Arm64UartPhysicalAddress = 0;
			Arm64UartRegionSize = 0;
			Arm64UartInterruptSource = {};
			return Kernel::System::KernelSerialStatus::DeviceError;
		}
		IsSerialInitialized = TRUE;
		return Kernel::System::KernelSerialStatus::Success;
	}
#endif
}

namespace Kernel::System
{
	KernelSerialStatus KernelSerial::EnableReceiveService()
	{
		const KernelSerialStatus receiveStatus = InitializeReceive();
		if (receiveStatus != KernelSerialStatus::Success &&
			receiveStatus != KernelSerialStatus::AlreadyInitialized)
			return receiveStatus;

		Kernel::System::Synchronization::ScopedIrqSpinLock lock(ReceiveBufferLock);
		if (!lock.Acquired())
			return KernelSerialStatus::DeviceError;
		if (ReceiveServiceEnabled)
			return KernelSerialStatus::Success;
		const auto resetStatus = Kernel::System::Processes::ThreadManager::ResetEvent(
			ReceiveDataAvailableEvent);
		if (resetStatus != Kernel::System::Processes::ThreadManagerStatus::Success)
			return TranslateWaitStatus(resetStatus);
		ReceiveServiceEnabled = TRUE;
		return ReceiveBufferCount != 0
			? SignalReceiveDataAvailable() : KernelSerialStatus::Success;
	}

	KernelSerialStatus KernelSerial::PauseReceivePolling()
	{
		if (!IsSerialInitialized || !IsReceiveInitialized)
			return KernelSerialStatus::NotInitialized;
		if (ReceivePollingPaused)
			return KernelSerialStatus::InvalidParameters;
		ReceivePollingPaused = TRUE;
		Kernel::System::Synchronization::ScopedIrqSpinLock lock(HardwareReceiveLock);
		if (!lock.Acquired())
		{
			ReceivePollingPaused = FALSE;
			return KernelSerialStatus::DeviceError;
		}
		return KernelSerialStatus::Success;
	}

	KernelSerialStatus KernelSerial::ResumeReceivePolling()
	{
		if (!ReceivePollingPaused)
			return KernelSerialStatus::InvalidParameters;
		ReceivePollingPaused = FALSE;
		return KernelSerialStatus::Success;
	}

	BOOLEAN KernelSerial::IsReceiveServiceEnabled()
	{
		Kernel::System::Synchronization::ScopedIrqSpinLock lock(ReceiveBufferLock);
		return lock.Acquired() && ReceiveServiceEnabled;
	}

#if defined(_DEBUG)
	BOOLEAN KernelSerial::VerifyHardwareErrorDecodingForTesting()
	{
		const UINT8 expectedErrors = static_cast<UINT8>(KernelSerialReceiveError::Overrun) |
			static_cast<UINT8>(KernelSerialReceiveError::Parity) |
			static_cast<UINT8>(KernelSerialReceiveError::Framing) |
			static_cast<UINT8>(KernelSerialReceiveError::Break);
#if defined(KERNEL_ARCH_X64)
		const UINT8 allLineErrors = static_cast<UINT8>((1u << 1) | (1u << 2) | (1u << 3) |
			(1u << 4) | (1u << 7));
		const UINT8 expectedLineErrors = expectedErrors |
			static_cast<UINT8>(KernelSerialReceiveError::Fifo);
		const UINT8 decodedErrors = Decode16550LineStatusErrors(allLineErrors);
		KernelSerialStatistics statistics{};
		AddHardwareErrors(statistics, decodedErrors);
		return Decode16550LineStatusErrors(0) == 0 &&
			Decode16550LineStatusErrors(static_cast<UINT8>(1u << 1)) ==
				static_cast<UINT8>(KernelSerialReceiveError::Overrun) &&
			Decode16550LineStatusErrors(static_cast<UINT8>(1u << 2)) ==
				static_cast<UINT8>(KernelSerialReceiveError::Parity) &&
			Decode16550LineStatusErrors(static_cast<UINT8>(1u << 3)) ==
				static_cast<UINT8>(KernelSerialReceiveError::Framing) &&
			Decode16550LineStatusErrors(static_cast<UINT8>(1u << 4)) ==
				static_cast<UINT8>(KernelSerialReceiveError::Break) &&
			Decode16550LineStatusErrors(static_cast<UINT8>(1u << 7)) ==
				static_cast<UINT8>(KernelSerialReceiveError::Fifo) &&
			decodedErrors == expectedLineErrors && statistics.HardwareOverruns == 1 &&
			statistics.ParityErrors == 1 && statistics.FramingErrors == 1 &&
			statistics.BreakEvents == 1;
#elif defined(KERNEL_ARCH_ARM64)
		const UINT32 dataErrorBits[] = { 1u << 11, 1u << 9, 1u << 8, 1u << 10 };
		const UINT32 statusErrorBits[] = { 1u << 3, 1u << 1, 1u << 0, 1u << 2 };
		const UINT8 expectedByError[] = {
			static_cast<UINT8>(KernelSerialReceiveError::Overrun),
			static_cast<UINT8>(KernelSerialReceiveError::Parity),
			static_cast<UINT8>(KernelSerialReceiveError::Framing),
			static_cast<UINT8>(KernelSerialReceiveError::Break)
		};
		for (UINTN index = 0; index < sizeof(dataErrorBits) / sizeof(dataErrorBits[0]); ++index)
			if (DecodePl011ReceiveErrors(dataErrorBits[index], 0) != expectedByError[index] ||
				DecodePl011ReceiveErrors(0, statusErrorBits[index]) != expectedByError[index])
				return FALSE;
		const UINT8 combinedDataErrors = DecodePl011ReceiveErrors(
			(1u << 11) | (1u << 10) | (1u << 9) | (1u << 8), 0);
		const UINT8 combinedStatusErrors = DecodePl011ReceiveErrors(0, 0xFu);
		KernelSerialStatistics dataErrorStatistics{};
		KernelSerialStatistics statusErrorStatistics{};
		AddHardwareErrors(dataErrorStatistics, combinedDataErrors);
		AddHardwareErrors(statusErrorStatistics, combinedStatusErrors);
		return DecodePl011ReceiveErrors(0, 0) == 0 &&
			combinedDataErrors == expectedErrors && combinedStatusErrors == expectedErrors &&
			dataErrorStatistics.HardwareOverruns == 1 && dataErrorStatistics.ParityErrors == 1 &&
			dataErrorStatistics.FramingErrors == 1 && dataErrorStatistics.BreakEvents == 1 &&
			statusErrorStatistics.HardwareOverruns == 1 && statusErrorStatistics.ParityErrors == 1 &&
			statusErrorStatistics.FramingErrors == 1 && statusErrorStatistics.BreakEvents == 1;
#else
		(void)expectedErrors;
		return FALSE;
#endif
	}

#if defined(KERNEL_ARCH_ARM64)
	BOOLEAN KernelSerial::VerifyArm64UartDiscoveryForTesting()
	{
		using Kernel::System::Boot::Architecture;
		using Kernel::System::Boot::BootInformation;
		UartRegion region{};
		BootInformation wrongArchitecture{};
		wrongArchitecture.CpuArchitecture = Architecture::X64;
		BootInformation missingDescription{};
		missingDescription.CpuArchitecture = Architecture::Arm64;
		alignas(8) UINT8 malformedTree[40]{};
		BootInformation malformedDescription{};
		malformedDescription.CpuArchitecture = Architecture::Arm64;
		malformedDescription.DeviceTreeAddress = static_cast<UINT64>(
			reinterpret_cast<UINTN>(malformedTree));
		return FindArm64UartRegion(nullptr, &region) == KernelSerialStatus::InvalidParameters &&
			FindArm64UartRegion(&wrongArchitecture, &region) == KernelSerialStatus::InvalidParameters &&
			FindArm64UartRegion(&missingDescription, &region) == KernelSerialStatus::UnsupportedDevice &&
			FindArm64UartRegion(&malformedDescription, &region) == KernelSerialStatus::UnsupportedDevice;
	}
#endif
#endif

	KernelSerialStatus KernelSerial::InitializeReceive()
	{
		if (!IsSerialInitialized)
			return KernelSerialStatus::NotInitialized;
#if defined(KERNEL_ARCH_X64)
		if (!X64UartAvailable)
			return KernelSerialStatus::UnsupportedDevice;
		if (IsReceiveInitialized)
			return KernelSerialStatus::AlreadyInitialized;
		IsReceiveInitialized = TRUE;
		return KernelSerialStatus::Success;
#elif defined(KERNEL_ARCH_ARM64)
		if (VerifyArm64UartMapping() != KernelSerialStatus::Success)
			return KernelSerialStatus::DeviceNotMapped;
		if (IsReceiveInitialized)
			return KernelSerialStatus::AlreadyInitialized;
		if (Kernel::Memory::CacheMaintenance::DataMemoryBarrier() !=
			Kernel::Memory::CacheMaintenanceStatus::Success)
			return KernelSerialStatus::DeviceError;
		const UINT32 originalControl = Arm64UartRegisters[
			UartControlRegister / sizeof(UINT32)];
		Arm64UartRegisters[UartInterruptMaskRegister / sizeof(UINT32)] = 0;
		Arm64UartRegisters[UartControlRegister / sizeof(UINT32)] =
			originalControl | UartEnable | UartTransmitEnable | UartReceiveEnable;
		if (Kernel::Memory::CacheMaintenance::DataMemoryBarrier() !=
			Kernel::Memory::CacheMaintenanceStatus::Success)
		{
			Arm64UartRegisters[UartControlRegister / sizeof(UINT32)] = originalControl;
			return KernelSerialStatus::DeviceError;
		}
		IsReceiveInitialized = TRUE;
		return KernelSerialStatus::Success;
#else
		return KernelSerialStatus::ReceiveUnavailable;
#endif
	}

	KernelSerialStatus KernelSerial::IsReceiveSupported(BOOLEAN* supported)
	{
		if (supported == nullptr)
			return KernelSerialStatus::InvalidParameters;
		*supported = FALSE;
		if (!IsSerialInitialized)
			return KernelSerialStatus::NotInitialized;
#if defined(KERNEL_ARCH_X64)
		if (!X64UartAvailable)
			return KernelSerialStatus::UnsupportedDevice;
		*supported = TRUE;
		return KernelSerialStatus::Success;
#elif defined(KERNEL_ARCH_ARM64)
		const KernelSerialStatus mappingStatus = VerifyArm64UartMapping();
		if (mappingStatus != KernelSerialStatus::Success)
			return mappingStatus;
		*supported = TRUE;
		return KernelSerialStatus::Success;
#else
		return KernelSerialStatus::ReceiveUnavailable;
#endif
	}

	KernelSerialStatus KernelSerial::TryReadByte(UINT8* value, UINT8* errorFlags)
	{
		if (value == nullptr)
			return KernelSerialStatus::InvalidParameters;
		*value = 0;
		if (errorFlags != nullptr)
			*errorFlags = 0;
		if (!IsSerialInitialized || !IsReceiveInitialized)
			return KernelSerialStatus::NotInitialized;
		Kernel::System::Synchronization::ScopedIrqSpinLock hardwareLock(HardwareReceiveLock);
		if (!hardwareLock.Acquired())
			return KernelSerialStatus::DeviceError;
		if (ReceivePollingPaused)
			return KernelSerialStatus::ReceivePollingPaused;
#if defined(KERNEL_ARCH_X64)
		UINT8 lineStatus = 0;
		const UINT32 result = KernelSerialX64TryReadByte(value, &lineStatus);
		const UINT8 hardwareErrors = Decode16550LineStatusErrors(lineStatus);
		if (errorFlags != nullptr)
			*errorFlags = hardwareErrors;
		if (result == 0)
			return KernelSerialStatus::ReceiveBufferEmpty;
		if (result == 2)
		{
			RecordHardwareErrors(hardwareErrors);
			return KernelSerialStatus::ReceiveError;
		}
		if (result != 1)
			return KernelSerialStatus::DeviceError;
		RecordHardwareErrors(hardwareErrors);
		return KernelSerialStatus::Success;
#elif defined(KERNEL_ARCH_ARM64)
		if (Arm64UartRegisters == nullptr)
			return KernelSerialStatus::DeviceNotMapped;
		if (Kernel::Memory::CacheMaintenance::DataMemoryBarrier() !=
			Kernel::Memory::CacheMaintenanceStatus::Success)
			return KernelSerialStatus::DeviceError;
		const UINT32 flags = Arm64UartRegisters[UartFlagRegister / sizeof(UINT32)];
		if ((flags & UartReceiveFifoEmpty) != 0)
		{
			const UINT32 receiveStatus = Arm64UartRegisters[
				UartReceiveStatusRegister / sizeof(UINT32)] & 0xFu;
			const UINT8 errors = DecodePl011ReceiveErrors(0, receiveStatus);
			if (errorFlags != nullptr)
				*errorFlags = errors;
			if (errors != 0)
			{
				RecordHardwareErrors(errors);
				Arm64UartRegisters[UartReceiveStatusRegister / sizeof(UINT32)] = 0;
			}
			if (Kernel::Memory::CacheMaintenance::DataMemoryBarrier() !=
				Kernel::Memory::CacheMaintenanceStatus::Success)
				return KernelSerialStatus::DeviceError;
			if (errors != 0)
				return KernelSerialStatus::ReceiveError;
			return KernelSerialStatus::ReceiveBufferEmpty;
		}

		const UINT32 data = Arm64UartRegisters[UartDataRegister / sizeof(UINT32)];
		const UINT32 receiveStatus = Arm64UartRegisters[
			UartReceiveStatusRegister / sizeof(UINT32)] & 0xFu;
		const UINT8 errors = DecodePl011ReceiveErrors(data, receiveStatus);
		*value = static_cast<UINT8>(data & 0xFFu);
		if (errorFlags != nullptr)
			*errorFlags = errors;
		if (errors != 0)
		{
			RecordHardwareErrors(errors);
			Arm64UartRegisters[UartReceiveStatusRegister / sizeof(UINT32)] = 0;
		}
		if (Kernel::Memory::CacheMaintenance::DataMemoryBarrier() !=
			Kernel::Memory::CacheMaintenanceStatus::Success)
			return KernelSerialStatus::DeviceError;
		return KernelSerialStatus::Success;
#else
		return KernelSerialStatus::ReceiveUnavailable;
#endif
	}

	KernelSerialStatus KernelSerial::ServiceReceive(UINTN* bytesReceived)
	{
		if (bytesReceived == nullptr)
			return KernelSerialStatus::InvalidParameters;
		*bytesReceived = 0;
		if (!IsReceiveServiceEnabled())
			return KernelSerialStatus::ReceiveUnavailable;
		if (ReceivePollingPaused)
			return KernelSerialStatus::ReceivePollingPaused;

		BOOLEAN observedHardwareError = FALSE;
		for (UINTN poll = 0; poll < MaximumReceivePollsPerService; ++poll)
		{
			UINT8 value = 0;
			const KernelSerialStatus readStatus = TryReadByte(&value);
			if (readStatus == KernelSerialStatus::ReceiveBufferEmpty)
				break;
			if (readStatus == KernelSerialStatus::ReceiveError)
			{
				observedHardwareError = TRUE;
				continue;
			}
			if (readStatus != KernelSerialStatus::Success)
				return readStatus;

			const KernelSerialStatus enqueueStatus = EnqueueReceivedByte(value);
			if (enqueueStatus != KernelSerialStatus::Success)
				return enqueueStatus;
			++*bytesReceived;
		}
		return *bytesReceived != 0 ? KernelSerialStatus::Success
			: observedHardwareError ? KernelSerialStatus::ReceiveError
			: KernelSerialStatus::ReceiveBufferEmpty;
	}

	KernelSerialStatus KernelSerial::EnqueueReceivedByte(UINT8 value, UINT8 errorFlags)
	{
		if (!IsSerialInitialized || !IsReceiveInitialized)
			return KernelSerialStatus::NotInitialized;

		Kernel::System::Synchronization::ScopedIrqSpinLock lock(ReceiveBufferLock);
		if (!lock.Acquired())
			return KernelSerialStatus::DeviceError;

		RecordQueuedBytes(1);
		AddHardwareErrors(ReceiveStatistics, errorFlags);
		if (ReceiveBufferCount == KernelSerialReceiveBufferCapacity)
		{
			RecordSoftwareDrop(1);
			return KernelSerialStatus::ReceiveOverrun;
		}

		ReceiveBuffer[ReceiveBufferWriteIndex] = value;
		ReceiveBufferWriteIndex = (ReceiveBufferWriteIndex + 1) % KernelSerialReceiveBufferCapacity;
		++ReceiveBufferCount;
		if (ReceiveBufferCount > ReceiveStatistics.ReceiveBufferHighWaterMark)
			ReceiveStatistics.ReceiveBufferHighWaterMark = static_cast<UINT32>(ReceiveBufferCount);
		return SignalReceiveDataAvailable();
	}

	KernelSerialStatus KernelSerial::EnqueueReceivedBytes(const UINT8* buffer, UINTN length,
		UINTN* bytesQueued)
	{
		if (bytesQueued == nullptr)
			return KernelSerialStatus::InvalidParameters;
		*bytesQueued = 0;
		if (length == 0)
			return KernelSerialStatus::Success;
		if (buffer == nullptr)
			return KernelSerialStatus::InvalidParameters;
		if (!IsSerialInitialized || !IsReceiveInitialized)
			return KernelSerialStatus::NotInitialized;

		Kernel::System::Synchronization::ScopedIrqSpinLock lock(ReceiveBufferLock);
		if (!lock.Acquired())
			return KernelSerialStatus::DeviceError;

		const UINTN availableCapacity = KernelSerialReceiveBufferCapacity - ReceiveBufferCount;
		const UINTN countToQueue = length < availableCapacity ? length : availableCapacity;
		for (UINTN index = 0; index < countToQueue; ++index)
		{
			ReceiveBuffer[ReceiveBufferWriteIndex] = buffer[index];
			ReceiveBufferWriteIndex = (ReceiveBufferWriteIndex + 1) % KernelSerialReceiveBufferCapacity;
		}
		ReceiveBufferCount += countToQueue;
		*bytesQueued = countToQueue;
		RecordQueuedBytes(static_cast<UINT64>(length));
		RecordSoftwareDrop(static_cast<UINT64>(length - countToQueue));
		if (ReceiveBufferCount > ReceiveStatistics.ReceiveBufferHighWaterMark)
			ReceiveStatistics.ReceiveBufferHighWaterMark = static_cast<UINT32>(ReceiveBufferCount);
		if (countToQueue != 0)
		{
			const KernelSerialStatus signalStatus = SignalReceiveDataAvailable();
			if (signalStatus != KernelSerialStatus::Success)
				return signalStatus;
		}
		return countToQueue == length ? KernelSerialStatus::Success : KernelSerialStatus::ReceiveOverrun;
	}

	KernelSerialStatus KernelSerial::Read(UINT8* buffer, UINTN capacity, UINTN* bytesRead)
	{
		if (bytesRead == nullptr)
			return KernelSerialStatus::InvalidParameters;
		*bytesRead = 0;
		if (capacity == 0)
			return KernelSerialStatus::Success;
		if (buffer == nullptr)
			return KernelSerialStatus::InvalidParameters;
		if (!IsSerialInitialized || !IsReceiveInitialized)
			return KernelSerialStatus::NotInitialized;

		Kernel::System::Synchronization::ScopedIrqSpinLock lock(ReceiveBufferLock);
		if (!lock.Acquired())
			return KernelSerialStatus::DeviceError;

		while (*bytesRead < capacity && ReceiveBufferCount != 0)
		{
			buffer[*bytesRead] = ReceiveBuffer[ReceiveBufferReadIndex];
			ReceiveBufferReadIndex = (ReceiveBufferReadIndex + 1) % KernelSerialReceiveBufferCapacity;
			--ReceiveBufferCount;
			++*bytesRead;
		}
		return *bytesRead == 0 ? KernelSerialStatus::ReceiveBufferEmpty : KernelSerialStatus::Success;
	}

	KernelSerialStatus KernelSerial::ReadWithTimeout(UINT8* buffer, UINTN capacity,
		UINTN* bytesRead, UINT64 timeoutMilliseconds)
	{
		if (bytesRead == nullptr)
			return KernelSerialStatus::InvalidParameters;
		*bytesRead = 0;
		if (capacity == 0)
			return KernelSerialStatus::Success;
		if (buffer == nullptr)
			return KernelSerialStatus::InvalidParameters;
		if (!IsSerialInitialized || !IsReceiveInitialized)
			return KernelSerialStatus::NotInitialized;
		KernelSerialStatus readStatus = Read(buffer, capacity, bytesRead);
		if (readStatus != KernelSerialStatus::ReceiveBufferEmpty || timeoutMilliseconds == 0)
			return readStatus;

		Kernel::System::Time::MonotonicClockReading reading{};
		if (Kernel::System::Time::KernelClock::ReadMonotonicClock(&reading) !=
			Kernel::System::Time::MonotonicClockStatus::Success)
			return KernelSerialStatus::ClockUnavailable;
		UINT64 deadlineTicks = 0;
		if (Kernel::System::Time::KernelClock::ComputeDeadlineTicks(
			reading, timeoutMilliseconds, &deadlineTicks) !=
			Kernel::System::Time::MonotonicClockStatus::Success)
			return KernelSerialStatus::InvalidParameters;

		for (;;)
		{
			readStatus = Read(buffer, capacity, bytesRead);
			if (readStatus != KernelSerialStatus::ReceiveBufferEmpty)
				return readStatus;

			{
				Kernel::System::Synchronization::ScopedIrqSpinLock lock(ReceiveBufferLock);
				if (!lock.Acquired())
					return KernelSerialStatus::DeviceError;
				if (ReceiveBufferCount != 0)
					continue;
				if (!ReceiveServiceEnabled)
					return KernelSerialStatus::ReceiveUnavailable;
				const auto resetStatus = Kernel::System::Processes::ThreadManager::ResetEvent(
					ReceiveDataAvailableEvent);
				if (resetStatus != Kernel::System::Processes::ThreadManagerStatus::Success)
					return TranslateWaitStatus(resetStatus);
			}

			const auto waitStatus = Kernel::System::Processes::ThreadManager::WaitForEventUntil(
				ReceiveDataAvailableEvent, deadlineTicks);
			if (waitStatus == Kernel::System::Processes::ThreadManagerStatus::Success)
				continue;
			if (waitStatus == Kernel::System::Processes::ThreadManagerStatus::TimedOut)
			{
				readStatus = Read(buffer, capacity, bytesRead);
				if (readStatus != KernelSerialStatus::ReceiveBufferEmpty)
					return readStatus;
				return RecordReceiveTimeout()
					? KernelSerialStatus::ReceiveTimeout : KernelSerialStatus::DeviceError;
			}
			return TranslateWaitStatus(waitStatus);
		}
	}

	KernelSerialStatus KernelSerial::GetReceiveBufferCapacity(UINTN* capacity)
	{
		if (capacity == nullptr)
			return KernelSerialStatus::InvalidParameters;
		*capacity = KernelSerialReceiveBufferCapacity;
		return KernelSerialStatus::Success;
	}

	KernelSerialStatus KernelSerial::GetAvailableBytes(UINTN* availableBytes)
	{
		if (availableBytes == nullptr)
			return KernelSerialStatus::InvalidParameters;
		*availableBytes = 0;
		if (!IsSerialInitialized || !IsReceiveInitialized)
			return KernelSerialStatus::NotInitialized;
		Kernel::System::Synchronization::ScopedIrqSpinLock lock(ReceiveBufferLock);
		if (!lock.Acquired())
			return KernelSerialStatus::DeviceError;
		*availableBytes = ReceiveBufferCount;
		return KernelSerialStatus::Success;
	}

	KernelSerialStatus KernelSerial::EnableReceiveInterrupts()
	{
		if (!IsSerialInitialized || !IsReceiveInitialized)
			return KernelSerialStatus::NotInitialized;
#if defined(KERNEL_ARCH_ARM64)
		const KernelSerialStatus mappingStatus = VerifyArm64UartMapping();
		if (mappingStatus != KernelSerialStatus::Success)
			return mappingStatus;
		if (Arm64UartInterruptSource.IdentityKind == KernelSerialInterruptIdentityKind::NotDescribed)
			return KernelSerialStatus::InterruptUnavailable;
		UINTN vector = 0;
		Kernel::System::Interrupts::InterruptSourceDescriptor source{};
		BOOLEAN enabled = FALSE;
		if (!Kernel::System::Interrupts::InterruptDispatcher::FindVectorForHardwareSource(
			Arm64UartInterruptSource.HardwareId, &vector) ||
			!Kernel::System::Interrupts::InterruptDispatcher::GetSourceDescriptor(vector, &source) ||
			source.Delivery != Kernel::System::Interrupts::InterruptDeliveryType::GicSpi ||
			Kernel::System::Interrupts::InterruptArchitecture::QueryInterruptSource(
				Arm64UartInterruptSource.HardwareId, &enabled) !=
				Kernel::System::Interrupts::InterruptArchitectureStatus::Success || !enabled)
			return KernelSerialStatus::InterruptUnavailable;
		if (!ReceivePollingPaused)
			return KernelSerialStatus::InvalidExecutionContext;
		KernelSerialReceiveInterruptState state{};
		const KernelSerialStatus stateStatus = GetReceiveInterruptState(&state);
		if (stateStatus != KernelSerialStatus::Success)
			return stateStatus;
		if (!state.ReceiveFifoEmpty || (state.MaskedStatus & UartReceiveInterruptMask) != 0 ||
			(state.SupportedMask & UartReceiveInterruptMask) == 0)
			return KernelSerialStatus::DeviceError;
		if (Kernel::Memory::CacheMaintenance::DataMemoryBarrier() !=
			Kernel::Memory::CacheMaintenanceStatus::Success)
			return KernelSerialStatus::DeviceError;
		Arm64UartRegisters[UartInterruptMaskRegister / sizeof(UINT32)] |=
			UartReceiveInterruptMask;
		return Kernel::Memory::CacheMaintenance::DataMemoryBarrier() ==
			Kernel::Memory::CacheMaintenanceStatus::Success
			? KernelSerialStatus::Success : KernelSerialStatus::DeviceError;
#else
		return KernelSerialStatus::InterruptUnavailable;
#endif
	}

	KernelSerialStatus KernelSerial::DisableReceiveInterrupts()
	{
		if (!IsSerialInitialized)
			return KernelSerialStatus::NotInitialized;
#if defined(KERNEL_ARCH_X64)
		return X64UartAvailable ? KernelSerialStatus::Success : KernelSerialStatus::UnsupportedDevice;
#elif defined(KERNEL_ARCH_ARM64)
		const KernelSerialStatus mappingStatus = VerifyArm64UartMapping();
		if (mappingStatus != KernelSerialStatus::Success)
			return mappingStatus;
		if (Kernel::Memory::CacheMaintenance::DataMemoryBarrier() !=
			Kernel::Memory::CacheMaintenanceStatus::Success)
			return KernelSerialStatus::DeviceError;
		Arm64UartRegisters[UartInterruptMaskRegister / sizeof(UINT32)] &=
			~UartReceiveInterruptMask;
		return Kernel::Memory::CacheMaintenance::DataMemoryBarrier() ==
			Kernel::Memory::CacheMaintenanceStatus::Success
			? KernelSerialStatus::Success : KernelSerialStatus::DeviceError;
#else
		return KernelSerialStatus::ReceiveUnavailable;
#endif
	}

	KernelSerialStatus KernelSerial::GetReceiveInterruptSource(KernelSerialInterruptSource* source)
	{
		if (source == nullptr)
			return KernelSerialStatus::InvalidParameters;
		*source = {};
		if (!IsSerialInitialized)
			return KernelSerialStatus::NotInitialized;
#if defined(KERNEL_ARCH_ARM64)
		const KernelSerialStatus mappingStatus = VerifyArm64UartMapping();
		if (mappingStatus != KernelSerialStatus::Success)
			return mappingStatus;
		if (Arm64UartInterruptSource.IdentityKind == KernelSerialInterruptIdentityKind::NotDescribed)
			return KernelSerialStatus::InterruptUnavailable;
		*source = Arm64UartInterruptSource;
		return KernelSerialStatus::Success;
#else
		return KernelSerialStatus::InterruptUnavailable;
#endif
	}

	KernelSerialStatus KernelSerial::GetReceiveInterruptState(KernelSerialReceiveInterruptState* state)
	{
		if (state == nullptr)
			return KernelSerialStatus::InvalidParameters;
		*state = {};
		if (!IsSerialInitialized || !IsReceiveInitialized)
			return KernelSerialStatus::NotInitialized;
#if defined(KERNEL_ARCH_ARM64)
		const KernelSerialStatus mappingStatus = VerifyArm64UartMapping();
		if (mappingStatus != KernelSerialStatus::Success)
			return mappingStatus;
		if (Kernel::Memory::CacheMaintenance::DataMemoryBarrier() !=
			Kernel::Memory::CacheMaintenanceStatus::Success)
			return KernelSerialStatus::DeviceError;
		state->SupportedMask = UartSupportedInterruptMask;
		state->Mask = Arm64UartRegisters[UartInterruptMaskRegister / sizeof(UINT32)];
		state->RawStatus = Arm64UartRegisters[UartRawInterruptStatusRegister / sizeof(UINT32)];
		state->MaskedStatus = Arm64UartRegisters[UartMaskedInterruptStatusRegister / sizeof(UINT32)];
		state->ReceiveFifoEmpty =
			(Arm64UartRegisters[UartFlagRegister / sizeof(UINT32)] & UartReceiveFifoEmpty) != 0;
		return Kernel::Memory::CacheMaintenance::DataMemoryBarrier() ==
			Kernel::Memory::CacheMaintenanceStatus::Success
			? KernelSerialStatus::Success : KernelSerialStatus::DeviceError;
#else
		return KernelSerialStatus::InterruptUnavailable;
#endif
	}

	KernelSerialStatus KernelSerial::ClearReceiveInterruptConditions()
	{
		if (!IsSerialInitialized || !IsReceiveInitialized)
			return KernelSerialStatus::NotInitialized;
#if defined(KERNEL_ARCH_ARM64)
		if (!ReceivePollingPaused)
			return KernelSerialStatus::InvalidExecutionContext;
		const KernelSerialStatus mappingStatus = VerifyArm64UartMapping();
		if (mappingStatus != KernelSerialStatus::Success)
			return mappingStatus;
		if ((Arm64UartRegisters[UartFlagRegister / sizeof(UINT32)] & UartReceiveFifoEmpty) == 0)
			return KernelSerialStatus::DeviceError;
		if (Kernel::Memory::CacheMaintenance::DataMemoryBarrier() !=
			Kernel::Memory::CacheMaintenanceStatus::Success)
			return KernelSerialStatus::DeviceError;
		Arm64UartRegisters[UartInterruptClearRegister / sizeof(UINT32)] =
			UartReceiveInterruptMask | UartReceiveTimeoutInterruptMask;
		return Kernel::Memory::CacheMaintenance::DataMemoryBarrier() ==
			Kernel::Memory::CacheMaintenanceStatus::Success
			? KernelSerialStatus::Success : KernelSerialStatus::DeviceError;
#else
		return KernelSerialStatus::InterruptUnavailable;
#endif
	}

	KernelSerialStatus KernelSerial::ReadByteForReceiveInterrupt(UINT8* value, UINT8* errorFlags,
		UINT32* rawStatus, UINT32* maskedStatus, BOOLEAN* receiveFifoEmpty)
	{
		if (value == nullptr || errorFlags == nullptr || rawStatus == nullptr ||
			maskedStatus == nullptr || receiveFifoEmpty == nullptr)
			return KernelSerialStatus::InvalidParameters;
		*value = 0;
		*errorFlags = 0;
		*rawStatus = 0;
		*maskedStatus = 0;
		*receiveFifoEmpty = FALSE;
		if (!IsSerialInitialized || !IsReceiveInitialized)
			return KernelSerialStatus::NotInitialized;
#if defined(KERNEL_ARCH_ARM64)
		if (!ReceivePollingPaused)
			return KernelSerialStatus::InvalidExecutionContext;
		if (!HasValidatedArm64UartMappingForInterrupt())
			return KernelSerialStatus::DeviceNotMapped;
		if (Kernel::Memory::CacheMaintenance::DataMemoryBarrier() !=
			Kernel::Memory::CacheMaintenanceStatus::Success)
			return KernelSerialStatus::DeviceError;
		*rawStatus = Arm64UartRegisters[UartRawInterruptStatusRegister / sizeof(UINT32)];
		*maskedStatus = Arm64UartRegisters[UartMaskedInterruptStatusRegister / sizeof(UINT32)];
		if ((*maskedStatus & UartReceiveInterruptMask) == 0 ||
			(Arm64UartRegisters[UartFlagRegister / sizeof(UINT32)] & UartReceiveFifoEmpty) != 0)
		{
			*receiveFifoEmpty =
				(Arm64UartRegisters[UartFlagRegister / sizeof(UINT32)] & UartReceiveFifoEmpty) != 0;
			return KernelSerialStatus::ReceiveBufferEmpty;
		}
		const UINT32 data = Arm64UartRegisters[UartDataRegister / sizeof(UINT32)];
		const UINT32 receiveStatus = Arm64UartRegisters[UartReceiveStatusRegister / sizeof(UINT32)] & 0xFu;
		*value = static_cast<UINT8>(data & 0xFFu);
		*errorFlags = DecodePl011ReceiveErrors(data, receiveStatus);
		if (*errorFlags != 0)
			Arm64UartRegisters[UartReceiveStatusRegister / sizeof(UINT32)] = 0;
		Arm64UartRegisters[UartInterruptClearRegister / sizeof(UINT32)] =
			UartReceiveInterruptMask | UartReceiveTimeoutInterruptMask;
		*receiveFifoEmpty =
			(Arm64UartRegisters[UartFlagRegister / sizeof(UINT32)] & UartReceiveFifoEmpty) != 0;
		if (Kernel::Memory::CacheMaintenance::DataMemoryBarrier() !=
			Kernel::Memory::CacheMaintenanceStatus::Success)
			return KernelSerialStatus::DeviceError;
		return *errorFlags == 0 ? KernelSerialStatus::Success : KernelSerialStatus::ReceiveError;
#else
		return KernelSerialStatus::InterruptUnavailable;
#endif
	}

	KernelSerialStatus KernelSerial::IsReceiveInterruptSourceCleared(BOOLEAN* cleared)
	{
		if (cleared == nullptr)
			return KernelSerialStatus::InvalidParameters;
		*cleared = FALSE;
		if (!IsSerialInitialized || !IsReceiveInitialized)
			return KernelSerialStatus::NotInitialized;
#if defined(KERNEL_ARCH_ARM64)
		if (!HasValidatedArm64UartMappingForInterrupt())
			return KernelSerialStatus::DeviceNotMapped;
		if (Kernel::Memory::CacheMaintenance::DataMemoryBarrier() !=
			Kernel::Memory::CacheMaintenanceStatus::Success)
			return KernelSerialStatus::DeviceError;
		const UINT32 rawStatus =
			Arm64UartRegisters[UartRawInterruptStatusRegister / sizeof(UINT32)];
		const UINT32 maskedStatus =
			Arm64UartRegisters[UartMaskedInterruptStatusRegister / sizeof(UINT32)];
		const BOOLEAN fifoEmpty =
			(Arm64UartRegisters[UartFlagRegister / sizeof(UINT32)] & UartReceiveFifoEmpty) != 0;
		*cleared = fifoEmpty && (rawStatus & UartReceiveInterruptMask) == 0 &&
			(maskedStatus & UartReceiveInterruptMask) == 0;
		return KernelSerialStatus::Success;
#else
		return KernelSerialStatus::InterruptUnavailable;
#endif
	}

	KernelSerialStatus KernelSerial::RestoreReceiveInterruptEnableState(BOOLEAN enabled)
	{
		return enabled ? EnableReceiveInterrupts() : DisableReceiveInterrupts();
	}

	KernelSerialStatus KernelSerial::FlushReceiveBuffer()
	{
		if (!IsSerialInitialized || !IsReceiveInitialized)
			return KernelSerialStatus::NotInitialized;
		Kernel::System::Synchronization::ScopedIrqSpinLock lock(ReceiveBufferLock);
		if (!lock.Acquired())
			return KernelSerialStatus::DeviceError;
		ReceiveBufferReadIndex = ReceiveBufferWriteIndex;
		ReceiveBufferCount = 0;
		return KernelSerialStatus::Success;
	}

	KernelSerialStatus KernelSerial::GetCapabilities(KernelSerialCapabilities* capabilities)
	{
		if (capabilities == nullptr)
			return KernelSerialStatus::InvalidParameters;
		*capabilities = {};
		capabilities->ReceiveFifoCapacity = KernelSerialUnknownFifoCapacity;
		capabilities->TransmitFifoCapacity = KernelSerialUnknownFifoCapacity;
		if (!IsSerialInitialized)
			return KernelSerialStatus::NotInitialized;
#if defined(KERNEL_ARCH_X64)
		if (!X64UartAvailable)
			return KernelSerialStatus::UnsupportedDevice;
		capabilities->TransmitSupported = TRUE;
		capabilities->ReceiveSupported = TRUE;
		capabilities->ReceiveEnabled = IsReceiveInitialized;
		capabilities->ReceiveInterruptSupported = TRUE;
		capabilities->TransmitInterruptSupported = TRUE;
		capabilities->ConfigurableBaudRateSupported = TRUE;
		capabilities->PollingSupported = TRUE;
		return KernelSerialStatus::Success;
#elif defined(KERNEL_ARCH_ARM64)
		const KernelSerialStatus mappingStatus = VerifyArm64UartMapping();
		if (mappingStatus != KernelSerialStatus::Success)
			return mappingStatus;
		capabilities->TransmitSupported = TRUE;
		capabilities->ReceiveSupported = TRUE;
		capabilities->ReceiveEnabled = IsReceiveInitialized;
		capabilities->ReceiveInterruptSupported =
			Arm64UartInterruptSource.IdentityKind != KernelSerialInterruptIdentityKind::NotDescribed;
		capabilities->ReceiveInterruptEnabled =
			(Arm64UartRegisters[UartInterruptMaskRegister / sizeof(UINT32)] &
				UartReceiveInterruptMask) != 0;
		capabilities->ConfigurableBaudRateSupported = TRUE;
		capabilities->PollingSupported = TRUE;
		return KernelSerialStatus::Success;
#else
		return KernelSerialStatus::ReceiveUnavailable;
#endif
	}

	KernelSerialStatus KernelSerial::GetStatistics(KernelSerialStatistics* statistics)
	{
		if (statistics == nullptr)
			return KernelSerialStatus::InvalidParameters;
		*statistics = {};
		if (!IsSerialInitialized)
			return KernelSerialStatus::NotInitialized;
#if defined(KERNEL_ARCH_X64)
		if (!X64UartAvailable)
			return KernelSerialStatus::UnsupportedDevice;
#elif defined(KERNEL_ARCH_ARM64)
		const KernelSerialStatus mappingStatus = VerifyArm64UartMapping();
		if (mappingStatus != KernelSerialStatus::Success)
			return mappingStatus;
#else
		return KernelSerialStatus::ReceiveUnavailable;
#endif
		if (!IsReceiveInitialized)
			return KernelSerialStatus::NotInitialized;
		Kernel::System::Synchronization::ScopedIrqSpinLock lock(ReceiveBufferLock);
		if (!lock.Acquired())
			return KernelSerialStatus::DeviceError;
		*statistics = ReceiveStatistics;
		return KernelSerialStatus::Success;
	}

	KernelSerialStatus KernelSerial::InitializeEarly(const Kernel::System::Boot::BootInformation* bootInformation)
	{
		if (IsSerialInitialized)
			return KernelSerialStatus::AlreadyInitialized;

#if defined(KERNEL_ARCH_ARM64)
		return ConfigureArm64Uart(bootInformation, FALSE);
#else
		(void)bootInformation;
		return KernelSerialStatus::UnsupportedDevice;
#endif
	}

	KernelSerialStatus KernelSerial::Initialize(const Kernel::System::Boot::BootInformation* bootInformation)
	{
		if (IsSerialInitialized)
		{
#if defined(KERNEL_ARCH_ARM64)
			const KernelSerialStatus mappingStatus = VerifyArm64UartMapping();
			if (mappingStatus != KernelSerialStatus::Success)
			{
				Arm64UartRegisters = nullptr;
				Arm64UartPhysicalAddress = 0;
				Arm64UartRegionSize = 0;
				IsReceiveInitialized = FALSE;
				IsSerialInitialized = FALSE;
				return mappingStatus;
			}
#endif
			return KernelSerialStatus::AlreadyInitialized;
		}

#if defined(KERNEL_ARCH_X64)
		(void)bootInformation;
		X64UartAvailable = KernelSerialX64Initialize() != 0;
		IsSerialInitialized = TRUE;
		return KernelSerialStatus::Success;
#elif defined(KERNEL_ARCH_ARM64)
		return ConfigureArm64Uart(bootInformation, TRUE);
#else
		(void)bootInformation;
		return KernelSerialStatus::UnsupportedDevice;
#endif
	}

	KernelSerialStatus KernelSerial::Write(const CHAR8* text, UINTN length)
	{
		if (!IsSerialInitialized)
			return KernelSerialStatus::NotInitialized;
		if (text == nullptr && length != 0)
			return KernelSerialStatus::InvalidParameters;

#if defined(KERNEL_ARCH_X64)
		for (UINTN index = 0; index < length; ++index)
		{
			if (KernelSerialX64WriteByte(static_cast<UINT8>(text[index])) == 0)
				return KernelSerialStatus::TransmitTimeout;
			RecordTransmittedByte();
		}
		return KernelSerialStatus::Success;
#elif defined(KERNEL_ARCH_ARM64)
		for (UINTN index = 0; index < length; ++index)
		{
			if (Kernel::Memory::CacheMaintenance::DataMemoryBarrier() !=
				Kernel::Memory::CacheMaintenanceStatus::Success)
				return KernelSerialStatus::DeviceError;
			UINTN pollCount = 0;
			while ((Arm64UartRegisters[UartFlagRegister / sizeof(UINT32)] & UartTransmitFifoFull) != 0)
				if (++pollCount == UartTransmitPollLimit)
					return KernelSerialStatus::TransmitTimeout;
			Arm64UartRegisters[UartDataRegister / sizeof(UINT32)] =
				static_cast<UINT8>(text[index]);
			RecordTransmittedByte();
			if (Kernel::Memory::CacheMaintenance::DataMemoryBarrier() !=
				Kernel::Memory::CacheMaintenanceStatus::Success)
				return KernelSerialStatus::DeviceError;
		}
		return KernelSerialStatus::Success;
#else
		(void)text;
		(void)length;
		return KernelSerialStatus::UnsupportedDevice;
#endif
	}

	BOOLEAN KernelSerial::IsInitialized()
	{
		return IsSerialInitialized;
	}
}
