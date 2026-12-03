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
		UINT32 ParentAddressCells;
		UINT32 ParentSizeCells;
		UINT64 BaseAddress;
		UINT64 Size;
		UINT16 Segment;
		UINT8 StartBus;
		UINT8 EndBus;
		BOOLEAN IsPciHost;
		BOOLEAN HasRegister;
		BOOLEAN HasBusRange;
	};
}

namespace Kernel::System::Boot
{
	BOOLEAN FindDeviceTreePciEcamRegions(
		UINT64 deviceTreeAddress,
		DeviceTreePciEcamRegion* regions,
		UINTN regionCapacity,
		UINTN* regionCount)
	{
		if (regionCount == nullptr) return FALSE;
		*regionCount = 0;
		if (deviceTreeAddress == 0 || (regionCapacity != 0 && regions == nullptr)) return FALSE;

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
				++depth;
			}
			else if (token == EndNodeToken)
			{
				if (depth == 0) return FALSE;
				const NodeState& node = nodes[depth - 1];
				if (node.IsPciHost && node.HasRegister)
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
				else if (IsName(name, nameLength, "compatible"))
				{
					node.IsPciHost = HasCompatible(value, length, "pci-host-ecam-generic");
				}
				else if (IsName(name, nameLength, "reg"))
				{
					const UINT32 addressCells = node.ParentAddressCells;
					const UINT32 sizeCells = node.ParentSizeCells;
					if (addressCells == 0 || addressCells > 2 || sizeCells == 0 || sizeCells > 2 || length < (addressCells + sizeCells) * 4)
					{
						return FALSE;
					}
					node.BaseAddress = ReadCells(value, addressCells);
					node.Size = ReadCells(value + addressCells * 4, sizeCells);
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
				return depth == 0;
			}
			else
			{
				return FALSE;
			}
		}
		return FALSE;
	}
}
