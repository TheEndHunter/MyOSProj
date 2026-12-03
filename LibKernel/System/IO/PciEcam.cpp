#include <System/IO/PciEcam.h>
#include <System/Boot/DeviceTree.h>

namespace
{
	constexpr UINTN AcpiHeaderSize = 36;
	constexpr UINTN McfgHeaderSize = 44;
	constexpr UINTN McfgEntrySize = 16;
	constexpr UINTN MaximumAcpiTableSize = 16 * 1024 * 1024;
	constexpr UINTN MaximumEcamRegions = 32;

	UINT16 ReadLittleEndian16(const UINT8* bytes)
	{
		return static_cast<UINT16>(bytes[0]) | (static_cast<UINT16>(bytes[1]) << 8);
	}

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

	BOOLEAN HasChecksum(const UINT8* bytes, UINTN length)
	{
		UINT8 sum = 0;
		for (UINTN index = 0; index < length; ++index)
			sum = static_cast<UINT8>(sum + bytes[index]);
		return sum == 0;
	}

	BOOLEAN HasSignature(const UINT8* bytes, const CHAR8* signature, UINTN length)
	{
		for (UINTN index = 0; index < length; ++index)
			if (bytes[index] != static_cast<UINT8>(signature[index])) return FALSE;
		return TRUE;
	}

	BOOLEAN HasSignature(const UINT8* bytes, const CHAR* signature, UINTN length)
	{
		for (UINTN index = 0; index < length; ++index)
			if (bytes[index] != static_cast<UINT8>(signature[index])) return FALSE;
		return TRUE;
	}

	Kernel::IO::Pci::PciEcamStatus AppendMcfgRegions(
		const UINT8* table,
		Kernel::IO::Pci::PciEcamRegion* regions,
		UINTN capacity,
		UINTN* count)
	{
		const UINT32 length = ReadLittleEndian32(table + 4);
		if (length < McfgHeaderSize || length > MaximumAcpiTableSize || (length - McfgHeaderSize) % McfgEntrySize != 0 || !HasChecksum(table, length))
			return Kernel::IO::Pci::PciEcamStatus::InvalidAcpiTable;
		if (length == McfgHeaderSize)
			return Kernel::IO::Pci::PciEcamStatus::NoHostBridge;

		for (UINTN offset = McfgHeaderSize; offset < length; offset += McfgEntrySize)
		{
			const UINT64 base = ReadLittleEndian64(table + offset);
			const UINT16 segment = ReadLittleEndian16(table + offset + 8);
			const UINT8 startBus = table[offset + 10];
			const UINT8 endBus = table[offset + 11];
			if (base == 0 || (base & 0xFFFFF) != 0 || startBus > endBus ||
				table[offset + 12] != 0 || table[offset + 13] != 0 || table[offset + 14] != 0 || table[offset + 15] != 0)
				return Kernel::IO::Pci::PciEcamStatus::InvalidAcpiTable;
			if (*count >= capacity)
				return Kernel::IO::Pci::PciEcamStatus::BufferTooSmall;

			const UINT64 busCount = static_cast<UINT64>(endBus - startBus) + 1;
			const UINT64 windowSize = busCount << 20;
			if (base > static_cast<UINT64>(-1) - windowSize)
				return Kernel::IO::Pci::PciEcamStatus::InvalidAcpiTable;
			regions[*count] = { base, windowSize, segment, startBus, endBus };
			++*count;
		}
		return Kernel::IO::Pci::PciEcamStatus::Success;
	}

	Kernel::IO::Pci::PciEcamStatus FindMcfgInRoot(
		UINT64 rootAddress,
		BOOLEAN isXsdt,
		Kernel::IO::Pci::PciEcamRegion* regions,
		UINTN capacity,
		UINTN* count)
	{
		if (rootAddress == 0 || rootAddress > static_cast<UINT64>(static_cast<UINTN>(-1)))
			return Kernel::IO::Pci::PciEcamStatus::InvalidAcpiTable;
		const auto* root = reinterpret_cast<const UINT8*>(static_cast<UINTN>(rootAddress));
		const UINT32 rootLength = ReadLittleEndian32(root + 4);
		const UINTN pointerSize = isXsdt ? 8 : 4;
		if (!HasSignature(root, isXsdt ? "XSDT" : "RSDT", 4) ||
			rootLength < AcpiHeaderSize || rootLength > MaximumAcpiTableSize ||
			(rootLength - AcpiHeaderSize) % pointerSize != 0 || !HasChecksum(root, rootLength))
			return Kernel::IO::Pci::PciEcamStatus::InvalidAcpiTable;

		const UINT8* entries = root + AcpiHeaderSize;
		for (UINTN offset = 0; offset < rootLength - AcpiHeaderSize; offset += pointerSize)
		{
			const UINT64 tableAddress = isXsdt
				? ReadLittleEndian64(entries + offset)
				: ReadLittleEndian32(entries + offset);
			if (tableAddress == 0 || tableAddress > static_cast<UINT64>(static_cast<UINTN>(-1))) continue;
			const auto* table = reinterpret_cast<const UINT8*>(static_cast<UINTN>(tableAddress));
			if (!HasSignature(table, "MCFG", 4)) continue;
			return AppendMcfgRegions(table, regions, capacity, count);
		}
		return Kernel::IO::Pci::PciEcamStatus::NoHostBridge;
	}

	Kernel::IO::Pci::PciEcamStatus FindAcpiMcfg(
		UINT64 rsdpAddress,
		Kernel::IO::Pci::PciEcamRegion* regions,
		UINTN capacity,
		UINTN* count)
	{
		if (rsdpAddress == 0 || rsdpAddress > static_cast<UINT64>(static_cast<UINTN>(-1)))
			return Kernel::IO::Pci::PciEcamStatus::NoHostBridge;
		const auto* rsdp = reinterpret_cast<const UINT8*>(static_cast<UINTN>(rsdpAddress));
		if (!HasSignature(rsdp, "RSD PTR ", 8) || !HasChecksum(rsdp, 20))
			return Kernel::IO::Pci::PciEcamStatus::InvalidAcpiTable;

		const UINT8 revision = rsdp[15];
		if (revision >= 2)
		{
			const UINT32 length = ReadLittleEndian32(rsdp + 20);
			if (length < 36 || length > 4096 || !HasChecksum(rsdp, length))
				return Kernel::IO::Pci::PciEcamStatus::InvalidAcpiTable;
			const UINT64 xsdtAddress = ReadLittleEndian64(rsdp + 24);
			if (xsdtAddress != 0)
			{
				const auto status = FindMcfgInRoot(xsdtAddress, TRUE, regions, capacity, count);
				if (status != Kernel::IO::Pci::PciEcamStatus::NoHostBridge) return status;
			}
		}

		const UINT32 rsdtAddress = ReadLittleEndian32(rsdp + 16);
		return FindMcfgInRoot(rsdtAddress, FALSE, regions, capacity, count);
	}
}

namespace Kernel::IO::Pci
{
	PciEcamStatus PciEcam::DiscoverRegions(
		const Kernel::System::Boot::BootInformation* bootInformation,
		PciEcamRegion* regions,
		UINTN regionCapacity,
		UINTN* regionCount)
	{
		if (regionCount == nullptr || (regionCapacity != 0 && regions == nullptr)) return PciEcamStatus::InvalidParameters;
		*regionCount = 0;
		if (bootInformation == nullptr ||
			bootInformation->Version != Kernel::System::Boot::BootInformationVersion ||
			bootInformation->Size < sizeof(Kernel::System::Boot::BootInformation))
			return PciEcamStatus::InvalidBootInformation;

		PciEcamRegion localRegions[MaximumEcamRegions]{};
		UINTN localCount = 0;
		const PciEcamStatus acpiStatus = FindAcpiMcfg(bootInformation->AcpiRootPointer, localRegions, MaximumEcamRegions, &localCount);
		if (acpiStatus == PciEcamStatus::Success)
		{
			if (localCount > regionCapacity) return PciEcamStatus::BufferTooSmall;
			for (UINTN index = 0; index < localCount; ++index) regions[index] = localRegions[index];
			*regionCount = localCount;
			return PciEcamStatus::Success;
		}
		if (acpiStatus != PciEcamStatus::NoHostBridge) return acpiStatus;

		Kernel::System::Boot::DeviceTreePciEcamRegion treeRegions[MaximumEcamRegions]{};
		UINTN treeCount = 0;
		if (bootInformation->DeviceTreeAddress != 0 && !Kernel::System::Boot::FindDeviceTreePciEcamRegions(
			bootInformation->DeviceTreeAddress, treeRegions, MaximumEcamRegions, &treeCount))
			return PciEcamStatus::InvalidDeviceTree;
		if (treeCount == 0) return PciEcamStatus::NoHostBridge;
		if (treeCount > regionCapacity) return PciEcamStatus::BufferTooSmall;
		for (UINTN index = 0; index < treeCount; ++index)
			regions[index] = { treeRegions[index].BaseAddress, treeRegions[index].Size, treeRegions[index].Segment, treeRegions[index].StartBus, treeRegions[index].EndBus };
		*regionCount = treeCount;
		return PciEcamStatus::Success;
	}

	PciEcamStatus PciEcam::ReadConfig32(
		const PciEcamRegion& region,
		UINT8 bus,
		UINT8 device,
		UINT8 function,
		UINT16 offset,
		UINT32* value)
	{
		if (value == nullptr || device >= 32 || function >= 8 || (offset & 3) != 0 || offset > 4092 ||
			bus < region.StartBus || bus > region.EndBus)
			return PciEcamStatus::InvalidParameters;

		const UINT64 busOffset = static_cast<UINT64>(bus - region.StartBus) << 20;
		const UINT64 deviceOffset = static_cast<UINT64>(device) << 15;
		const UINT64 functionOffset = static_cast<UINT64>(function) << 12;
		const UINT64 configOffset = busOffset + deviceOffset + functionOffset + offset;
		if (configOffset > region.Size || sizeof(UINT32) > region.Size - configOffset || region.BaseAddress > static_cast<UINT64>(static_cast<UINTN>(-1)) - configOffset)
			return PciEcamStatus::InvalidAddress;

		const auto* address = reinterpret_cast<volatile const UINT32*>(static_cast<UINTN>(region.BaseAddress + configOffset));
		*value = *address;
		return PciEcamStatus::Success;
	}

	PciEcamStatus PciEcam::WriteConfig32(
		const PciEcamRegion& region,
		UINT8 bus,
		UINT8 device,
		UINT8 function,
		UINT16 offset,
		UINT32 value)
	{
		if (device >= 32 || function >= 8 || (offset & 3) != 0 || offset > 4092 || bus < region.StartBus || bus > region.EndBus)
			return PciEcamStatus::InvalidParameters;
		const UINT64 configOffset = (static_cast<UINT64>(bus - region.StartBus) << 20) |
			(static_cast<UINT64>(device) << 15) | (static_cast<UINT64>(function) << 12) | offset;
		if (configOffset > region.Size || sizeof(UINT32) > region.Size - configOffset || region.BaseAddress > static_cast<UINT64>(static_cast<UINTN>(-1)) - configOffset)
			return PciEcamStatus::InvalidAddress;
		auto* address = reinterpret_cast<volatile UINT32*>(static_cast<UINTN>(region.BaseAddress + configOffset));
		*address = value;
		return PciEcamStatus::Success;
	}

	PciEcamStatus PciEcam::EnumerateDevices(
		const PciEcamRegion* regions,
		UINTN regionCount,
		PciDeviceIdentity* devices,
		UINTN deviceCapacity,
		UINTN* deviceCount)
	{
		if (deviceCount == nullptr || (regionCount != 0 && regions == nullptr) || (deviceCapacity != 0 && devices == nullptr))
			return PciEcamStatus::InvalidParameters;
		*deviceCount = 0;
		if (regionCount == 0) return PciEcamStatus::NoHostBridge;

		for (UINTN regionIndex = 0; regionIndex < regionCount; ++regionIndex)
		{
			const PciEcamRegion& region = regions[regionIndex];
			if (region.StartBus > region.EndBus || region.Size < (static_cast<UINT64>(region.EndBus - region.StartBus + 1) << 20))
				return PciEcamStatus::InvalidAddress;
			for (UINT16 bus = region.StartBus; bus <= region.EndBus; ++bus)
			{
				for (UINT8 slot = 0; slot < 32; ++slot)
				{
					UINT32 functionZeroId = 0;
					PciEcamStatus status = ReadConfig32(region, static_cast<UINT8>(bus), slot, 0, 0, &functionZeroId);
					if (status != PciEcamStatus::Success) return status;
					if (static_cast<UINT16>(functionZeroId) == 0xFFFF) continue;
					UINT32 functionZeroHeader = 0;
					status = ReadConfig32(region, static_cast<UINT8>(bus), slot, 0, 0x0C, &functionZeroHeader);
					if (status != PciEcamStatus::Success) return status;
					const UINT8 functionLimit = (static_cast<UINT8>(functionZeroHeader >> 16) & 0x80) != 0 ? 8 : 1;
					for (UINT8 function = 0; function < functionLimit; ++function)
					{
						UINT32 id = functionZeroId;
						UINT32 header = functionZeroHeader;
						UINT32 classInfo = 0;
						if (function != 0)
						{
							status = ReadConfig32(region, static_cast<UINT8>(bus), slot, function, 0, &id);
							if (status != PciEcamStatus::Success) return status;
							if (static_cast<UINT16>(id) == 0xFFFF) continue;
							status = ReadConfig32(region, static_cast<UINT8>(bus), slot, function, 0x0C, &header);
							if (status != PciEcamStatus::Success) return status;
						}
						status = ReadConfig32(region, static_cast<UINT8>(bus), slot, function, 0x08, &classInfo);
						if (status != PciEcamStatus::Success) return status;
						if (*deviceCount >= deviceCapacity) return PciEcamStatus::BufferTooSmall;
						devices[*deviceCount] = {
							region.Segment,
							static_cast<UINT8>(bus),
							slot,
							function,
							static_cast<UINT16>(id),
							static_cast<UINT16>(id >> 16),
							static_cast<UINT8>(classInfo),
							static_cast<UINT8>(classInfo >> 8),
							static_cast<UINT8>(classInfo >> 16),
							static_cast<UINT8>(classInfo >> 24),
							static_cast<UINT8>(header >> 16)
						};
						++*deviceCount;
					}
				}
			}
		}
		return *deviceCount == 0 ? PciEcamStatus::NoDevices : PciEcamStatus::Success;
	}
}
