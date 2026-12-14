#include <System/IO/KernelSerial.h>
#include <System/Boot/DeviceTree.h>
#include <System/Memory/PageAllocator.h>
#include <System/Memory/VirtualMemoryManager.h>
#include <System/Synchronization/IrqSpinLock.h>

#if defined(KERNEL_ARCH_X64)
extern "C" UINT32 CDECL KernelSerialX64Initialize();
extern "C" UINT32 CDECL KernelSerialX64WriteByte(UINT8 value);
extern "C" UINT32 CDECL KernelSerialX64TryReadByte(UINT8* value, UINT8* errorFlags);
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
#if defined(KERNEL_ARCH_X64)
	BOOLEAN X64UartAvailable = FALSE;
#endif

	void AddSaturated(UINT64& value, UINT64 amount)
	{
		const UINT64 maximum = ~static_cast<UINT64>(0);
		value = amount > maximum - value ? maximum : value + amount;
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
	constexpr UINT64 UartMinimumRegionSize = UartInterruptMaskRegister + sizeof(UINT32);
	constexpr UINT32 UartTransmitFifoFull = 1u << 5;
	constexpr UINT32 UartReceiveFifoEmpty = 1u << 4;
	constexpr UINT32 UartEnable = 1u << 0;
	constexpr UINT32 UartTransmitEnable = 1u << 8;
	constexpr UINT32 UartReceiveEnable = 1u << 9;
	constexpr UINTN UartTransmitPollLimit = 1000000;
	volatile UINT32* Arm64UartRegisters = nullptr;
	UINT64 Arm64UartPhysicalAddress = 0;
	UINT64 Arm64UartRegionSize = 0;

	struct UartRegion
	{
		UINT64 BaseAddress;
		UINT64 Size;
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

			const UINT8* gas = table + 40;
			const UINT64 baseAddress = ReadAcpi64(gas + 4);
			if (gas[0] != 0 || (gas[1] != 0 && gas[1] != 32) || gas[2] != 0 ||
				(gas[3] != 0 && gas[3] != 3) || baseAddress == 0 || (baseAddress & 3) != 0 ||
				baseAddress > static_cast<UINT64>(static_cast<UINTN>(-1)) - (UartMinimumRegionSize - 1))
				return FALSE;

			*region = { baseAddress, UartMinimumRegionSize };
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
			*uartRegion = { deviceTreeUart.BaseAddress, deviceTreeUart.Size };
		else if (!FindAcpiPl011Region(bootInformation->AcpiRootPointer, uartRegion))
			return Kernel::System::KernelSerialStatus::UnsupportedDevice;

		if ((uartRegion->BaseAddress & (sizeof(UINT32) - 1)) != 0 ||
			uartRegion->Size < UartMinimumRegionSize ||
			uartRegion->BaseAddress > static_cast<UINT64>(static_cast<UINTN>(-1)) -
				(uartRegion->Size - 1))
			return Kernel::System::KernelSerialStatus::UnsupportedDevice;
		return Kernel::System::KernelSerialStatus::Success;
	}

	Kernel::System::KernelSerialStatus VerifyArm64UartMapping()
	{
		if (Arm64UartRegisters == nullptr || Arm64UartRegionSize < UartMinimumRegionSize ||
			Arm64UartPhysicalAddress > static_cast<UINT64>(static_cast<UINTN>(-1)) -
				(UartMinimumRegionSize - 1))
			return Kernel::System::KernelSerialStatus::DeviceNotMapped;

		constexpr UINT64 registerOffsets[] = {
			UartDataRegister, UartReceiveStatusRegister, UartFlagRegister,
			UartControlRegister, UartInterruptMaskRegister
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
		Arm64UartRegisters = reinterpret_cast<volatile UINT32*>(static_cast<UINTN>(uartRegion.BaseAddress));
		if (requireKernelMapping && VerifyArm64UartMapping() != Kernel::System::KernelSerialStatus::Success)
		{
			Arm64UartRegisters = nullptr;
			Arm64UartPhysicalAddress = 0;
			Arm64UartRegionSize = 0;
			return Kernel::System::KernelSerialStatus::DeviceNotMapped;
		}
		if (Kernel::Memory::CacheMaintenance::DataMemoryBarrier() !=
			Kernel::Memory::CacheMaintenanceStatus::Success)
		{
			Arm64UartRegisters = nullptr;
			Arm64UartPhysicalAddress = 0;
			Arm64UartRegionSize = 0;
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
			return Kernel::System::KernelSerialStatus::DeviceError;
		}
		IsSerialInitialized = TRUE;
		return Kernel::System::KernelSerialStatus::Success;
	}
#endif
}

namespace Kernel::System
{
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
#if defined(KERNEL_ARCH_X64)
		UINT8 hardwareErrors = 0;
		const UINT32 result = KernelSerialX64TryReadByte(value, &hardwareErrors);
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
			UINT8 errors = 0;
			if ((receiveStatus & (1u << 3)) != 0)
				errors |= static_cast<UINT8>(KernelSerialReceiveError::Overrun);
			if ((receiveStatus & (1u << 2)) != 0)
				errors |= static_cast<UINT8>(KernelSerialReceiveError::Break);
			if ((receiveStatus & (1u << 1)) != 0)
				errors |= static_cast<UINT8>(KernelSerialReceiveError::Parity);
			if ((receiveStatus & (1u << 0)) != 0)
				errors |= static_cast<UINT8>(KernelSerialReceiveError::Framing);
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
		UINT8 errors = 0;
		if (((data & (1u << 11)) != 0) || ((receiveStatus & (1u << 3)) != 0))
			errors |= static_cast<UINT8>(KernelSerialReceiveError::Overrun);
		if (((data & (1u << 10)) != 0) || ((receiveStatus & (1u << 2)) != 0))
			errors |= static_cast<UINT8>(KernelSerialReceiveError::Break);
		if (((data & (1u << 9)) != 0) || ((receiveStatus & (1u << 1)) != 0))
			errors |= static_cast<UINT8>(KernelSerialReceiveError::Parity);
		if (((data & (1u << 8)) != 0) || ((receiveStatus & (1u << 0)) != 0))
			errors |= static_cast<UINT8>(KernelSerialReceiveError::Framing);
		*value = static_cast<UINT8>(data & 0xFFu);
		if (errorFlags != nullptr)
			*errorFlags = errors;
		if (errors != 0)
			Arm64UartRegisters[UartReceiveStatusRegister / sizeof(UINT32)] = 0;
		if (Kernel::Memory::CacheMaintenance::DataMemoryBarrier() !=
			Kernel::Memory::CacheMaintenanceStatus::Success)
			return KernelSerialStatus::DeviceError;
		return KernelSerialStatus::Success;
#else
		return KernelSerialStatus::ReceiveUnavailable;
#endif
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
		return KernelSerialStatus::Success;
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
		if (timeoutMilliseconds == 0)
			return Read(buffer, capacity, bytesRead);
		return KernelSerialStatus::ReceiveUnavailable;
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
		return IsSerialInitialized ? KernelSerialStatus::InterruptUnavailable :
			KernelSerialStatus::NotInitialized;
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
		Arm64UartRegisters[UartInterruptMaskRegister / sizeof(UINT32)] = 0;
		return Kernel::Memory::CacheMaintenance::DataMemoryBarrier() ==
			Kernel::Memory::CacheMaintenanceStatus::Success
			? KernelSerialStatus::Success : KernelSerialStatus::DeviceError;
#else
		return KernelSerialStatus::ReceiveUnavailable;
#endif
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
		capabilities->ReceiveInterruptSupported = TRUE;
		capabilities->TransmitInterruptSupported = TRUE;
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
