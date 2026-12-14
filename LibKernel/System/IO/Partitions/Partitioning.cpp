#include <System/IO/Partitions/Partitioning.h>
#include <System/IO/Partitions/MBR.h>
#include <System/IO/Partitions/GPT.h>

namespace
{
	constexpr UINTN MaximumBlockSize = 4096;
	constexpr UINTN MinimumBlockSize = 512;
	constexpr UINTN MaximumGptEntryCount = 4096;
	constexpr UINTN MaximumGptEntrySize = 4096;
	constexpr UINTN MaximumEbrChainDepth = 128;
	constexpr UINT64 GptSignature = 0x5452415020494645ULL;

	static_assert(sizeof(MBRPartitionEntry) == 16);
	static_assert(sizeof(MBRData) == 512);
	static_assert(sizeof(GPTHeader) == 92);
	static_assert(sizeof(GPTPartitionEntry) == 128);

	BOOLEAN IsValidBlockSize(UINT32 blockSize)
	{
		return blockSize >= MinimumBlockSize && blockSize <= MaximumBlockSize &&
			(blockSize & (blockSize - 1)) == 0;
	}

	void CopyBytes(void* destination, const void* source, UINTN size)
	{
		auto* destinationBytes = static_cast<UINT8*>(destination);
		const auto* sourceBytes = static_cast<const UINT8*>(source);
		for (UINTN index = 0; index < size; ++index)
			destinationBytes[index] = sourceBytes[index];
	}

	UINT32 UpdateCrc32(UINT32 crc, const UINT8* bytes, UINTN size)
	{
		for (UINTN index = 0; index < size; ++index)
		{
			crc ^= bytes[index];
			for (UINTN bit = 0; bit < 8; ++bit)
				crc = (crc >> 1) ^ ((crc & 1) != 0 ? 0xEDB88320U : 0U);
		}
		return crc;
	}

	UINT32 CalculateHeaderCrc32(const UINT8* bytes, UINTN size)
	{
		constexpr UINTN crcOffset = __builtin_offsetof(GPTHeader, header_crc32);
		UINT32 crc = 0xFFFFFFFFU;
		for (UINTN index = 0; index < size; ++index)
		{
			const UINT8 value = index >= crcOffset && index < crcOffset + sizeof(UINT32) ? 0 : bytes[index];
			crc = UpdateCrc32(crc, &value, 1);
		}
		return crc ^ 0xFFFFFFFFU;
	}

	BOOLEAN IsExtendedMbrType(UINT8 type)
	{
		return type == 0x05 || type == 0x0F || type == 0x85;
	}

	BOOLEAN IsGuidZero(const UINT8* guid)
	{
		for (UINTN index = 0; index < 16; ++index)
			if (guid[index] != 0)
				return FALSE;
		return TRUE;
	}

	BOOLEAN RangesOverlap(UINT64 firstStart, UINT64 firstCount, UINT64 secondStart, UINT64 secondCount)
	{
		if (firstCount == 0 || secondCount == 0)
			return FALSE;
		return firstStart <= secondStart
			? firstCount > secondStart - firstStart
			: secondCount > firstStart - secondStart;
	}

	Kernel::IO::BlockIoStatus ReadPrimaryMbr(
		const Kernel::IO::BlockDevice& device,
		MBRPartitionEntry* partitions,
		BOOLEAN* hasProtectivePartition)
	{
		if (partitions == nullptr || hasProtectivePartition == nullptr || !IsValidBlockSize(device.BlockSize))
			return Kernel::IO::BlockIoStatus::InvalidParameters;

		UINT8 sector[MaximumBlockSize];
		const Kernel::IO::BlockIoStatus status = device.ReadBlocks(0, 1, sector);
		if (status != Kernel::IO::BlockIoStatus::Success)
			return status;

		const auto* mbr = reinterpret_cast<const MBRData*>(sector);
		if (mbr->Signature != 0xAA55)
			return Kernel::IO::BlockIoStatus::Unsupported;

		*hasProtectivePartition = FALSE;
		for (UINTN index = 0; index < 4; ++index)
		{
			partitions[index] = mbr->Partitions[index];
			if (partitions[index].PartitionType == 0xEE)
				*hasProtectivePartition = TRUE;
		}
		return Kernel::IO::BlockIoStatus::Success;
	}

	Kernel::IO::BlockIoStatus ReadGptHeader(
		const Kernel::IO::BlockDevice& device,
		GPTHeader* header,
		UINT64* entryArrayByteCount,
		UINT64* entryArraySectorCount)
	{
		if (header == nullptr || entryArrayByteCount == nullptr || entryArraySectorCount == nullptr ||
			!IsValidBlockSize(device.BlockSize) || device.BlockCount < 2)
			return Kernel::IO::BlockIoStatus::InvalidParameters;

		UINT8 sector[MaximumBlockSize];
		const Kernel::IO::BlockIoStatus readStatus = device.ReadBlocks(1, 1, sector);
		if (readStatus != Kernel::IO::BlockIoStatus::Success)
			return readStatus;

		CopyBytes(header, sector, sizeof(*header));
		if (header->signature != GptSignature || header->revision >> 16 != 1 ||
			header->header_size < sizeof(GPTHeader) || header->header_size > device.BlockSize ||
			header->reserved0 != 0 || header->my_lba != 1 || header->alternate_lba <= header->my_lba ||
			header->alternate_lba >= device.BlockCount || header->first_usable_lba <= header->my_lba ||
			header->first_usable_lba > header->last_usable_lba ||
			header->last_usable_lba >= device.BlockCount || header->alternate_lba <= header->last_usable_lba ||
			header->num_partition_entries == 0 || header->num_partition_entries > MaximumGptEntryCount ||
			header->size_partition_entry < sizeof(GPTPartitionEntry) ||
			header->size_partition_entry > MaximumGptEntrySize || (header->size_partition_entry & 7) != 0)
			return Kernel::IO::BlockIoStatus::IoError;

		if (CalculateHeaderCrc32(sector, header->header_size) != header->header_crc32)
			return Kernel::IO::BlockIoStatus::IoError;

		*entryArrayByteCount = static_cast<UINT64>(header->num_partition_entries) * header->size_partition_entry;
		const UINT64 wholeEntryArraySectors = *entryArrayByteCount / device.BlockSize;
		const UINT64 wholeEntryArrayBytes = wholeEntryArraySectors * device.BlockSize;
		*entryArraySectorCount = wholeEntryArraySectors +
			((*entryArrayByteCount != wholeEntryArrayBytes) ? 1 : 0);
		if (*entryArraySectorCount == 0 || header->partition_entry_lba <= header->my_lba ||
			header->partition_entry_lba >= header->first_usable_lba ||
			*entryArraySectorCount > device.BlockCount - header->partition_entry_lba)
			return Kernel::IO::BlockIoStatus::IoError;

		const UINT64 entryArrayEnd = header->partition_entry_lba + *entryArraySectorCount;
		if (entryArrayEnd > header->first_usable_lba || entryArrayEnd > header->alternate_lba)
			return Kernel::IO::BlockIoStatus::IoError;
		return Kernel::IO::BlockIoStatus::Success;
	}

	Kernel::IO::BlockIoStatus ValidateGptEntryArrayCrc(
		const Kernel::IO::BlockDevice& device,
		const GPTHeader& header,
		UINT64 byteCount,
		UINT64 sectorCount)
	{
		UINT8 sector[MaximumBlockSize];
		UINT64 remaining = byteCount;
		UINT32 crc = 0xFFFFFFFFU;
		for (UINT64 index = 0; index < sectorCount; ++index)
		{
			const Kernel::IO::BlockIoStatus status = device.ReadBlocks(header.partition_entry_lba + index, 1, sector);
			if (status != Kernel::IO::BlockIoStatus::Success)
				return status;
			const UINTN bytesToHash = static_cast<UINTN>(remaining < device.BlockSize ? remaining : device.BlockSize);
			crc = UpdateCrc32(crc, sector, bytesToHash);
			remaining -= bytesToHash;
		}
		return remaining == 0 && (crc ^ 0xFFFFFFFFU) == header.partition_entry_array_crc32
			? Kernel::IO::BlockIoStatus::Success : Kernel::IO::BlockIoStatus::IoError;
	}

	Kernel::IO::BlockIoStatus ReadGptEntry(
		const Kernel::IO::BlockDevice& device,
		const GPTHeader& header,
		UINT32 index,
		GPTPartitionEntry* entry)
	{
		if (entry == nullptr || index >= header.num_partition_entries)
			return Kernel::IO::BlockIoStatus::InvalidParameters;

		UINT8 sector[MaximumBlockSize];
		UINT8* entryBytes = reinterpret_cast<UINT8*>(entry);
		UINTN copied = 0;
		const UINT64 entryOffset = static_cast<UINT64>(index) * header.size_partition_entry;
		while (copied < sizeof(*entry))
		{
			const UINT64 currentOffset = entryOffset + copied;
			const UINT64 sectorIndex = currentOffset / device.BlockSize;
			const UINTN sectorOffset = static_cast<UINTN>(currentOffset % device.BlockSize);
			const UINTN remaining = sizeof(*entry) - copied;
			const UINTN chunkSize = remaining < device.BlockSize - sectorOffset ? remaining : device.BlockSize - sectorOffset;
			const Kernel::IO::BlockIoStatus status = device.ReadBlocks(header.partition_entry_lba + sectorIndex, 1, sector);
			if (status != Kernel::IO::BlockIoStatus::Success)
				return status;
			CopyBytes(entryBytes + copied, sector + sectorOffset, chunkSize);
			copied += chunkSize;
		}
		return Kernel::IO::BlockIoStatus::Success;
	}

	void SetGptPartitionInfo(const GPTPartitionEntry& entry, Kernel::IO::Partitions::PartitionInfo& info)
	{
		info = {};
		info.Scheme = Kernel::IO::Partitions::PartitionScheme::GPT;
		info.StartingLba = entry.start_lba;
		info.SectorCount = entry.end_lba - entry.start_lba + 1;
		for (UINTN index = 0; index < 16; ++index)
		{
			info.TypeGuid[index] = entry.partition_type_guid[index];
			info.UniqueGuid[index] = entry.unique_partition_guid[index];
		}
		for (UINTN index = 0; index < 36; ++index)
			info.Name[index] = entry.partition_name[index];
	}

	Kernel::IO::BlockIoStatus ScanGptEntries(
		const Kernel::IO::BlockDevice& device,
		const GPTHeader& header,
		Kernel::IO::Partitions::PartitionInfo* output,
		UINTN capacity,
		UINTN* count)
	{
		if (count == nullptr)
			return Kernel::IO::BlockIoStatus::InvalidParameters;
		*count = 0;
		for (UINT32 index = 0; index < header.num_partition_entries; ++index)
		{
			GPTPartitionEntry entry{};
			const Kernel::IO::BlockIoStatus readStatus = ReadGptEntry(device, header, index, &entry);
			if (readStatus != Kernel::IO::BlockIoStatus::Success)
				return readStatus;
			if (IsGuidZero(entry.partition_type_guid))
				continue;
			if (entry.start_lba < header.first_usable_lba || entry.end_lba < entry.start_lba ||
				entry.end_lba > header.last_usable_lba)
				return Kernel::IO::BlockIoStatus::IoError;

			if (output != nullptr)
			{
				if (*count >= capacity)
					return Kernel::IO::BlockIoStatus::BufferTooSmall;
				const UINT64 sectorCount = entry.end_lba - entry.start_lba + 1;
				for (UINTN existingIndex = 0; existingIndex < *count; ++existingIndex)
					if (RangesOverlap(entry.start_lba, sectorCount, output[existingIndex].StartingLba,
						output[existingIndex].SectorCount))
						return Kernel::IO::BlockIoStatus::IoError;
				SetGptPartitionInfo(entry, output[*count]);
			}
			++*count;
		}
		return Kernel::IO::BlockIoStatus::Success;
	}

	void SetMbrPartitionInfo(const MBRPartitionEntry& entry, UINT64 start, UINT64 count,
		Kernel::IO::Partitions::PartitionInfo& info)
	{
		info = {};
		info.Scheme = Kernel::IO::Partitions::PartitionScheme::MBR;
		info.StartingLba = start;
		info.SectorCount = count;
		info.MbrType = entry.PartitionType;
	}

	Kernel::IO::BlockIoStatus AddMbrPartition(
		const MBRPartitionEntry& entry,
		UINT64 start,
		UINT64 sectorCount,
		Kernel::IO::Partitions::PartitionInfo* output,
		UINTN capacity,
		UINTN* count)
	{
		if (count == nullptr || sectorCount == 0 || start == 0)
			return Kernel::IO::BlockIoStatus::IoError;
		if (output != nullptr)
		{
			if (*count >= capacity)
				return Kernel::IO::BlockIoStatus::BufferTooSmall;
			for (UINTN existingIndex = 0; existingIndex < *count; ++existingIndex)
				if (RangesOverlap(start, sectorCount, output[existingIndex].StartingLba,
					output[existingIndex].SectorCount))
					return Kernel::IO::BlockIoStatus::IoError;
			SetMbrPartitionInfo(entry, start, sectorCount, output[*count]);
		}
		++*count;
		return Kernel::IO::BlockIoStatus::Success;
	}

	Kernel::IO::BlockIoStatus ScanExtendedMbr(
		const Kernel::IO::BlockDevice& device,
		const MBRPartitionEntry& container,
		Kernel::IO::Partitions::PartitionInfo* output,
		UINTN capacity,
		UINTN* count)
	{
		const UINT64 base = container.StartingLBA;
		const UINT64 containerSize = container.SizeInLBA;
		const UINT64 containerEnd = base + containerSize;
		UINT64 visited[MaximumEbrChainDepth]{};
		UINTN visitedCount = 0;
		UINT64 currentEbr = base;
		UINT8 sector[MaximumBlockSize];

		while (TRUE)
		{
			if (visitedCount == MaximumEbrChainDepth || currentEbr < base || currentEbr >= containerEnd)
				return Kernel::IO::BlockIoStatus::Unsupported;
			for (UINTN index = 0; index < visitedCount; ++index)
				if (visited[index] == currentEbr)
					return Kernel::IO::BlockIoStatus::IoError;
			visited[visitedCount++] = currentEbr;

			const Kernel::IO::BlockIoStatus readStatus = device.ReadBlocks(currentEbr, 1, sector);
			if (readStatus != Kernel::IO::BlockIoStatus::Success)
				return readStatus;
			const auto* ebr = reinterpret_cast<const MBRData*>(sector);
			if (ebr->Signature != 0xAA55)
				return Kernel::IO::BlockIoStatus::IoError;
			MBRPartitionEntry entries[4];
			for (UINTN index = 0; index < 4; ++index)
				entries[index] = ebr->Partitions[index];

			const MBRPartitionEntry& logical = entries[0];
			if (logical.PartitionType != 0)
			{
				if (IsExtendedMbrType(logical.PartitionType) || logical.PartitionType == 0xEE ||
					(logical.BootIndicator != 0 && logical.BootIndicator != 0x80) ||
					logical.StartingLBA == 0 || logical.SizeInLBA == 0 || logical.StartingLBA > containerEnd - currentEbr)
					return Kernel::IO::BlockIoStatus::IoError;
				const UINT64 start = currentEbr + logical.StartingLBA;
				if (start >= containerEnd || logical.SizeInLBA > containerEnd - start)
					return Kernel::IO::BlockIoStatus::IoError;
				const Kernel::IO::BlockIoStatus addStatus = AddMbrPartition(
					logical, start, logical.SizeInLBA, output, capacity, count);
				if (addStatus != Kernel::IO::BlockIoStatus::Success)
					return addStatus;
			}

			const MBRPartitionEntry& link = entries[1];
			if (link.PartitionType == 0)
			{
				if (link.StartingLBA != 0 || link.SizeInLBA != 0)
					return Kernel::IO::BlockIoStatus::IoError;
				return Kernel::IO::BlockIoStatus::Success;
			}
			if (!IsExtendedMbrType(link.PartitionType) || link.StartingLBA == 0 || link.SizeInLBA == 0 ||
				link.StartingLBA > containerEnd - base)
				return Kernel::IO::BlockIoStatus::IoError;
			currentEbr = base + link.StartingLBA;
			if (currentEbr >= containerEnd || link.SizeInLBA > containerEnd - currentEbr)
				return Kernel::IO::BlockIoStatus::IoError;
		}
	}

	Kernel::IO::BlockIoStatus ScanMbrPartitions(
		const Kernel::IO::BlockDevice& device,
		const MBRPartitionEntry* primary,
		Kernel::IO::Partitions::PartitionInfo* output,
		UINTN capacity,
		UINTN* count)
	{
		if (primary == nullptr || count == nullptr)
			return Kernel::IO::BlockIoStatus::InvalidParameters;
		*count = 0;
		for (UINTN index = 0; index < 4; ++index)
		{
			const MBRPartitionEntry& entry = primary[index];
			if (entry.PartitionType == 0)
			{
				if (entry.StartingLBA != 0 || entry.SizeInLBA != 0)
					return Kernel::IO::BlockIoStatus::IoError;
				continue;
			}
			if ((entry.BootIndicator != 0 && entry.BootIndicator != 0x80) || entry.StartingLBA == 0 ||
				entry.SizeInLBA == 0 || entry.StartingLBA >= device.BlockCount ||
				entry.SizeInLBA > device.BlockCount - entry.StartingLBA)
				return Kernel::IO::BlockIoStatus::IoError;
			if (entry.PartitionType == 0xEE)
				continue;
			if (IsExtendedMbrType(entry.PartitionType))
			{
				const Kernel::IO::BlockIoStatus status = ScanExtendedMbr(device, entry, output, capacity, count);
				if (status != Kernel::IO::BlockIoStatus::Success)
					return status;
				continue;
			}
			const Kernel::IO::BlockIoStatus status = AddMbrPartition(
				entry, entry.StartingLBA, entry.SizeInLBA, output, capacity, count);
			if (status != Kernel::IO::BlockIoStatus::Success)
				return status;
		}
		return Kernel::IO::BlockIoStatus::Success;
	}
}

namespace Kernel::IO::Partitions
{
	BlockIoStatus PartitionParser::QueryMap(
		const BlockDevice& device,
		PartitionInfo* outBuffer,
		UINTN maxEntries,
		UINTN* entriesFound)
	{
		if (entriesFound == nullptr || outBuffer == nullptr || maxEntries == 0)
			return BlockIoStatus::InvalidParameters;
		*entriesFound = 0;

		MBRPartitionEntry primary[4]{};
		BOOLEAN hasProtectivePartition = FALSE;
		BlockIoStatus status = ReadPrimaryMbr(device, primary, &hasProtectivePartition);
		if (status != BlockIoStatus::Success)
			return status;

		if (hasProtectivePartition)
		{
			GPTHeader header{};
			UINT64 entryArrayByteCount = 0;
			UINT64 entryArraySectorCount = 0;
			status = ReadGptHeader(device, &header, &entryArrayByteCount, &entryArraySectorCount);
			if (status != BlockIoStatus::Success)
				return status;
			status = ValidateGptEntryArrayCrc(device, header, entryArrayByteCount, entryArraySectorCount);
			if (status != BlockIoStatus::Success)
				return status;

			UINTN requiredEntries = 0;
			status = ScanGptEntries(device, header, nullptr, 0, &requiredEntries);
			if (status != BlockIoStatus::Success)
				return status;
			*entriesFound = requiredEntries;
			if (requiredEntries > maxEntries)
				return BlockIoStatus::BufferTooSmall;
			status = ScanGptEntries(device, header, outBuffer, maxEntries, entriesFound);
			if (status != BlockIoStatus::Success)
				*entriesFound = 0;
			return status;
		}

		UINTN requiredEntries = 0;
		status = ScanMbrPartitions(device, primary, nullptr, 0, &requiredEntries);
		if (status != BlockIoStatus::Success)
			return status;
		*entriesFound = requiredEntries;
		if (requiredEntries > maxEntries)
			return BlockIoStatus::BufferTooSmall;
		status = ScanMbrPartitions(device, primary, outBuffer, maxEntries, entriesFound);
		if (status != BlockIoStatus::Success)
			*entriesFound = 0;
		return status;
	}

	BlockIoStatus PartitionBlockDevice::Create(const BlockDevice& parent, const PartitionInfo& partition, PartitionBlockDevice* result)
	{
		if (result == nullptr || parent.Operations == nullptr || parent.BlockSize == 0 || partition.SectorCount == 0)
			return BlockIoStatus::InvalidParameters;
		if (partition.StartingLba >= parent.BlockCount || partition.SectorCount > parent.BlockCount - partition.StartingLba)
			return BlockIoStatus::OutOfRange;

		static const BlockDeviceOperations operations = { Read, Write, Flush };
		result->Parent = &parent;
		result->FirstBlock = partition.StartingLba;
		result->BlockCount = partition.SectorCount;
		result->Device.Context = result;
		result->Device.Operations = &operations;
		result->Device.BlockCount = partition.SectorCount;
		result->Device.BlockSize = parent.BlockSize;
		result->Device.IsReadOnly = parent.IsReadOnly || parent.Operations->Write == nullptr;
		return BlockIoStatus::Success;
	}

	BlockIoStatus PartitionBlockDevice::Read(void* context, UINT64 firstBlock, UINTN blockCount, void* buffer)
	{
		const auto* partition = static_cast<const PartitionBlockDevice*>(context);
		if (partition == nullptr || partition->Parent == nullptr)
			return BlockIoStatus::NotReady;
		if (firstBlock >= partition->BlockCount || blockCount > partition->BlockCount - firstBlock)
			return BlockIoStatus::OutOfRange;
		return partition->Parent->ReadBlocks(partition->FirstBlock + firstBlock, blockCount, buffer);
	}

	BlockIoStatus PartitionBlockDevice::Write(void* context, UINT64 firstBlock, UINTN blockCount, const void* buffer)
	{
		const auto* partition = static_cast<const PartitionBlockDevice*>(context);
		if (partition == nullptr || partition->Parent == nullptr)
			return BlockIoStatus::NotReady;
		if (firstBlock >= partition->BlockCount || blockCount > partition->BlockCount - firstBlock)
			return BlockIoStatus::OutOfRange;
		return partition->Parent->WriteBlocks(partition->FirstBlock + firstBlock, blockCount, buffer);
	}

	BlockIoStatus PartitionBlockDevice::Flush(void* context)
	{
		const auto* partition = static_cast<const PartitionBlockDevice*>(context);
		return partition == nullptr || partition->Parent == nullptr
			? BlockIoStatus::NotReady : partition->Parent->Flush();
	}
}