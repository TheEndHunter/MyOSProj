#include "Ext.h"
#include <System/Environment/Unicode.h>

namespace Kernel::System::IO::FileSystems::Ext
{
	namespace
	{
		constexpr UINT16 ExtMagic = 0xEF53;
		constexpr UINT16 ExtCleanState = 0x0001;
		constexpr UINT32 FeatureCompatHasJournal = 0x0004;
		constexpr UINT32 FeatureIncompatFileType = 0x0002;
		constexpr UINT32 FeatureIncompatRecover = 0x0004;
		constexpr UINT32 FeatureIncompatExtents = 0x0040;
		constexpr UINT32 FeatureIncompat64Bit = 0x0080;
		constexpr UINT32 FeatureIncompatFlexBg = 0x0200;
		constexpr UINT32 FeatureRoCompatSparseSuper = 0x0001;
		constexpr UINT32 FeatureRoCompatLargeFile = 0x0002;
		constexpr UINT16 FileTypeRegular = 0x8000;
		constexpr UINT16 FileTypeDirectory = 0x4000;
		constexpr UINT32 InodeFlagExtents = 0x00080000;
		constexpr UINT32 InodeFlagIndexedDirectory = 0x00001000;
		constexpr UINT16 ExtentHeaderMagic = 0xF30A;
		constexpr UINT16 MaximumExtentDepth = 5;

		UINT16 ReadUInt16(const UINT8* bytes)
		{
			return static_cast<UINT16>(bytes[0] | (static_cast<UINT16>(bytes[1]) << 8));
		}

		UINT32 ReadUInt32(const UINT8* bytes)
		{
			return static_cast<UINT32>(bytes[0]) | (static_cast<UINT32>(bytes[1]) << 8)
				| (static_cast<UINT32>(bytes[2]) << 16) | (static_cast<UINT32>(bytes[3]) << 24);
		}

		UINT64 Minimum(UINT64 left, UINT64 right)
		{
			return left < right ? left : right;
		}

		BOOLEAN EncodeUtf8(const CHAR16* source, UINTN sourceLength, UINT8* destination,
			UINTN destinationCapacity, UINTN* destinationLength)
		{
			if (source == nullptr || destination == nullptr || destinationLength == nullptr)
				return FALSE;
			*destinationLength = 0;

			UINTN sourceOffset = 0;
			while (sourceOffset < sourceLength)
			{
				const Kernel::System::Environment::UnicodeDecodeResult decoded =
					Kernel::System::Environment::Unicode::DecodeUtf16(source + sourceOffset, sourceLength - sourceOffset);
				if (!decoded.IsValid || decoded.CodePoint == 0 || decoded.CodePoint == '/')
					return FALSE;
				sourceOffset += decoded.UnitsConsumed;

				UINT8 encoded[4]{};
				UINTN encodedLength = 0;
				if (decoded.CodePoint <= 0x7F)
				{
					encoded[0] = static_cast<UINT8>(decoded.CodePoint);
					encodedLength = 1;
				}
				else if (decoded.CodePoint <= 0x7FF)
				{
					encoded[0] = static_cast<UINT8>(0xC0 | (decoded.CodePoint >> 6));
					encoded[1] = static_cast<UINT8>(0x80 | (decoded.CodePoint & 0x3F));
					encodedLength = 2;
				}
				else if (decoded.CodePoint <= 0xFFFF)
				{
					encoded[0] = static_cast<UINT8>(0xE0 | (decoded.CodePoint >> 12));
					encoded[1] = static_cast<UINT8>(0x80 | ((decoded.CodePoint >> 6) & 0x3F));
					encoded[2] = static_cast<UINT8>(0x80 | (decoded.CodePoint & 0x3F));
					encodedLength = 3;
				}
				else
				{
					encoded[0] = static_cast<UINT8>(0xF0 | (decoded.CodePoint >> 18));
					encoded[1] = static_cast<UINT8>(0x80 | ((decoded.CodePoint >> 12) & 0x3F));
					encoded[2] = static_cast<UINT8>(0x80 | ((decoded.CodePoint >> 6) & 0x3F));
					encoded[3] = static_cast<UINT8>(0x80 | (decoded.CodePoint & 0x3F));
					encodedLength = 4;
				}

				if (encodedLength > destinationCapacity - *destinationLength)
					return FALSE;
				for (UINTN index = 0; index < encodedLength; ++index)
					destination[(*destinationLength)++] = encoded[index];
			}
			return TRUE;
		}
	}

	Kernel::IO::BlockIoStatus ExtVolume::ReadBytes(UINT64 offset, UINTN length, void* buffer) const
	{
		if (!m_volume.IsValid() || m_volume.Device->BlockSize == 0)
			return Kernel::IO::BlockIoStatus::NotReady;
		if (m_volume.Device->BlockSize > 4096)
			return Kernel::IO::BlockIoStatus::Unsupported;
		if (length != 0 && buffer == nullptr)
			return Kernel::IO::BlockIoStatus::InvalidParameters;
		if (offset > m_volumeSize || length > m_volumeSize - offset)
			return Kernel::IO::BlockIoStatus::OutOfRange;
		if (length == 0)
			return Kernel::IO::BlockIoStatus::Success;

		UINT8 sectorBuffer[4096];
		UINT8* output = static_cast<UINT8*>(buffer);
		UINTN remaining = length;
		const UINT32 deviceBlockSize = m_volume.Device->BlockSize;
		while (remaining != 0)
		{
			const UINT64 sector = offset / deviceBlockSize;
			const UINTN sectorOffset = static_cast<UINTN>(offset % deviceBlockSize);
			const Kernel::IO::BlockIoStatus status = m_volume.ReadBlocks(sector, 1, sectorBuffer);
			if (status != Kernel::IO::BlockIoStatus::Success)
				return status;
			const UINTN bytesThisSector = static_cast<UINTN>(Minimum(deviceBlockSize - sectorOffset, remaining));
			for (UINTN index = 0; index < bytesThisSector; ++index)
				output[index] = sectorBuffer[sectorOffset + index];
			offset += bytesThisSector;
			output += bytesThisSector;
			remaining -= bytesThisSector;
		}
		return Kernel::IO::BlockIoStatus::Success;
	}

	Kernel::IO::BlockIoStatus ExtVolume::ReadBlock(UINT64 blockNumber, void* buffer) const
	{
		if (buffer == nullptr)
			return Kernel::IO::BlockIoStatus::InvalidParameters;
		if (blockNumber >= m_blockCount)
			return Kernel::IO::BlockIoStatus::OutOfRange;
		const UINT64 offset = static_cast<UINT64>(blockNumber) * m_blockSize;
		return ReadBytes(offset, m_blockSize, buffer);
	}

	Kernel::IO::BlockIoStatus ExtVolume::Mount(const Kernel::FileSystem::VolumeHandle& volume, ExtVolume* result)
	{
		if (result == nullptr || !volume.IsValid() || volume.Device->BlockSize < 512 ||
			volume.Device->BlockSize > 4096 || (volume.Device->BlockSize & (volume.Device->BlockSize - 1)) != 0 ||
			volume.BlockCount > MAX_UINT64 / volume.Device->BlockSize)
			return Kernel::IO::BlockIoStatus::InvalidParameters;

		ExtVolume candidate{};
		candidate.m_volume = volume;
		candidate.m_volumeSize = volume.BlockCount * volume.Device->BlockSize;
		UINT8 superBlock[1024]{};
		Kernel::IO::BlockIoStatus status = candidate.ReadBytes(1024, sizeof(superBlock), superBlock);
		if (status != Kernel::IO::BlockIoStatus::Success)
			return status;
		if (ReadUInt16(superBlock + 56) != ExtMagic)
			return Kernel::IO::BlockIoStatus::Unsupported;

		const BOOLEAN has64Bit = (ReadUInt32(superBlock + 96) & FeatureIncompat64Bit) != 0;
		const UINT64 blockCount = static_cast<UINT64>(ReadUInt32(superBlock + 4)) |
			(has64Bit ? static_cast<UINT64>(ReadUInt32(superBlock + 336)) << 32 : 0);
		const UINT32 inodeCount = ReadUInt32(superBlock);
		const UINT32 firstDataBlock = ReadUInt32(superBlock + 20);
		const UINT32 logBlockSize = ReadUInt32(superBlock + 24);
		const UINT16 state = ReadUInt16(superBlock + 58);
		const UINT32 revision = ReadUInt32(superBlock + 76);
		const UINT32 blocksPerGroup = ReadUInt32(superBlock + 32);
		const UINT32 inodesPerGroup = ReadUInt32(superBlock + 40);
		const UINT32 inodeSize = revision == 0 ? 128 : ReadUInt16(superBlock + 88);
		const UINT32 featureCompat = revision == 0 ? 0 : ReadUInt32(superBlock + 92);
		const UINT32 featureIncompat = revision == 0 ? 0 : ReadUInt32(superBlock + 96);
		const UINT32 featureRoCompat = revision == 0 ? 0 : ReadUInt32(superBlock + 100);
		const UINT16 groupDescriptorSize = has64Bit ? ReadUInt16(superBlock + 254) : 32;

		if (revision > 1 || logBlockSize > 2 || blockCount == 0 || blockCount <= firstDataBlock ||
			inodeCount == 0 || blocksPerGroup == 0 ||
			inodesPerGroup == 0 || inodeSize < 128 || inodeSize > 4096 || (inodeSize & 3) != 0 ||
			inodeSize > (1024U << logBlockSize) || firstDataBlock != ((logBlockSize == 0) ? 1U : 0U) ||
			(has64Bit && (groupDescriptorSize < 64 || (groupDescriptorSize & 7) != 0)) ||
			(!has64Bit && groupDescriptorSize != 32))
			return Kernel::IO::BlockIoStatus::InvalidParameters;
		const UINT64 blockSize = 1024ULL << logBlockSize;
		if (groupDescriptorSize > blockSize)
			return Kernel::IO::BlockIoStatus::InvalidParameters;
		if (blockCount > MAX_UINT64 / blockSize)
			return Kernel::IO::BlockIoStatus::InvalidParameters;
		const UINT64 filesystemSize = blockCount * blockSize;
		if (filesystemSize > candidate.m_volumeSize)
			return Kernel::IO::BlockIoStatus::OutOfRange;
		if (state != ExtCleanState)
			return Kernel::IO::BlockIoStatus::NotReady;
		if ((featureIncompat & FeatureIncompatRecover) != 0)
			return Kernel::IO::BlockIoStatus::NotReady;
		if ((featureIncompat & ~(FeatureIncompatFileType | FeatureIncompatExtents |
			FeatureIncompat64Bit | FeatureIncompatFlexBg)) != 0 ||
			(featureRoCompat & ~(FeatureRoCompatSparseSuper | FeatureRoCompatLargeFile)) != 0)
			return Kernel::IO::BlockIoStatus::Unsupported;

		const UINT64 dataBlocks = blockCount - firstDataBlock;
		const UINT64 blockGroups = dataBlocks / blocksPerGroup + (dataBlocks % blocksPerGroup != 0 ? 1 : 0);
		const UINT64 inodeGroups = (static_cast<UINT64>(inodeCount) + inodesPerGroup - 1) / inodesPerGroup;
		if (blockGroups == 0 || blockGroups > MAX_UINT32 || inodeGroups > blockGroups)
			return Kernel::IO::BlockIoStatus::InvalidParameters;

		candidate.m_blockSize = static_cast<UINT32>(blockSize);
		candidate.m_blockCount = blockCount;
		candidate.m_inodeCount = inodeCount;
		candidate.m_blocksPerGroup = blocksPerGroup;
		candidate.m_inodesPerGroup = inodesPerGroup;
		candidate.m_groupCount = static_cast<UINT32>(blockGroups);
		candidate.m_inodeSize = static_cast<UINT16>(inodeSize);
		candidate.m_groupDescriptorSize = groupDescriptorSize;
		candidate.m_featureCompat = featureCompat;
		candidate.m_featureIncompat = featureIncompat;
		candidate.m_featureRoCompat = featureRoCompat;
		Inode rootDirectory{};
		status = candidate.ReadInode(2, &rootDirectory);
		if (status != Kernel::IO::BlockIoStatus::Success)
			return status;
		if ((rootDirectory.Mode & 0xF000) != FileTypeDirectory ||
			(rootDirectory.Flags & InodeFlagIndexedDirectory) != 0)
			return Kernel::IO::BlockIoStatus::Unsupported;
		*result = candidate;
		return Kernel::IO::BlockIoStatus::Success;
	}

	Kernel::IO::BlockIoStatus ExtVolume::ReadInode(UINT32 inodeNumber, Inode* inode) const
	{
		if (!IsMounted())
			return Kernel::IO::BlockIoStatus::NotReady;
		if (inode == nullptr || inodeNumber == 0 || inodeNumber > m_inodeCount)
			return Kernel::IO::BlockIoStatus::InvalidParameters;

		const UINT32 group = (inodeNumber - 1) / m_inodesPerGroup;
		const UINT32 index = (inodeNumber - 1) % m_inodesPerGroup;
		if (group >= m_groupCount)
			return Kernel::IO::BlockIoStatus::OutOfRange;

		const UINT32 firstDataBlock = m_blockSize == 1024 ? 1 : 0;
		const UINT64 descriptorTableBlock = static_cast<UINT64>(firstDataBlock) + 1;
		const UINT64 descriptorOffset = descriptorTableBlock * m_blockSize + static_cast<UINT64>(group) * m_groupDescriptorSize;
		UINT8 descriptor[4096]{};
		Kernel::IO::BlockIoStatus status = ReadBytes(descriptorOffset, m_groupDescriptorSize, descriptor);
		if (status != Kernel::IO::BlockIoStatus::Success)
			return status;
		UINT64 inodeTableBlock = ReadUInt32(descriptor + 8);
		if ((m_featureIncompat & FeatureIncompat64Bit) != 0)
			inodeTableBlock |= static_cast<UINT64>(ReadUInt32(descriptor + 40)) << 32;
		if (inodeTableBlock == 0 || inodeTableBlock >= m_blockCount)
			return Kernel::IO::BlockIoStatus::IoError;

		const UINT64 tableBytes = static_cast<UINT64>(m_inodesPerGroup) * m_inodeSize;
		const UINT64 tableBlocks = (tableBytes + m_blockSize - 1) / m_blockSize;
		if (tableBlocks > m_blockCount - inodeTableBlock)
			return Kernel::IO::BlockIoStatus::OutOfRange;
		const UINT64 inodeOffset = static_cast<UINT64>(inodeTableBlock) * m_blockSize
			+ static_cast<UINT64>(index) * m_inodeSize;
		UINT8 rawInode[4096]{};
		status = ReadBytes(inodeOffset, m_inodeSize, rawInode);
		if (status != Kernel::IO::BlockIoStatus::Success)
			return status;

		Inode parsed{};
		parsed.Mode = ReadUInt16(rawInode);
		parsed.Flags = ReadUInt32(rawInode + 32);
		if (parsed.Mode == 0)
			return Kernel::IO::BlockIoStatus::NotFound;
		parsed.Size = ReadUInt32(rawInode + 4);
		if ((parsed.Mode & 0xF000) == FileTypeRegular && (m_featureRoCompat & FeatureRoCompatLargeFile) != 0)
			parsed.Size |= static_cast<UINT64>(ReadUInt32(rawInode + 108)) << 32;
		for (UINTN blockIndex = 0; blockIndex < 15; ++blockIndex)
			parsed.Blocks[blockIndex] = ReadUInt32(rawInode + 40 + blockIndex * 4);
		parsed.UsesExtents = (parsed.Flags & InodeFlagExtents) != 0;
		if (parsed.UsesExtents && (m_featureIncompat & FeatureIncompatExtents) == 0)
			return Kernel::IO::BlockIoStatus::IoError;
		for (UINTN extentIndex = 0; extentIndex < sizeof(parsed.ExtentRoot); ++extentIndex)
			parsed.ExtentRoot[extentIndex] = rawInode[40 + extentIndex];
		if (parsed.Size > m_volumeSize)
			return Kernel::IO::BlockIoStatus::IoError;
		*inode = parsed;
		return Kernel::IO::BlockIoStatus::Success;
	}

	Kernel::IO::BlockIoStatus ExtVolume::ReadIndirectBlockPointer(UINT32 blockNumber, UINT64 index, UINT32* result) const
	{
		if (result == nullptr)
			return Kernel::IO::BlockIoStatus::InvalidParameters;
		if (blockNumber == 0 || blockNumber >= m_blockCount || index >= m_blockSize / sizeof(UINT32))
			return Kernel::IO::BlockIoStatus::OutOfRange;
		UINT8 rawPointer[sizeof(UINT32)]{};
		const UINT64 offset = static_cast<UINT64>(blockNumber) * m_blockSize + index * sizeof(UINT32);
		const Kernel::IO::BlockIoStatus status = ReadBytes(offset, sizeof(rawPointer), rawPointer);
		if (status != Kernel::IO::BlockIoStatus::Success)
			return status;
		*result = ReadUInt32(rawPointer);
		return *result == 0 || *result < m_blockCount
			? Kernel::IO::BlockIoStatus::Success : Kernel::IO::BlockIoStatus::IoError;
	}

	Kernel::IO::BlockIoStatus ExtVolume::MapFileBlock(const Inode& inode, UINT64 logicalBlock, UINT64* physicalBlock) const
	{
		if (physicalBlock == nullptr)
			return Kernel::IO::BlockIoStatus::InvalidParameters;
		*physicalBlock = 0;
		if (inode.UsesExtents)
			return MapExtentBlock(inode, logicalBlock, physicalBlock);
		if (logicalBlock < 12)
		{
			*physicalBlock = inode.Blocks[logicalBlock];
		}
		else
		{
			logicalBlock -= 12;
			const UINT64 pointersPerBlock = m_blockSize / sizeof(UINT32);
			UINT64 doubleIndirectCapacity = pointersPerBlock * pointersPerBlock;
			UINT64 tripleIndirectCapacity = doubleIndirectCapacity * pointersPerBlock;
			UINT32 firstLevel = 0;
			UINT32 secondLevel = 0;
			UINT32 thirdLevel = 0;
			Kernel::IO::BlockIoStatus status;
			if (logicalBlock < pointersPerBlock)
			{
				if (inode.Blocks[12] == 0)
					return Kernel::IO::BlockIoStatus::Success;
				UINT32 mappedBlock = 0;
				const Kernel::IO::BlockIoStatus indirectStatus = ReadIndirectBlockPointer(inode.Blocks[12], logicalBlock, &mappedBlock);
				*physicalBlock = mappedBlock;
				return indirectStatus;
			}
			logicalBlock -= pointersPerBlock;
			if (logicalBlock < doubleIndirectCapacity)
			{
				if (inode.Blocks[13] == 0)
					return Kernel::IO::BlockIoStatus::Success;
				status = ReadIndirectBlockPointer(inode.Blocks[13], logicalBlock / pointersPerBlock, &firstLevel);
				if (status != Kernel::IO::BlockIoStatus::Success || firstLevel == 0)
					return status;
				status = ReadIndirectBlockPointer(firstLevel, logicalBlock % pointersPerBlock, &secondLevel);
				*physicalBlock = secondLevel;
				return status;
			}
			logicalBlock -= doubleIndirectCapacity;
			if (logicalBlock >= tripleIndirectCapacity)
				return Kernel::IO::BlockIoStatus::OutOfRange;
			if (inode.Blocks[14] == 0)
				return Kernel::IO::BlockIoStatus::Success;
			status = ReadIndirectBlockPointer(inode.Blocks[14], logicalBlock / doubleIndirectCapacity, &firstLevel);
			if (status != Kernel::IO::BlockIoStatus::Success || firstLevel == 0)
				return status;
			const UINT64 remainder = logicalBlock % doubleIndirectCapacity;
			status = ReadIndirectBlockPointer(firstLevel, remainder / pointersPerBlock, &secondLevel);
			if (status != Kernel::IO::BlockIoStatus::Success || secondLevel == 0)
				return status;
			status = ReadIndirectBlockPointer(secondLevel, remainder % pointersPerBlock, &thirdLevel);
			if (status != Kernel::IO::BlockIoStatus::Success)
				return status;
			*physicalBlock = thirdLevel;
		}
		return *physicalBlock == 0 || *physicalBlock < m_blockCount
			? Kernel::IO::BlockIoStatus::Success : Kernel::IO::BlockIoStatus::IoError;
	}

	Kernel::IO::BlockIoStatus ExtVolume::MapExtentBlock(const Inode& inode, UINT64 logicalBlock,
		UINT64* physicalBlock) const
	{
		if (physicalBlock == nullptr)
			return Kernel::IO::BlockIoStatus::InvalidParameters;
		*physicalBlock = 0;
		const UINT8* node = inode.ExtentRoot;
		UINT8 nodeBuffer[4096]{};
		BOOLEAN inodeRoot = TRUE;
		UINT16 previousDepth = 0;
		for (UINTN level = 0; level <= MaximumExtentDepth; ++level)
		{
			const UINTN availableBytes = inodeRoot ? sizeof(inode.ExtentRoot) : m_blockSize;
			if (availableBytes < 12 || ReadUInt16(node) != ExtentHeaderMagic)
				return Kernel::IO::BlockIoStatus::IoError;
			const UINT16 entries = ReadUInt16(node + 2);
			const UINT16 maximumEntries = ReadUInt16(node + 4);
			const UINT16 depth = ReadUInt16(node + 6);
			const UINT16 nodeCapacity = static_cast<UINT16>((availableBytes - 12) / 12);
			if (entries > maximumEntries || maximumEntries > nodeCapacity || depth > MaximumExtentDepth ||
				(level != 0 && (previousDepth == 0 || depth != previousDepth - 1)))
				return Kernel::IO::BlockIoStatus::IoError;
			if (depth == 0)
			{
				UINT64 previousEnd = 0;
				for (UINTN index = 0; index < entries; ++index)
				{
					const UINT8* extent = node + 12 + index * 12;
					const UINT64 logicalStart = ReadUInt32(extent);
					const UINT16 rawLength = ReadUInt16(extent + 4);
					if (rawLength == 0)
						return Kernel::IO::BlockIoStatus::IoError;
					const BOOLEAN uninitialized = rawLength > 0x8000;
					const UINT32 extentLength = uninitialized ? rawLength - 0x8000 : rawLength;
					const UINT64 physicalStart = static_cast<UINT64>(ReadUInt32(extent + 8)) |
						(static_cast<UINT64>(ReadUInt16(extent + 6)) << 32);
					if (extentLength == 0 || (index != 0 && logicalStart < previousEnd) ||
						physicalStart == 0 || physicalStart >= m_blockCount || extentLength > m_blockCount - physicalStart)
						return Kernel::IO::BlockIoStatus::IoError;
					const UINT64 logicalEnd = logicalStart + extentLength;
					if (logicalBlock >= logicalStart && logicalBlock < logicalEnd)
					{
						if (!uninitialized)
							*physicalBlock = physicalStart + (logicalBlock - logicalStart);
						return Kernel::IO::BlockIoStatus::Success;
					}
					previousEnd = logicalEnd;
				}
				return Kernel::IO::BlockIoStatus::Success;
			}
			if (entries == 0)
				return Kernel::IO::BlockIoStatus::Success;

			UINT64 selectedLeaf = 0;
			BOOLEAN hasSelectedLeaf = FALSE;
			UINT64 previousLogical = 0;
			for (UINTN index = 0; index < entries; ++index)
			{
				const UINT8* extentIndex = node + 12 + index * 12;
				const UINT64 firstLogical = ReadUInt32(extentIndex);
				const UINT64 leafBlock = static_cast<UINT64>(ReadUInt32(extentIndex + 4)) |
					(static_cast<UINT64>(ReadUInt16(extentIndex + 8)) << 32);
				if ((index != 0 && firstLogical <= previousLogical) || leafBlock == 0 || leafBlock >= m_blockCount)
					return Kernel::IO::BlockIoStatus::IoError;
				if (firstLogical <= logicalBlock)
				{
					selectedLeaf = leafBlock;
					hasSelectedLeaf = TRUE;
				}
				previousLogical = firstLogical;
			}
			if (!hasSelectedLeaf)
				return Kernel::IO::BlockIoStatus::Success;
			if (level == MaximumExtentDepth)
				return Kernel::IO::BlockIoStatus::IoError;
			const Kernel::IO::BlockIoStatus readStatus = ReadBlock(selectedLeaf, nodeBuffer);
			if (readStatus != Kernel::IO::BlockIoStatus::Success)
				return readStatus;
			node = nodeBuffer;
			inodeRoot = FALSE;
			previousDepth = depth;
		}
		return Kernel::IO::BlockIoStatus::IoError;
	}

	Kernel::IO::BlockIoStatus ExtVolume::FindDirectoryEntry(const Inode& directory, const CHAR16* name,
		UINTN nameLength, UINT32* inodeNumber) const
	{
		if ((directory.Mode & 0xF000) != FileTypeDirectory || name == nullptr || inodeNumber == nullptr)
			return Kernel::IO::BlockIoStatus::InvalidParameters;
		if ((directory.Flags & InodeFlagIndexedDirectory) != 0)
			return Kernel::IO::BlockIoStatus::Unsupported;
		UINT8 encodedName[255]{};
		UINTN encodedNameLength = 0;
		if (!EncodeUtf8(name, nameLength, encodedName, sizeof(encodedName), &encodedNameLength))
			return Kernel::IO::BlockIoStatus::InvalidParameters;

		const UINT64 blockCount = directory.Size / m_blockSize +
			(directory.Size % m_blockSize != 0 ? 1 : 0);
		UINT8 directoryBlock[4096]{};
		for (UINT64 logicalBlock = 0; logicalBlock < blockCount; ++logicalBlock)
		{
			UINT64 physicalBlock = 0;
			Kernel::IO::BlockIoStatus status = MapFileBlock(directory, logicalBlock, &physicalBlock);
			if (status != Kernel::IO::BlockIoStatus::Success)
				return status;
			if (physicalBlock == 0)
				continue;
			status = ReadBlock(physicalBlock, directoryBlock);
			if (status != Kernel::IO::BlockIoStatus::Success)
				return status;

			const UINTN bytesInBlock = static_cast<UINTN>(Minimum(m_blockSize, directory.Size - logicalBlock * m_blockSize));
			UINTN offset = 0;
			while (offset < bytesInBlock)
			{
				if (bytesInBlock - offset < 8)
					return Kernel::IO::BlockIoStatus::IoError;
				const UINT32 entryInode = ReadUInt32(directoryBlock + offset);
				const UINT16 recordLength = ReadUInt16(directoryBlock + offset + 4);
				const UINT16 entryNameLength = (m_featureIncompat & FeatureIncompatFileType) != 0
					? directoryBlock[offset + 6] : ReadUInt16(directoryBlock + offset + 6);
				if (recordLength < 8 || (recordLength & 3) != 0 || recordLength > bytesInBlock - offset ||
					entryNameLength > 255 || entryNameLength > recordLength - 8)
					return Kernel::IO::BlockIoStatus::IoError;
				if (entryInode != 0)
				{
					if (entryInode > m_inodeCount)
						return Kernel::IO::BlockIoStatus::IoError;
					BOOLEAN matches = entryNameLength == encodedNameLength;
					for (UINTN index = 0; matches && index < encodedNameLength; ++index)
					{
						if (encodedName[index] != directoryBlock[offset + 8 + index])
							matches = FALSE;
					}
					if (matches)
					{
						*inodeNumber = entryInode;
						return Kernel::IO::BlockIoStatus::Success;
					}
				}
				offset += recordLength;
			}
		}
		return Kernel::IO::BlockIoStatus::NotFound;
	}

	Kernel::IO::BlockIoStatus ExtVolume::Lookup(const CHAR16* path, ExtFileInformation* information) const
	{
		if (!IsMounted())
			return Kernel::IO::BlockIoStatus::NotReady;
		if (path == nullptr || information == nullptr)
			return Kernel::IO::BlockIoStatus::InvalidParameters;

		Inode current{};
		Kernel::IO::BlockIoStatus status = ReadInode(2, &current);
		if (status != Kernel::IO::BlockIoStatus::Success)
			return status;
		UINT32 currentInode = 2;
		UINTN pathIndex = 0;
		while (path[pathIndex] == u'/' || path[pathIndex] == u'\\')
			++pathIndex;
		while (path[pathIndex] != 0)
		{
			CHAR16 component[256]{};
			UINTN componentLength = 0;
			while (path[pathIndex] != 0 && path[pathIndex] != u'/' && path[pathIndex] != u'\\')
			{
				if (componentLength == 255)
					return Kernel::IO::BlockIoStatus::InvalidParameters;
				component[componentLength++] = path[pathIndex++];
			}
			if (componentLength == 0)
				return Kernel::IO::BlockIoStatus::InvalidParameters;
			UINT32 nextInode = 0;
			status = FindDirectoryEntry(current, component, componentLength, &nextInode);
			if (status != Kernel::IO::BlockIoStatus::Success)
				return status;
			status = ReadInode(nextInode, &current);
			if (status != Kernel::IO::BlockIoStatus::Success)
				return status;
			currentInode = nextInode;
			while (path[pathIndex] == u'/' || path[pathIndex] == u'\\')
				++pathIndex;
		}

		ExtFileInformation parsed{};
		parsed.InodeNumber = currentInode;
		parsed.Mode = current.Mode;
		parsed.Size = current.Size;
		*information = parsed;
		return Kernel::IO::BlockIoStatus::Success;
	}

	Kernel::IO::BlockIoStatus ExtVolume::Enumerate(const CHAR16* path, ExtDirectoryEntry* entries,
		UINTN capacity, UINTN* count) const
	{
		if (count == nullptr || (capacity != 0 && entries == nullptr))
			return Kernel::IO::BlockIoStatus::InvalidParameters;
		*count = 0;
		ExtFileInformation directoryInformation{};
		Kernel::IO::BlockIoStatus status = Lookup(path, &directoryInformation);
		if (status != Kernel::IO::BlockIoStatus::Success)
			return status;
		if ((directoryInformation.Mode & 0xF000) != FileTypeDirectory)
			return Kernel::IO::BlockIoStatus::InvalidParameters;

		Inode directory{};
		status = ReadInode(directoryInformation.InodeNumber, &directory);
		if (status != Kernel::IO::BlockIoStatus::Success)
			return status;
		if ((directory.Flags & InodeFlagIndexedDirectory) != 0)
			return Kernel::IO::BlockIoStatus::Unsupported;
		UINT8 blockBuffer[4096]{};
		const UINT64 blockCount = directory.Size / m_blockSize +
			(directory.Size % m_blockSize != 0 ? 1 : 0);
		for (UINT64 logicalBlock = 0; logicalBlock < blockCount; ++logicalBlock)
		{
			UINT64 physicalBlock = 0;
			status = MapFileBlock(directory, logicalBlock, &physicalBlock);
			if (status != Kernel::IO::BlockIoStatus::Success)
				return status;
			if (physicalBlock == 0)
				continue;
			status = ReadBlock(physicalBlock, blockBuffer);
			if (status != Kernel::IO::BlockIoStatus::Success)
				return status;

			const UINTN bytesInBlock = static_cast<UINTN>(Minimum(m_blockSize, directory.Size - logicalBlock * m_blockSize));
			UINTN offset = 0;
			while (offset < bytesInBlock)
			{
				if (bytesInBlock - offset < 8)
					return Kernel::IO::BlockIoStatus::IoError;
				const UINT32 inodeNumber = ReadUInt32(blockBuffer + offset);
				const UINT16 recordLength = ReadUInt16(blockBuffer + offset + 4);
				const UINT16 nameLength = (m_featureIncompat & FeatureIncompatFileType) != 0
					? blockBuffer[offset + 6] : ReadUInt16(blockBuffer + offset + 6);
				if (recordLength < 8 || (recordLength & 3) != 0 || recordLength > bytesInBlock - offset ||
					(inodeNumber != 0 && nameLength == 0) || nameLength > 255 || nameLength > recordLength - 8)
					return Kernel::IO::BlockIoStatus::IoError;
				if (inodeNumber != 0)
				{
					if (inodeNumber > m_inodeCount)
						return Kernel::IO::BlockIoStatus::IoError;
					const BOOLEAN dotEntry = nameLength == 1 && blockBuffer[offset + 8] == '.';
					const BOOLEAN dotDotEntry = nameLength == 2 && blockBuffer[offset + 8] == '.' && blockBuffer[offset + 9] == '.';
					if (!dotEntry && !dotDotEntry)
					{
						if (*count >= capacity)
							return Kernel::IO::BlockIoStatus::BufferTooSmall;
						ExtDirectoryEntry entry{};
						const auto* utf8Name = reinterpret_cast<const CHAR8*>(blockBuffer + offset + 8);
						UINTN utf8Offset = 0;
						UINTN utf16Length = 0;
						while (utf8Offset < nameLength)
						{
							const Kernel::System::Environment::UnicodeDecodeResult decoded =
								Kernel::System::Environment::Unicode::DecodeUtf8(utf8Name + utf8Offset, nameLength - utf8Offset);
							if (!decoded.IsValid)
								return Kernel::IO::BlockIoStatus::Unsupported;
							if (decoded.CodePoint == 0 || decoded.CodePoint == '/')
								return Kernel::IO::BlockIoStatus::IoError;
							utf8Offset += decoded.UnitsConsumed;
							if (decoded.CodePoint <= 0xFFFF)
							{
								if (utf16Length >= 255)
									return Kernel::IO::BlockIoStatus::IoError;
								entry.Name[utf16Length++] = static_cast<CHAR16>(decoded.CodePoint);
							}
							else
							{
								if (utf16Length > 253)
									return Kernel::IO::BlockIoStatus::IoError;
								const UINT32 supplementary = decoded.CodePoint - 0x10000;
								entry.Name[utf16Length++] = static_cast<CHAR16>(0xD800 + (supplementary >> 10));
								entry.Name[utf16Length++] = static_cast<CHAR16>(0xDC00 + (supplementary & 0x3FF));
							}
						}
						Inode child{};
						status = ReadInode(inodeNumber, &child);
						if (status != Kernel::IO::BlockIoStatus::Success)
							return status;
						entry.Information.InodeNumber = inodeNumber;
						entry.Information.Mode = child.Mode;
						entry.Information.Size = child.Size;
						entries[*count] = entry;
						++*count;
					}
				}
				offset += recordLength;
			}
		}
		return Kernel::IO::BlockIoStatus::Success;
	}

	Kernel::IO::BlockIoStatus ExtVolume::ReadFileAt(const ExtFileInformation& information, UINT64 offset,
		UINTN requested, void* buffer, UINTN* bytesRead) const
	{
		if (bytesRead == nullptr)
			return Kernel::IO::BlockIoStatus::InvalidParameters;
		*bytesRead = 0;
		if (!IsMounted())
			return Kernel::IO::BlockIoStatus::NotReady;
		if (information.InodeNumber == 0 || (information.Mode & 0xF000) != FileTypeRegular)
			return Kernel::IO::BlockIoStatus::InvalidParameters;
		if (offset > information.Size)
			return Kernel::IO::BlockIoStatus::OutOfRange;
		if (offset == information.Size || requested == 0)
			return Kernel::IO::BlockIoStatus::Success;
		if (buffer == nullptr)
			return Kernel::IO::BlockIoStatus::InvalidParameters;

		Inode inode{};
		const Kernel::IO::BlockIoStatus inodeStatus = ReadInode(information.InodeNumber, &inode);
		if (inodeStatus != Kernel::IO::BlockIoStatus::Success)
			return inodeStatus;
		if ((inode.Mode & 0xF000) != FileTypeRegular || inode.Size != information.Size)
			return Kernel::IO::BlockIoStatus::InvalidParameters;

		const UINTN bytesToRead = static_cast<UINTN>(Minimum(information.Size - offset, requested));
		UINTN remaining = bytesToRead;
		UINT8* output = static_cast<UINT8*>(buffer);
		UINT8 blockBuffer[4096];
		while (remaining != 0)
		{
			const UINT64 logicalBlock = offset / m_blockSize;
			const UINTN blockOffset = static_cast<UINTN>(offset % m_blockSize);
			const UINTN bytesThisBlock = static_cast<UINTN>(Minimum(m_blockSize - blockOffset, remaining));
			UINT64 physicalBlock = 0;
			const Kernel::IO::BlockIoStatus mapStatus = MapFileBlock(inode, logicalBlock, &physicalBlock);
			if (mapStatus != Kernel::IO::BlockIoStatus::Success)
				return mapStatus;
			if (physicalBlock == 0)
			{
				for (UINTN index = 0; index < bytesThisBlock; ++index)
					output[index] = 0;
			}
			else
			{
				const Kernel::IO::BlockIoStatus readStatus = ReadBlock(physicalBlock, blockBuffer);
				if (readStatus != Kernel::IO::BlockIoStatus::Success)
					return readStatus;
				for (UINTN index = 0; index < bytesThisBlock; ++index)
					output[index] = blockBuffer[blockOffset + index];
			}
			*bytesRead += bytesThisBlock;
			offset += bytesThisBlock;
			output += bytesThisBlock;
			remaining -= bytesThisBlock;
		}
		return Kernel::IO::BlockIoStatus::Success;
	}
}
