#include <System/Boot/AcpiMadt.h>

namespace
{
	using Kernel::System::Boot::AcpiGicV3Region;
	using Kernel::System::Boot::AcpiGicRegion;
	using Kernel::System::Boot::AcpiGicVersion;
	using Kernel::System::Boot::AcpiIoApicConfiguration;
	using Kernel::System::Boot::AcpiIoApicDescriptor;
	using Kernel::System::Boot::AcpiInterruptSourceOverride;
	using Kernel::System::Boot::AcpiMadtStatus;
	using Kernel::System::Boot::BootInformation;
	using Kernel::System::Boot::MemoryRegion;
	using Kernel::System::Boot::MemoryRegionType;

	constexpr UINT64 PageSize = 4096;
	constexpr UINTN AcpiHeaderSize = 36;
	constexpr UINTN MadtHeaderSize = 44;
	constexpr UINTN FadtIapcBootArchOffset = 109;
	constexpr UINTN FadtIapcBootArchSize = sizeof(UINT16);
	constexpr UINTN MaximumAcpiTableSize = 16 * 1024 * 1024;
	constexpr UINTN MaximumRsdpSize = 4096;
	constexpr UINT64 MaximumBootMemoryRegions = 65536;
	constexpr UINT64 GicDistributorSize = 0x10000;
	constexpr UINT64 GicCpuInterfaceSize = 0x1000;
	constexpr UINT64 GicRedistributorFrameSize = 0x20000;

	UINT32 ReadLittleEndian32(const UINT8* bytes)
	{
		return static_cast<UINT32>(bytes[0]) |
			(static_cast<UINT32>(bytes[1]) << 8) |
			(static_cast<UINT32>(bytes[2]) << 16) |
			(static_cast<UINT32>(bytes[3]) << 24);
	}

	UINT16 ReadLittleEndian16(const UINT8* bytes)
	{
		return static_cast<UINT16>(bytes[0]) |
			(static_cast<UINT16>(bytes[1]) << 8);
	}

	UINT64 ReadLittleEndian64(const UINT8* bytes)
	{
		return static_cast<UINT64>(ReadLittleEndian32(bytes)) |
			(static_cast<UINT64>(ReadLittleEndian32(bytes + 4)) << 32);
	}

	BOOLEAN HasSignature(const UINT8* bytes, const CHAR8* signature, UINTN length)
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

	BOOLEAN IsAcpiRange(const BootInformation& bootInformation, UINT64 address, UINT64 size)
	{
		const UINT64 maximumAddress = static_cast<UINT64>(static_cast<UINTN>(-1));
		if (address == 0 || size == 0 || address > maximumAddress || size > maximumAddress - address ||
			bootInformation.MemoryRegionCount > MaximumBootMemoryRegions ||
			bootInformation.MemoryMapAddress > maximumAddress)
			return FALSE;

		const auto* regions = reinterpret_cast<const MemoryRegion*>(
			static_cast<UINTN>(bootInformation.MemoryMapAddress));
		for (UINT64 index = 0; index < bootInformation.MemoryRegionCount; ++index)
		{
			const auto& region = regions[index];
			if (region.Type != MemoryRegionType::AcpiTables &&
				region.Type != MemoryRegionType::AcpiNonVolatile)
				continue;
			if (region.PageCount > maximumAddress / PageSize)
				continue;

			const UINT64 regionSize = region.PageCount * PageSize;
			if (region.BaseAddress > maximumAddress - regionSize || address < region.BaseAddress)
				continue;
			const UINT64 offset = address - region.BaseAddress;
			if (offset <= regionSize && size <= regionSize - offset)
				return TRUE;
		}
		return FALSE;
	}

	enum class AcpiTableSearchResult : UINT8
	{
		Found,
		NotFound,
		Invalid
	};

	AcpiTableSearchResult FindAcpiTableInRoot(const BootInformation& bootInformation,
		UINT64 rootAddress, BOOLEAN isXsdt, const CHAR8* signature,
		UINTN minimumTableSize, UINT64* tableAddress)
	{
		if (!IsAcpiRange(bootInformation, rootAddress, AcpiHeaderSize))
			return AcpiTableSearchResult::Invalid;

		const auto* root = reinterpret_cast<const UINT8*>(static_cast<UINTN>(rootAddress));
		const UINT32 rootLength = ReadLittleEndian32(root + 4);
		const UINTN pointerSize = isXsdt ? 8 : 4;
		if (!HasSignature(root, isXsdt ? u8"XSDT" : u8"RSDT", 4) ||
			rootLength < AcpiHeaderSize || rootLength > MaximumAcpiTableSize ||
			(rootLength - AcpiHeaderSize) % pointerSize != 0 ||
			!IsAcpiRange(bootInformation, rootAddress, rootLength) || !HasChecksum(root, rootLength))
			return AcpiTableSearchResult::Invalid;

		for (UINTN offset = AcpiHeaderSize; offset < rootLength; offset += pointerSize)
		{
			const UINT64 entryAddress = isXsdt
				? ReadLittleEndian64(root + offset)
				: ReadLittleEndian32(root + offset);
			if (!IsAcpiRange(bootInformation, entryAddress, 4))
				return AcpiTableSearchResult::Invalid;

			const auto* table = reinterpret_cast<const UINT8*>(static_cast<UINTN>(entryAddress));
			if (!HasSignature(table, signature, 4))
				continue;

			if (!IsAcpiRange(bootInformation, entryAddress, 8))
				return AcpiTableSearchResult::Invalid;
			const UINT32 tableLength = ReadLittleEndian32(table + 4);
			if (tableLength < minimumTableSize || tableLength > MaximumAcpiTableSize ||
				!IsAcpiRange(bootInformation, entryAddress, tableLength) || !HasChecksum(table, tableLength))
				return AcpiTableSearchResult::Invalid;
			*tableAddress = entryAddress;
			return AcpiTableSearchResult::Found;
		}
		return AcpiTableSearchResult::NotFound;
	}

	Kernel::System::Boot::AcpiMadtStatus FindAcpiTableAddress(
		const BootInformation* bootInformation, const CHAR8* signature,
		UINTN minimumTableSize, UINT64* tableAddress)
	{
		if (bootInformation == nullptr || signature == nullptr || tableAddress == nullptr)
			return AcpiMadtStatus::InvalidParameters;
		if (!IsAcpiRange(*bootInformation, bootInformation->AcpiRootPointer, 20))
			return AcpiMadtStatus::AcpiUnavailable;

		const auto* rsdp = reinterpret_cast<const UINT8*>(
			static_cast<UINTN>(bootInformation->AcpiRootPointer));
		if (!HasSignature(rsdp, u8"RSD PTR ", 8) || !HasChecksum(rsdp, 20))
			return AcpiMadtStatus::InvalidTable;

		if (rsdp[15] >= 2)
		{
			if (!IsAcpiRange(*bootInformation, bootInformation->AcpiRootPointer, 24))
				return AcpiMadtStatus::InvalidTable;
			const UINT32 rsdpLength = ReadLittleEndian32(rsdp + 20);
			if (rsdpLength < 36 || rsdpLength > MaximumRsdpSize ||
				!IsAcpiRange(*bootInformation, bootInformation->AcpiRootPointer, rsdpLength) ||
				!HasChecksum(rsdp, rsdpLength))
				return AcpiMadtStatus::InvalidTable;

			const UINT64 xsdtAddress = ReadLittleEndian64(rsdp + 24);
			if (xsdtAddress != 0)
			{
				const AcpiTableSearchResult result = FindAcpiTableInRoot(*bootInformation,
					xsdtAddress, TRUE, signature, minimumTableSize, tableAddress);
				if (result == AcpiTableSearchResult::Found)
					return AcpiMadtStatus::Success;
				if (result == AcpiTableSearchResult::Invalid)
					return AcpiMadtStatus::InvalidTable;
			}
		}

		const UINT64 rsdtAddress = ReadLittleEndian32(rsdp + 16);
		const AcpiTableSearchResult result = FindAcpiTableInRoot(*bootInformation,
			rsdtAddress, FALSE, signature, minimumTableSize, tableAddress);
		return result == AcpiTableSearchResult::Found ? AcpiMadtStatus::Success
			: result == AcpiTableSearchResult::Invalid ? AcpiMadtStatus::InvalidTable
			: AcpiMadtStatus::NotFound;
	}
}

Kernel::System::Boot::AcpiMadtStatus Kernel::System::Boot::FindAcpiMadt(
	const BootInformation* bootInformation, UINT64* madtAddress)
{
	if (bootInformation == nullptr || madtAddress == nullptr)
		return AcpiMadtStatus::InvalidParameters;
	return FindAcpiTableAddress(bootInformation, u8"APIC", MadtHeaderSize, madtAddress);
}

Kernel::System::Boot::AcpiMadtStatus Kernel::System::Boot::FindAcpiFadtCmosRtcPresence(
	const BootInformation* bootInformation, BOOLEAN* cmosRtcDeclaredPresent)
{
	if (cmosRtcDeclaredPresent == nullptr)
		return AcpiMadtStatus::InvalidParameters;

	UINT64 fadtAddress = 0;
	const AcpiMadtStatus findStatus = FindAcpiTableAddress(
		bootInformation, u8"FACP", AcpiHeaderSize, &fadtAddress);
	if (findStatus != AcpiMadtStatus::Success)
		return findStatus;

	const auto* fadt = reinterpret_cast<const UINT8*>(static_cast<UINTN>(fadtAddress));
	if (fadt[8] < 2)
		return AcpiMadtStatus::UnsupportedRevision;
	const UINT32 fadtLength = ReadLittleEndian32(fadt + 4);
	if (fadtLength < FadtIapcBootArchOffset + FadtIapcBootArchSize)
		return AcpiMadtStatus::InvalidTable;

	constexpr UINT16 CmosRtcNotPresent = 1u << 5;
	const UINT16 bootArchitectureFlags = ReadLittleEndian16(fadt + FadtIapcBootArchOffset);
	*cmosRtcDeclaredPresent = (bootArchitectureFlags & CmosRtcNotPresent) == 0;
	return AcpiMadtStatus::Success;
}

Kernel::System::Boot::AcpiMadtStatus Kernel::System::Boot::FindAcpiGicRegion(
	const BootInformation* bootInformation, AcpiGicRegion* region)
{
	if (region == nullptr)
		return AcpiMadtStatus::InvalidParameters;

	UINT64 madtAddress = 0;
	const AcpiMadtStatus madtStatus = FindAcpiMadt(bootInformation, &madtAddress);
	if (madtStatus != AcpiMadtStatus::Success)
		return madtStatus;

	const auto* madt = reinterpret_cast<const UINT8*>(static_cast<UINTN>(madtAddress));
	const UINT32 madtLength = ReadLittleEndian32(madt + 4);
	BOOLEAN foundDistributor = FALSE;
	BOOLEAN foundCpuInterface = FALSE;
	BOOLEAN foundRedistributor = FALSE;
	AcpiGicRegion candidate{};

	for (UINTN offset = MadtHeaderSize; offset < madtLength;)
	{
		if (madtLength - offset < 2)
			return AcpiMadtStatus::InvalidTable;
		const UINT8 type = madt[offset];
		const UINT8 length = madt[offset + 1];
		if (length < 2 || length > madtLength - offset)
			return AcpiMadtStatus::InvalidTable;

		if (type == 12)
		{
			if (length < 24 || foundDistributor)
				return AcpiMadtStatus::InvalidTable;
			const UINT8 gicVersion = madt[offset + 20];
			const UINT64 baseAddress = ReadLittleEndian64(madt + offset + 8);
			const UINT64 maximumAddress = static_cast<UINT64>(static_cast<UINTN>(-1));
			if ((gicVersion != 2 && gicVersion != 3 && gicVersion != 4) || baseAddress == 0 ||
				(baseAddress & (GicDistributorSize - 1)) != 0 ||
				GicDistributorSize > maximumAddress - baseAddress)
				return AcpiMadtStatus::InvalidTable;
			candidate.Version = static_cast<AcpiGicVersion>(gicVersion);
			candidate.DistributorBase = baseAddress;
			candidate.DistributorSize = GicDistributorSize;
			foundDistributor = TRUE;
		}
		else if (type == 11)
		{
			if (length < 40)
				return AcpiMadtStatus::InvalidTable;
			const UINT64 baseAddress = ReadLittleEndian64(madt + offset + 32);
			const UINT64 maximumAddress = static_cast<UINT64>(static_cast<UINTN>(-1));
			if (baseAddress != 0)
			{
				if ((baseAddress & (GicCpuInterfaceSize - 1)) != 0 ||
					GicCpuInterfaceSize > maximumAddress - baseAddress)
					return AcpiMadtStatus::InvalidTable;
				if (foundCpuInterface && candidate.CpuInterfaceBase != baseAddress)
					return AcpiMadtStatus::InvalidTable;
				candidate.CpuInterfaceBase = baseAddress;
				candidate.CpuInterfaceSize = GicCpuInterfaceSize;
				foundCpuInterface = TRUE;
			}
		}
		else if (type == 14)
		{
			if (length < 16 || foundRedistributor)
				return AcpiMadtStatus::InvalidTable;
			const UINT64 baseAddress = ReadLittleEndian64(madt + offset + 4);
			const UINT64 size = ReadLittleEndian32(madt + offset + 12);
			const UINT64 maximumAddress = static_cast<UINT64>(static_cast<UINTN>(-1));
			if (baseAddress == 0 || size < GicRedistributorFrameSize ||
				(baseAddress & (GicRedistributorFrameSize - 1)) != 0 ||
				size > maximumAddress - baseAddress)
				return AcpiMadtStatus::InvalidTable;
			candidate.RedistributorBase = baseAddress;
			candidate.RedistributorSize = size;
			foundRedistributor = TRUE;
		}

		offset += length;
	}

	if (!foundDistributor ||
		(candidate.Version == AcpiGicVersion::V2 && !foundCpuInterface) ||
		(candidate.Version != AcpiGicVersion::V2 && !foundRedistributor))
		return AcpiMadtStatus::NotFound;
	*region = candidate;
	return AcpiMadtStatus::Success;
}

Kernel::System::Boot::AcpiMadtStatus Kernel::System::Boot::FindAcpiGicV3Region(
	const BootInformation* bootInformation, AcpiGicV3Region* region)
{
	if (region == nullptr)
		return AcpiMadtStatus::InvalidParameters;
	AcpiGicRegion candidate{};
	const AcpiMadtStatus status = FindAcpiGicRegion(bootInformation, &candidate);
	if (status != AcpiMadtStatus::Success)
		return status;
	if (candidate.Version == AcpiGicVersion::V2)
		return AcpiMadtStatus::NotFound;
	*region = { candidate.DistributorBase, candidate.DistributorSize,
		candidate.RedistributorBase, candidate.RedistributorSize };
	return AcpiMadtStatus::Success;
}

Kernel::System::Boot::AcpiMadtStatus Kernel::System::Boot::FindAcpiIoApicConfiguration(
	const BootInformation* bootInformation,
	Kernel::System::Boot::AcpiIoApicConfiguration* configuration)
{
	if (configuration == nullptr)
		return AcpiMadtStatus::InvalidParameters;

	UINT64 madtAddress = 0;
	const AcpiMadtStatus madtStatus = FindAcpiMadt(bootInformation, &madtAddress);
	if (madtStatus != AcpiMadtStatus::Success)
		return madtStatus;

	const auto* madt = reinterpret_cast<const UINT8*>(static_cast<UINTN>(madtAddress));
	const UINT32 madtLength = ReadLittleEndian32(madt + 4);
	AcpiIoApicConfiguration candidate{};
	for (UINTN offset = MadtHeaderSize; offset < madtLength;)
	{
		if (madtLength - offset < 2)
			return AcpiMadtStatus::InvalidTable;
		const UINT8 type = madt[offset];
		const UINT8 length = madt[offset + 1];
		if (length < 2 || length > madtLength - offset)
			return AcpiMadtStatus::InvalidTable;

		if (type == 1)
		{
			if (length < 12 || candidate.IoApicCount == MaximumAcpiIoApicCount)
				return AcpiMadtStatus::InvalidTable;
			AcpiIoApicDescriptor ioApic{};
			ioApic.Id = madt[offset + 2];
			ioApic.MmioAddress = ReadLittleEndian32(madt + offset + 4);
			ioApic.GlobalSystemInterruptBase = ReadLittleEndian32(madt + offset + 8);
			if (ioApic.MmioAddress == 0 || (ioApic.MmioAddress & 0xFFFu) != 0)
				return AcpiMadtStatus::InvalidTable;
			for (UINTN index = 0; index < candidate.IoApicCount; ++index)
				if (candidate.IoApics[index].Id == ioApic.Id ||
					candidate.IoApics[index].MmioAddress == ioApic.MmioAddress ||
					candidate.IoApics[index].GlobalSystemInterruptBase ==
						ioApic.GlobalSystemInterruptBase)
					return AcpiMadtStatus::InvalidTable;
			candidate.IoApics[candidate.IoApicCount++] = ioApic;
		}
		else if (type == 2)
		{
			if (length < 10 || candidate.OverrideCount == MaximumAcpiInterruptSourceOverrideCount)
				return AcpiMadtStatus::InvalidTable;
			AcpiInterruptSourceOverride overrideEntry{};
			overrideEntry.Bus = madt[offset + 2];
			overrideEntry.Source = madt[offset + 3];
			overrideEntry.GlobalSystemInterrupt = ReadLittleEndian32(madt + offset + 4);
			overrideEntry.Flags = ReadLittleEndian16(madt + offset + 8);
			const UINT16 polarity = overrideEntry.Flags & 0x3;
			const UINT16 trigger = (overrideEntry.Flags >> 2) & 0x3;
			if ((overrideEntry.Flags & 0xFFF0) != 0 || polarity == 2 || trigger == 2)
				return AcpiMadtStatus::InvalidTable;
			for (UINTN index = 0; index < candidate.OverrideCount; ++index)
				if (candidate.Overrides[index].Bus == overrideEntry.Bus &&
					candidate.Overrides[index].Source == overrideEntry.Source)
					return AcpiMadtStatus::InvalidTable;
			candidate.Overrides[candidate.OverrideCount++] = overrideEntry;
		}

		offset += length;
	}

	if (candidate.IoApicCount == 0)
		return AcpiMadtStatus::NotFound;
	*configuration = candidate;
	return AcpiMadtStatus::Success;
}
