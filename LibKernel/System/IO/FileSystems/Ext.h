#pragma once

#include <TypeDefs.h>
#include <FileSystem/VolumeHandle.h>

namespace Kernel::System::IO::FileSystems::Ext
{
	struct ExtFileInformation
	{
		UINT32 InodeNumber = 0;
		UINT16 Mode = 0;
		UINT64 Size = 0;
	};

	struct ExtDirectoryEntry
	{
		ExtFileInformation Information{};
		CHAR16 Name[256]{};
	};

	class ExtVolume
	{
	private:
		struct Inode
		{
			UINT16 Mode = 0;
			UINT32 Flags = 0;
			UINT64 Size = 0;
			BOOLEAN UsesExtents = FALSE;
			UINT32 Blocks[15]{};
			UINT8 ExtentRoot[60]{};
		};

		Kernel::FileSystem::VolumeHandle m_volume{};
		UINT64 m_volumeSize = 0;
		UINT32 m_blockSize = 0;
		UINT64 m_blockCount = 0;
		UINT32 m_inodeCount = 0;
		UINT32 m_blocksPerGroup = 0;
		UINT32 m_inodesPerGroup = 0;
		UINT32 m_groupCount = 0;
		UINT16 m_inodeSize = 0;
		UINT16 m_groupDescriptorSize = 32;
		UINT32 m_featureCompat = 0;
		UINT32 m_featureIncompat = 0;
		UINT32 m_featureRoCompat = 0;

		Kernel::IO::BlockIoStatus ReadBytes(UINT64 offset, UINTN length, void* buffer) const;
		Kernel::IO::BlockIoStatus ReadBlock(UINT64 blockNumber, void* buffer) const;
		Kernel::IO::BlockIoStatus ReadInode(UINT32 inodeNumber, Inode* inode) const;
		Kernel::IO::BlockIoStatus ReadIndirectBlockPointer(UINT32 blockNumber, UINT64 index, UINT32* result) const;
		Kernel::IO::BlockIoStatus MapFileBlock(const Inode& inode, UINT64 logicalBlock, UINT64* physicalBlock) const;
		Kernel::IO::BlockIoStatus MapExtentBlock(const Inode& inode, UINT64 logicalBlock, UINT64* physicalBlock) const;
		Kernel::IO::BlockIoStatus FindDirectoryEntry(const Inode& directory, const CHAR16* name, UINTN nameLength, UINT32* inodeNumber) const;

	public:
		static Kernel::IO::BlockIoStatus Mount(const Kernel::FileSystem::VolumeHandle& volume, ExtVolume* result);

		bool IsMounted() const { return m_volume.IsValid() && m_blockSize != 0; }
		bool IsJournaled() const { return (m_featureCompat & 0x0004) != 0; }
		UINT32 GetBlockSize() const { return m_blockSize; }
		UINT64 GetBlockCount() const { return m_blockCount; }

		Kernel::IO::BlockIoStatus Lookup(const CHAR16* path, ExtFileInformation* information) const;
		Kernel::IO::BlockIoStatus Enumerate(const CHAR16* path, ExtDirectoryEntry* entries,
			UINTN capacity, UINTN* count) const;
		Kernel::IO::BlockIoStatus ReadFileAt(const ExtFileInformation& information, UINT64 offset,
			UINTN requested, void* buffer, UINTN* bytesRead) const;
	};
}
