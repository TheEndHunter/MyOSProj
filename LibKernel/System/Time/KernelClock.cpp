#include <System/Architecture/CpuArchitecture.h>
#include <System/Memory/VirtualMemoryManager.h>
#include <System/Time/KernelClock.h>

namespace
{
	enum class ClockSource : UINT8
	{
		Uninitialized,
		CpuCounter,
		HpetCounter
	};

	constexpr UINTN AcpiHeaderSize = 36;
	constexpr UINTN MaximumAcpiTableSize = 16 * 1024 * 1024;
	constexpr UINT64 HpetCounterOffset = 0xF0;
	constexpr UINT64 HpetConfigurationOffset = 0x10;
	constexpr UINT64 HpetCounterPeriodFemtoMinimum = 1000000;
	constexpr UINT64 HpetCounterPeriodFemtoMaximum = 1000000000;
	constexpr UINT64 FemtoSecondsPerSecond = 1000000000000000ULL;

	ClockSource ActiveClockSource = ClockSource::Uninitialized;
	UINT64 CounterFrequencyHz = 0;
	volatile const UINT64* HpetMainCounter = nullptr;

	UINT32 ReadLittleEndian32(const UINT8* bytes)
	{
		return static_cast<UINT32>(bytes[0]) |
			(static_cast<UINT32>(bytes[1]) << 8) |
			(static_cast<UINT32>(bytes[2]) << 16) |
			(static_cast<UINT32>(bytes[3]) << 24);
	}

	UINT64 ReadLittleEndian64(const UINT8* bytes)
	{
		return static_cast<UINT64>(ReadLittleEndian32(bytes)) |
			(static_cast<UINT64>(ReadLittleEndian32(bytes + 4)) << 32);
	}

	BOOLEAN HasSignature(const UINT8* bytes, const char* signature, UINTN length)
	{
		for (UINTN index = 0; index < length; ++index)
			if (bytes[index] != static_cast<UINT8>(signature[index]))
				return FALSE;
		return TRUE;
	}

	BOOLEAN HasChecksum(const UINT8* bytes, UINTN length)
	{
		UINT8 checksum = 0;
		for (UINTN index = 0; index < length; ++index)
			checksum = static_cast<UINT8>(checksum + bytes[index]);
		return checksum == 0;
	}

	BOOLEAN FindHpetInRoot(UINT64 rootAddress, BOOLEAN isXsdt, UINT64* hpetAddress)
	{
		if (rootAddress == 0 || rootAddress > static_cast<UINT64>(static_cast<UINTN>(-1)))
			return FALSE;
		const auto* root = reinterpret_cast<const UINT8*>(static_cast<UINTN>(rootAddress));
		const UINT32 rootLength = ReadLittleEndian32(root + 4);
		const UINTN pointerSize = isXsdt ? 8 : 4;
		if (!HasSignature(root, isXsdt ? "XSDT" : "RSDT", 4) ||
			rootLength < AcpiHeaderSize || rootLength > MaximumAcpiTableSize ||
			(rootLength - AcpiHeaderSize) % pointerSize != 0 || !HasChecksum(root, rootLength))
			return FALSE;

		const UINT8* entries = root + AcpiHeaderSize;
		for (UINTN offset = 0; offset < rootLength - AcpiHeaderSize; offset += pointerSize)
		{
			const UINT64 tableAddress = isXsdt
				? ReadLittleEndian64(entries + offset)
				: ReadLittleEndian32(entries + offset);
			if (tableAddress == 0 || tableAddress > static_cast<UINT64>(static_cast<UINTN>(-1)))
				continue;
			const auto* table = reinterpret_cast<const UINT8*>(static_cast<UINTN>(tableAddress));
			if (!HasSignature(table, "HPET", 4))
				continue;

			const UINT32 tableLength = ReadLittleEndian32(table + 4);
			if (tableLength < 56 || tableLength > MaximumAcpiTableSize || !HasChecksum(table, tableLength))
				return FALSE;
			const UINT8* address = table + 40;
			const UINT64 baseAddress = ReadLittleEndian64(address + 4);
			const UINT64 maximumAddress = static_cast<UINT64>(static_cast<UINTN>(-1));
			if (address[0] != 0 || (address[1] != 0 && address[1] < 64) ||
				address[2] != 0 || (address[3] != 0 && address[3] != 4) ||
				baseAddress == 0 || (baseAddress & 0xFFF) != 0 ||
				baseAddress > maximumAddress - 0x1000)
				return FALSE;
			*hpetAddress = baseAddress;
			return TRUE;
		}
		return FALSE;
	}

	BOOLEAN FindHpetAddress(UINT64 rsdpAddress, UINT64* hpetAddress)
	{
		if (hpetAddress == nullptr || rsdpAddress == 0 ||
			rsdpAddress > static_cast<UINT64>(static_cast<UINTN>(-1)))
			return FALSE;
		*hpetAddress = 0;
		const auto* rsdp = reinterpret_cast<const UINT8*>(static_cast<UINTN>(rsdpAddress));
		if (!HasSignature(rsdp, "RSD PTR ", 8) || !HasChecksum(rsdp, 20))
			return FALSE;

		const UINT8 revision = rsdp[15];
		if (revision >= 2)
		{
			const UINT32 extendedLength = ReadLittleEndian32(rsdp + 20);
			if (extendedLength < 36 || extendedLength > 4096 || !HasChecksum(rsdp, extendedLength))
				return FALSE;
			const UINT64 xsdtAddress = ReadLittleEndian64(rsdp + 24);
			if (xsdtAddress != 0 && FindHpetInRoot(xsdtAddress, TRUE, hpetAddress))
				return TRUE;
		}
		return FindHpetInRoot(ReadLittleEndian32(rsdp + 16), FALSE, hpetAddress);
	}

	BOOLEAN InitializeHpet(UINT64 physicalBase)
	{
		UINT64 mappedPhysicalAddress = 0;
		if (Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(
			physicalBase + HpetCounterOffset, &mappedPhysicalAddress) !=
			Kernel::Memory::VirtualMemoryStatus::Success ||
			mappedPhysicalAddress != physicalBase + HpetCounterOffset)
			return FALSE;

		auto* const registers = reinterpret_cast<volatile UINT64*>(static_cast<UINTN>(physicalBase));
		const UINT64 capabilities = registers[0];
		const UINT64 periodFemtoSeconds = capabilities >> 32;
		if ((capabilities & (1ULL << 13)) == 0 ||
			periodFemtoSeconds < HpetCounterPeriodFemtoMinimum ||
			periodFemtoSeconds > HpetCounterPeriodFemtoMaximum)
			return FALSE;

		const UINT64 frequencyHz = FemtoSecondsPerSecond / periodFemtoSeconds;
		if (frequencyHz == 0)
			return FALSE;
		const UINT64 configuration = registers[HpetConfigurationOffset / sizeof(UINT64)];
		registers[HpetConfigurationOffset / sizeof(UINT64)] = configuration | 1;
		if ((registers[HpetConfigurationOffset / sizeof(UINT64)] & 1) == 0)
			return FALSE;

		HpetMainCounter = reinterpret_cast<volatile const UINT64*>(
			static_cast<UINTN>(physicalBase + HpetCounterOffset));
		const UINT64 initialTicks = *HpetMainCounter;
		BOOLEAN counterAdvanced = FALSE;
		for (UINTN attempt = 0; attempt < 1000000; ++attempt)
		{
			if (*HpetMainCounter != initialTicks)
			{
				counterAdvanced = TRUE;
				break;
			}
		}
		if (!counterAdvanced)
		{
			HpetMainCounter = nullptr;
			return FALSE;
		}
		CounterFrequencyHz = frequencyHz;
		return TRUE;
	}
}

namespace Kernel::System::Time
{
	MonotonicClockStatus KernelClock::Initialize(
		const Kernel::System::Boot::BootInformation* bootInformation)
	{
		if (ActiveClockSource != ClockSource::Uninitialized)
			return MonotonicClockStatus::AlreadyInitialized;

	#if defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
		UINT64 ticks = 0;
		UINT64 frequencyHz = 0;
		if (Kernel::System::Architecture::CpuArchitecture::ReadMonotonicCounter(
			&ticks, &frequencyHz) == Kernel::System::Architecture::CpuArchitectureStatus::Success &&
			frequencyHz != 0)
		{
			ActiveClockSource = ClockSource::CpuCounter;
			CounterFrequencyHz = frequencyHz;
			return MonotonicClockStatus::Success;
		}
	#endif
	#if defined(KERNEL_ARCH_X64)
		if (MyOS::BootProtocol::IsValidHeader(bootInformation))
		{
			UINT64 hpetAddress = 0;
			if (FindHpetAddress(bootInformation->AcpiRootPointer, &hpetAddress) &&
				InitializeHpet(hpetAddress))
			{
				ActiveClockSource = ClockSource::HpetCounter;
				return MonotonicClockStatus::Success;
			}
		}
	#else
		(void)bootInformation;
	#endif
		return MonotonicClockStatus::UnsupportedArchitecture;
	}

	MonotonicClockStatus KernelClock::ReadMonotonicTicks(UINT64* ticks)
	{
		if (ticks == nullptr)
			return MonotonicClockStatus::InvalidParameters;
		*ticks = 0;

		if (ActiveClockSource == ClockSource::Uninitialized)
			return MonotonicClockStatus::UnsupportedArchitecture;

		if (ActiveClockSource == ClockSource::HpetCounter)
		{
			if (HpetMainCounter == nullptr)
				return MonotonicClockStatus::UnsupportedArchitecture;
			*ticks = *HpetMainCounter;
			return MonotonicClockStatus::Success;
		}

		const Kernel::System::Architecture::CpuArchitectureStatus status =
			Kernel::System::Architecture::CpuArchitecture::ReadMonotonicTicks(ticks);
		if (status == Kernel::System::Architecture::CpuArchitectureStatus::Success)
			return MonotonicClockStatus::Success;
		if (status == Kernel::System::Architecture::CpuArchitectureStatus::InvalidParameters)
			return MonotonicClockStatus::InvalidParameters;
		return MonotonicClockStatus::UnsupportedArchitecture;
	}

	MonotonicClockStatus KernelClock::ReadMonotonicClock(MonotonicClockReading* reading)
	{
		if (reading == nullptr)
			return MonotonicClockStatus::InvalidParameters;
		*reading = {};
		if (ActiveClockSource == ClockSource::Uninitialized)
			return MonotonicClockStatus::UnsupportedArchitecture;

		const MonotonicClockStatus tickStatus = ReadMonotonicTicks(&reading->Ticks);
		if (tickStatus != MonotonicClockStatus::Success)
			return tickStatus;
		reading->FrequencyHz = CounterFrequencyHz;
		return MonotonicClockStatus::Success;
	}

	MonotonicClockStatus KernelClock::ComputeDeadlineTicks(const MonotonicClockReading& reading,
		UINT64 durationMilliseconds, UINT64* deadlineTicks)
	{
		if (deadlineTicks == nullptr)
			return MonotonicClockStatus::InvalidParameters;
		*deadlineTicks = 0;
		if (durationMilliseconds == 0)
		{
			*deadlineTicks = reading.Ticks;
			return MonotonicClockStatus::Success;
		}
		if (reading.FrequencyHz == 0)
			return MonotonicClockStatus::InvalidParameters;

		constexpr UINT64 maximum = ~static_cast<UINT64>(0);
		const UINT64 wholeSeconds = durationMilliseconds / 1000;
		const UINT64 remainingMilliseconds = durationMilliseconds % 1000;
		if (wholeSeconds != 0 && reading.FrequencyHz > maximum / wholeSeconds)
			return MonotonicClockStatus::InvalidParameters;

		UINT64 durationTicks = wholeSeconds * reading.FrequencyHz;
		if (remainingMilliseconds != 0)
		{
			if (reading.FrequencyHz > maximum / remainingMilliseconds)
				return MonotonicClockStatus::InvalidParameters;
			const UINT64 fractionalProduct = remainingMilliseconds * reading.FrequencyHz;
			const UINT64 fractionalTicks = fractionalProduct / 1000 +
				(fractionalProduct % 1000 != 0 ? 1 : 0);
			if (durationTicks > maximum - fractionalTicks)
				return MonotonicClockStatus::InvalidParameters;
			durationTicks += fractionalTicks;
		}
		if (durationTicks == 0)
			durationTicks = 1;
		if (reading.Ticks > maximum - durationTicks)
			return MonotonicClockStatus::InvalidParameters;
		*deadlineTicks = reading.Ticks + durationTicks;
		return MonotonicClockStatus::Success;
	}
}