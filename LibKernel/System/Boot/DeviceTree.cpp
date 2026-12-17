#include <System/Boot/DeviceTree.h>

namespace
{
	constexpr UINT32 FdtMagic = 0xD00DFeed;
	constexpr UINT32 BeginNodeToken = 1;
	constexpr UINT32 EndNodeToken = 2;
	constexpr UINT32 PropertyToken = 3;
	constexpr UINT32 NoOpToken = 4;
	constexpr UINT32 EndToken = 9;
	constexpr UINTN HeaderSize = 40;
	constexpr UINTN MaximumFdtSize = 64 * 1024 * 1024;
	constexpr UINTN MaximumDepth = 32;

	UINT32 ReadBigEndian32(const UINT8* bytes)
	{
		return (static_cast<UINT32>(bytes[0]) << 24) |
			(static_cast<UINT32>(bytes[1]) << 16) |
			(static_cast<UINT32>(bytes[2]) << 8) |
			static_cast<UINT32>(bytes[3]);
	}

	UINT64 ReadCells(const UINT8* bytes, UINT32 count)
	{
		UINT64 value = 0;
		for (UINT32 index = 0; index < count; ++index)
		{
			value = (value << 32) | ReadBigEndian32(bytes + index * sizeof(UINT32));
		}
		return value;
	}

	BOOLEAN IsName(const UINT8* name, UINTN length, const CHAR* expected)
	{
		UINTN expectedLength = 0;
		while (expected[expectedLength] != '\0') ++expectedLength;
		if (length != expectedLength) return FALSE;
		for (UINTN index = 0; index < length; ++index)
		{
			if (name[index] != static_cast<UINT8>(expected[index])) return FALSE;
		}
		return TRUE;
	}

	BOOLEAN IsName(const UINT8* name, UINTN length, const CHAR8* expected)
	{
		UINTN expectedLength = 0;
		while (expected[expectedLength] != u8'\0') ++expectedLength;
		if (length != expectedLength) return FALSE;
		for (UINTN index = 0; index < length; ++index)
		{
			if (name[index] != static_cast<UINT8>(expected[index])) return FALSE;
		}
		return TRUE;
	}

	BOOLEAN HasCompatible(const UINT8* value, UINT32 length, const CHAR* expected)
	{
		UINTN expectedLength = 0;
		while (expected[expectedLength] != '\0') ++expectedLength;
		UINT32 offset = 0;
		while (offset < length)
		{
			UINT32 stringLength = 0;
			while (offset + stringLength < length && value[offset + stringLength] != 0)
			{
				++stringLength;
			}
			if (stringLength == expectedLength && IsName(value + offset, stringLength, expected))
			{
				return TRUE;
			}
			offset += stringLength + 1;
		}
		return FALSE;
	}

	BOOLEAN HasCompatible(const UINT8* value, UINT32 length, const CHAR8* expected)
	{
		UINTN expectedLength = 0;
		while (expected[expectedLength] != u8'\0') ++expectedLength;
		UINT32 offset = 0;
		while (offset < length)
		{
			UINT32 stringLength = 0;
			while (offset + stringLength < length && value[offset + stringLength] != 0)
			{
				++stringLength;
			}
			if (stringLength == expectedLength && IsName(value + offset, stringLength, expected))
			{
				return TRUE;
			}
			offset += stringLength + 1;
		}
		return FALSE;
	}

	struct NodeState
	{
		UINT32 AddressCells;
		UINT32 SizeCells;
		UINT32 Phandle;
		UINT32 InterruptParentPhandle;
		UINT32 InterruptCells;
		UINT32 InterruptSpecifier[3];
		UINT32 InterruptSpecifierLength;
		UINT32 ParentAddressCells;
		UINT32 ParentSizeCells;
		UINT32 RegisterEntrySize;
		UINT32 RegisterCount;
		UINT64 BaseAddress;
		UINT64 Size;
		UINT64 SecondBaseAddress;
		UINT64 SecondSize;
		UINT16 Segment;
		UINT8 StartBus;
		UINT8 EndBus;
		BOOLEAN IsPciHost;
		BOOLEAN IsPl011Uart;
		BOOLEAN IsGicV2;
		BOOLEAN IsGicV3;
		BOOLEAN HasRegister;
		BOOLEAN HasValidRegisterSequence;
		BOOLEAN HasSecondRegister;
		BOOLEAN HasBusRange;
		BOOLEAN HasInterruptSpecifier;
		BOOLEAN InterruptSpecifierValid;
	};
}

namespace Kernel::System::Boot
{
	namespace
	{
	BOOLEAN ParseDeviceTree(
		UINT64 deviceTreeAddress,
		DeviceTreePciEcamRegion* regions,
		UINTN regionCapacity,
		UINTN* regionCount,
		DeviceTreePl011UartRegion* uartRegion,
		BOOLEAN requireUart,
		DeviceTreeGicRegion* gicRegion,
		BOOLEAN requireGic)
	{
		if (regionCount == nullptr) return FALSE;
		*regionCount = 0;
		if (deviceTreeAddress == 0 || (regionCapacity != 0 && regions == nullptr) ||
			(requireUart && uartRegion == nullptr) || (requireGic && gicRegion == nullptr)) return FALSE;

		const auto* tree = reinterpret_cast<const UINT8*>(static_cast<UINTN>(deviceTreeAddress));
		const UINT32 totalSize = ReadBigEndian32(tree + 4);
		const UINT32 structureOffset = ReadBigEndian32(tree + 8);
		const UINT32 stringsOffset = ReadBigEndian32(tree + 12);
		const UINT32 stringsSize = ReadBigEndian32(tree + 32);
		const UINT32 structureSize = ReadBigEndian32(tree + 36);

		// Check for mathematical bounds overflow
		if (ReadBigEndian32(tree) != FdtMagic || totalSize < HeaderSize || totalSize > MaximumFdtSize ||
			structureOffset > totalSize || structureSize > totalSize - structureOffset ||
			stringsOffset > totalSize || stringsSize > totalSize - stringsOffset)
		{
			return FALSE;
		}

		const UINT8* structure = tree + structureOffset;
		const UINT8* structureEnd = structure + structureSize;
		const UINT8* strings = tree + stringsOffset;

		NodeState nodes[MaximumDepth]{};
		UINTN depth = 0;
		const UINT8* cursor = structure;
		BOOLEAN foundUart = FALSE;
		BOOLEAN foundGic = FALSE;
		UINT32 gicPhandle = 0;
		UINT32 gicInterruptCells = 0;
		UINT32 uartInterruptParentPhandle = 0;
		UINT32 uartInterruptSpecifier[3]{};
		UINT32 uartInterruptSpecifierLength = 0;
		BOOLEAN uartHasInterruptSpecifier = FALSE;
		BOOLEAN uartInterruptSpecifierValid = FALSE;

		while (cursor < structureEnd && static_cast<UINTN>(structureEnd - cursor) >= sizeof(UINT32))
		{
			const UINT32 token = ReadBigEndian32(cursor);
			cursor += sizeof(UINT32);

			if (token == BeginNodeToken)
			{
				if (depth == MaximumDepth) return FALSE;

				// Safe parsing of null-terminated node name
				while (cursor < structureEnd && *cursor != 0) ++cursor;
				if (cursor >= structureEnd) return FALSE;
				++cursor; // Step past the null byte safely

				// 4-byte alignment alignment check
				while ((reinterpret_cast<UINTN>(cursor) & 3) != 0)
				{
					if (cursor >= structureEnd) return FALSE;
					++cursor;
				}

				NodeState& node = nodes[depth];
				node = {};

				// CRITICAL FIX: Inherit properties from parent instead of hardcoding root values
				if (depth != 0)
				{
					const NodeState& parent = nodes[depth - 1];
					if (parent.AddressCells == 0 || parent.AddressCells > 2 || parent.SizeCells > 2) return FALSE;
					node.AddressCells = parent.AddressCells;
					node.SizeCells = parent.SizeCells;
					node.ParentAddressCells = parent.AddressCells;
					node.ParentSizeCells = parent.SizeCells;
				}
				else
				{
					// Root node default specification standards
					node.AddressCells = 2;
					node.SizeCells = 1;
				}
				if (depth != 0)
					node.InterruptParentPhandle = nodes[depth - 1].InterruptParentPhandle;
				++depth;
			}
			else if (token == EndNodeToken)
			{
				if (depth == 0) return FALSE;
				const NodeState& node = nodes[depth - 1];
				if (node.IsGicV2 || node.IsGicV3)
				{
					if (gicPhandle != 0 && node.Phandle != 0 && gicPhandle != node.Phandle)
						return FALSE;
					gicPhandle = node.Phandle;
					gicInterruptCells = node.InterruptCells;
				}
				if (requireUart && node.IsPl011Uart)
				{
					if (depth != 2 || !node.HasRegister || node.BaseAddress == 0 || node.Size < 0x34 ||
						node.BaseAddress > static_cast<UINT64>(-1) - node.Size || foundUart)
						return FALSE;
					*uartRegion = {};
					uartRegion->BaseAddress = node.BaseAddress;
					uartRegion->Size = node.Size;
					uartHasInterruptSpecifier = node.HasInterruptSpecifier;
					uartInterruptSpecifierValid = node.InterruptSpecifierValid;
					uartInterruptParentPhandle = node.InterruptParentPhandle;
					uartInterruptSpecifierLength = node.InterruptSpecifierLength;
					for (UINTN index = 0; index < 3; ++index)
						uartInterruptSpecifier[index] = node.InterruptSpecifier[index];
					foundUart = TRUE;
				}
				if (requireGic && (node.IsGicV2 || node.IsGicV3))
				{
					if (depth != 2 || !node.HasRegister || !node.HasValidRegisterSequence ||
						node.RegisterCount < 2 || !node.HasSecondRegister || node.BaseAddress == 0 ||
						node.Size < 0x10000 || (node.BaseAddress & 0xFFFF) != 0 ||
						node.BaseAddress > static_cast<UINT64>(-1) - node.Size || foundGic)
						return FALSE;

					if (node.IsGicV3)
					{
						if (node.SecondBaseAddress == 0 || node.SecondSize < 0x20000 ||
							(node.SecondBaseAddress & 0x1FFFF) != 0 ||
							node.SecondBaseAddress > static_cast<UINT64>(-1) - node.SecondSize)
							return FALSE;
						*gicRegion = { DeviceTreeGicVersion::V3, node.BaseAddress, node.Size,
							0, 0, node.SecondBaseAddress, node.SecondSize };
					}
					else
					{
						if (node.SecondBaseAddress == 0 || node.SecondSize < 0x1000 ||
							(node.SecondBaseAddress & 0xFFF) != 0 ||
							node.SecondBaseAddress > static_cast<UINT64>(-1) - node.SecondSize)
							return FALSE;
						*gicRegion = { DeviceTreeGicVersion::V2, node.BaseAddress, node.Size,
							node.SecondBaseAddress, node.SecondSize, 0, 0 };
					}
					foundGic = TRUE;
				}
				if (!requireUart && !requireGic && node.IsPciHost && node.HasRegister)
				{
					if (!node.HasBusRange || node.StartBus > node.EndBus) return FALSE;

					const UINT64 busWindowSize = static_cast<UINT64>(node.EndBus - node.StartBus + 1) << 20;
					if (node.BaseAddress == 0 || (node.BaseAddress & 0xFFFFF) != 0 || node.Size < busWindowSize ||
						node.BaseAddress > static_cast<UINT64>(-1) - node.Size)
					{
						return FALSE;
					}

					if (*regionCount >= regionCapacity) return FALSE;
					regions[*regionCount] = { node.BaseAddress, node.Size, node.Segment, node.StartBus, node.EndBus };
					++*regionCount;
				}
				--depth;
			}
			else if (token == PropertyToken)
			{
				if (depth == 0 || static_cast<UINTN>(structureEnd - cursor) < 8) return FALSE;

				const UINT32 length = ReadBigEndian32(cursor);
				const UINT32 nameOffset = ReadBigEndian32(cursor + 4);
				cursor += 8;

				if (length > static_cast<UINTN>(structureEnd - cursor) || nameOffset >= stringsSize) return FALSE;

				const UINT8* value = cursor;
				const UINT8* name = strings + nameOffset;
				UINTN nameLength = 0;

				while (nameOffset + nameLength < stringsSize && name[nameLength] != 0) ++nameLength;
				if (nameOffset + nameLength == stringsSize) return FALSE;

				NodeState& node = nodes[depth - 1];

				if (IsName(name, nameLength, "#address-cells"))
				{
					if (length != 4) return FALSE;
					node.AddressCells = ReadBigEndian32(value);
				}
				else if (IsName(name, nameLength, "#size-cells"))
				{
					if (length != 4) return FALSE;
					node.SizeCells = ReadBigEndian32(value);
				}
				else if (IsName(name, nameLength, "#interrupt-cells"))
				{
					if (length != 4) return FALSE;
					node.InterruptCells = ReadBigEndian32(value);
				}
				else if (IsName(name, nameLength, "phandle") ||
					IsName(name, nameLength, "linux,phandle"))
				{
					if (length != 4) return FALSE;
					const UINT32 phandle = ReadBigEndian32(value);
					if (node.Phandle != 0 && node.Phandle != phandle) return FALSE;
					node.Phandle = phandle;
				}
				else if (IsName(name, nameLength, "interrupt-parent"))
				{
					if (length != 4) return FALSE;
					node.InterruptParentPhandle = ReadBigEndian32(value);
				}
				else if (IsName(name, nameLength, "interrupts"))
				{
					node.HasInterruptSpecifier = TRUE;
					node.InterruptSpecifierLength = length;
					node.InterruptSpecifierValid = length <= sizeof(node.InterruptSpecifier) &&
						length % sizeof(UINT32) == 0;
					if (node.InterruptSpecifierValid)
						for (UINTN index = 0; index < length / sizeof(UINT32); ++index)
							node.InterruptSpecifier[index] = ReadBigEndian32(value + index * sizeof(UINT32));
				}
				else if (IsName(name, nameLength, "compatible"))
				{
					node.IsPciHost = HasCompatible(value, length, "pci-host-ecam-generic");
					node.IsPl011Uart = HasCompatible(value, length, "arm,pl011");
					node.IsGicV2 = HasCompatible(value, length, "arm,gic-400") ||
						HasCompatible(value, length, "arm,cortex-a15-gic") ||
						HasCompatible(value, length, "arm,cortex-a9-gic");
					node.IsGicV3 = HasCompatible(value, length, "arm,gic-v3");
				}
				else if (IsName(name, nameLength, "reg"))
				{
					const UINT32 addressCells = node.ParentAddressCells;
					const UINT32 sizeCells = node.ParentSizeCells;
					if (addressCells == 0 || addressCells > 2 || sizeCells == 0 || sizeCells > 2 || length < (addressCells + sizeCells) * 4)
					{
						return FALSE;
					}
					const UINT32 entrySize = (addressCells + sizeCells) * 4;
					node.BaseAddress = ReadCells(value, addressCells);
					node.Size = ReadCells(value + addressCells * 4, sizeCells);
					node.RegisterEntrySize = entrySize;
					node.RegisterCount = length / entrySize;
					node.HasValidRegisterSequence = (length % entrySize) == 0;
					if (node.RegisterCount >= 2)
					{
						const UINT8* secondEntry = value + entrySize;
						node.SecondBaseAddress = ReadCells(secondEntry, addressCells);
						node.SecondSize = ReadCells(secondEntry + addressCells * 4, sizeCells);
						node.HasSecondRegister = TRUE;
					}
					node.HasRegister = TRUE;
				}
				else if (IsName(name, nameLength, "bus-range"))
				{
					if (length < 8) return FALSE;
					const UINT32 first = ReadBigEndian32(value);
					const UINT32 last = ReadBigEndian32(value + 4);
					if (first > 0xFF || last > 0xFF) return FALSE;
					node.StartBus = static_cast<UINT8>(first);
					node.EndBus = static_cast<UINT8>(last);
					node.HasBusRange = TRUE;
				}
				else if (IsName(name, nameLength, "linux,pci-domain"))
				{
					if (length != 4) return FALSE;
					const UINT32 segment = ReadBigEndian32(value);
					if (segment > 0xFFFF) return FALSE;
					node.Segment = static_cast<UINT16>(segment);
				}

				cursor += length;
				while ((reinterpret_cast<UINTN>(cursor) & 3) != 0)
				{
					if (cursor >= structureEnd) return FALSE;
					++cursor;
				}
			}
			else if (token == NoOpToken)
			{
				continue;
			}
			else if (token == EndToken)
			{
				if (depth != 0 || (requireUart && !foundUart) || (requireGic && !foundGic))
					return FALSE;
				if (requireUart && uartHasInterruptSpecifier)
				{
					if (!uartInterruptSpecifierValid || uartInterruptParentPhandle == 0 ||
						uartInterruptParentPhandle != gicPhandle || gicInterruptCells != 3 ||
						uartInterruptSpecifierLength != 3 * sizeof(UINT32) ||
						uartInterruptSpecifier[0] != 0 || uartInterruptSpecifier[1] > 987 ||
						(uartInterruptSpecifier[2] != 1 && uartInterruptSpecifier[2] != 2 &&
							uartInterruptSpecifier[2] != 4 && uartInterruptSpecifier[2] != 8))
						return FALSE;
					uartRegion->InterruptParentPhandle = uartInterruptParentPhandle;
					uartRegion->InterruptType = static_cast<UINT8>(uartInterruptSpecifier[0]);
					uartRegion->InterruptNumber = uartInterruptSpecifier[1];
					uartRegion->InterruptFlags = uartInterruptSpecifier[2];
					uartRegion->InterruptHardwareId = 32 + uartInterruptSpecifier[1];
					uartRegion->HasInterrupt = TRUE;
				}
				return TRUE;
			}
			else
			{
				return FALSE;
			}
		}
		return FALSE;
	}
	}

	BOOLEAN FindDeviceTreePciEcamRegions(
		UINT64 deviceTreeAddress,
		DeviceTreePciEcamRegion* regions,
		UINTN regionCapacity,
		UINTN* regionCount)
	{
		return ParseDeviceTree(deviceTreeAddress, regions, regionCapacity, regionCount,
			nullptr, FALSE, nullptr, FALSE);
	}

	BOOLEAN FindDeviceTreePl011UartRegion(
		UINT64 deviceTreeAddress,
		DeviceTreePl011UartRegion* region)
	{
		UINTN regionCount = 0;
		return ParseDeviceTree(deviceTreeAddress, nullptr, 0, &regionCount, region,
			TRUE, nullptr, FALSE);
	}

	BOOLEAN FindDeviceTreeGicV3Region(
		UINT64 deviceTreeAddress,
		DeviceTreeGicV3Region* region)
	{
		if (region == nullptr)
			return FALSE;
		DeviceTreeGicRegion candidate{};
		UINTN regionCount = 0;
		if (!ParseDeviceTree(deviceTreeAddress, nullptr, 0, &regionCount, nullptr,
			FALSE, &candidate, TRUE) || candidate.Version != DeviceTreeGicVersion::V3)
			return FALSE;
		*region = { candidate.DistributorBaseAddress, candidate.DistributorSize,
			candidate.RedistributorBaseAddress, candidate.RedistributorSize };
		return TRUE;
	}

	BOOLEAN FindDeviceTreeGicRegion(UINT64 deviceTreeAddress, DeviceTreeGicRegion* region)
	{
		UINTN regionCount = 0;
		return ParseDeviceTree(deviceTreeAddress, nullptr, 0, &regionCount, nullptr,
			FALSE, region, TRUE);
	}
}
