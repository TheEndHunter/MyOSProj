#include <System/IO/KernelSerial.h>
#include <System/Boot/DeviceTree.h>
#include <System/Memory/VirtualMemoryManager.h>

#if defined(KERNEL_ARCH_X64)
extern "C" void CDECL KernelSerialX64Initialize();
extern "C" UINT32 CDECL KernelSerialX64WriteByte(UINT8 value);
#endif

namespace
{
	BOOLEAN IsSerialInitialized = FALSE;

#if defined(KERNEL_ARCH_ARM64)
	constexpr UINT64 UartDataRegister = 0x00;
	constexpr UINT64 UartFlagRegister = 0x18;
	constexpr UINT64 UartControlRegister = 0x30;
	constexpr UINT32 UartTransmitFifoFull = 1u << 5;
	constexpr UINT32 UartEnable = 1u << 0;
	constexpr UINT32 UartTransmitEnable = 1u << 8;
	constexpr UINTN UartTransmitPollLimit = 1000000;
	volatile UINT32* Arm64UartRegisters = nullptr;
	UINT64 Arm64UartPhysicalAddress = 0;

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
				baseAddress > static_cast<UINT64>(static_cast<UINTN>(-1)) - UartControlRegister)
				return FALSE;

			*region = { baseAddress, UartControlRegister + sizeof(UINT32) };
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

		if ((uartRegion->BaseAddress & (sizeof(UINT32) - 1)) != 0 || uartRegion->Size < UartControlRegister + sizeof(UINT32) ||
			uartRegion->BaseAddress > static_cast<UINT64>(static_cast<UINTN>(-1)) - UartControlRegister)
			return Kernel::System::KernelSerialStatus::UnsupportedDevice;
		return Kernel::System::KernelSerialStatus::Success;
	}

	Kernel::System::KernelSerialStatus VerifyArm64UartMapping()
	{
		UINT64 mappedPhysicalAddress = 0;
		UINT64 mappedControlAddress = 0;
		if (Arm64UartRegisters == nullptr ||
			Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(
				Arm64UartPhysicalAddress, &mappedPhysicalAddress) != Kernel::Memory::VirtualMemoryStatus::Success ||
			mappedPhysicalAddress != Arm64UartPhysicalAddress ||
			Kernel::Memory::VirtualMemoryManager::TranslateKernelAddress(
				Arm64UartPhysicalAddress + UartControlRegister, &mappedControlAddress) !=
				Kernel::Memory::VirtualMemoryStatus::Success ||
			mappedControlAddress != Arm64UartPhysicalAddress + UartControlRegister)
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
		Arm64UartRegisters = reinterpret_cast<volatile UINT32*>(static_cast<UINTN>(uartRegion.BaseAddress));
		if (requireKernelMapping && VerifyArm64UartMapping() != Kernel::System::KernelSerialStatus::Success)
		{
			Arm64UartRegisters = nullptr;
			Arm64UartPhysicalAddress = 0;
			return Kernel::System::KernelSerialStatus::DeviceNotMapped;
		}
		Arm64UartRegisters[UartControlRegister / sizeof(UINT32)] |= UartEnable | UartTransmitEnable;
		IsSerialInitialized = TRUE;
		return Kernel::System::KernelSerialStatus::Success;
	}
#endif
}

namespace Kernel::System
{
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
				IsSerialInitialized = FALSE;
				return mappingStatus;
			}
#endif
			return KernelSerialStatus::AlreadyInitialized;
		}

#if defined(KERNEL_ARCH_X64)
		(void)bootInformation;
		KernelSerialX64Initialize();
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
			if (KernelSerialX64WriteByte(static_cast<UINT8>(text[index])) == 0)
				return KernelSerialStatus::TransmitTimeout;
		return KernelSerialStatus::Success;
#elif defined(KERNEL_ARCH_ARM64)
		for (UINTN index = 0; index < length; ++index)
		{
			UINTN pollCount = 0;
			while ((Arm64UartRegisters[UartFlagRegister / sizeof(UINT32)] & UartTransmitFifoFull) != 0)
				if (++pollCount == UartTransmitPollLimit)
					return KernelSerialStatus::TransmitTimeout;
			Arm64UartRegisters[UartDataRegister / sizeof(UINT32)] =
				static_cast<UINT8>(text[index]);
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
