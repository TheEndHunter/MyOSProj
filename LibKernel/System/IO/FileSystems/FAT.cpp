#include "FAT.h"
#include <System/IO/Partitions/GPT.h>
#include <System/IO/Partitions/MBR.h>
#include <System/MemoryManagement/Allocator.h>

namespace Kernel::System::IO::FileSystems::FAT
{
	namespace
	{
		bool IsPowerOfTwo(UINT32 value)
		{
			return value != 0 && (value & (value - 1)) == 0;
		}

		UINT32 GetTotalSectors(const FAT16BootSector& boot_sector)
		{
			return boot_sector.total_sectors_16 != 0
				? boot_sector.total_sectors_16
				: boot_sector.total_sectors_32;
		}

		UINT64 GetFAT16RootDirectorySectors(const FAT16BootSector& boot_sector)
		{
			return (static_cast<UINT64>(boot_sector.root_entry_count) * sizeof(FATDirectoryEntry)
				+ boot_sector.bytes_per_sector - 1) / boot_sector.bytes_per_sector;
		}

		UINT32 GetDataClusterCount(UINT32 total_sectors, UINT64 overhead_sectors, UINT32 sectors_per_cluster)
		{
			if (sectors_per_cluster == 0 || overhead_sectors >= total_sectors)
				return 0;
			return static_cast<UINT32>((total_sectors - overhead_sectors) / sectors_per_cluster);
		}

		BOOLEAN MakeShortFileName(const CHAR16* fileName, UINT8 output[11])
		{
			if (fileName == nullptr || fileName[0] == 0)
				return FALSE;
			for (UINTN i = 0; i < 11; ++i) output[i] = ' ';

			UINTN baseLength = 0;
			UINTN extensionLength = 0;
			BOOLEAN inExtension = FALSE;
			for (UINTN i = 0; fileName[i] != 0; ++i)
			{
				if (fileName[i] == u'.' && !inExtension)
				{
					inExtension = TRUE;
					continue;
				}
				if (fileName[i] > 0x7F || fileName[i] == u'.' || fileName[i] == u'/' || fileName[i] == u'\\')
					return FALSE;

				UINT8 character = static_cast<UINT8>(fileName[i]);
				if (character >= 'a' && character <= 'z') character -= 32;
				if (inExtension)
				{
					if (extensionLength == 3) return FALSE;
					output[8 + extensionLength++] = character;
				}
				else
				{
					if (baseLength == 8) return FALSE;
					output[baseLength++] = character;
				}
			}
			return baseLength != 0;
		}

		CHAR16 FoldAsciiCase(CHAR16 character)
		{
			return character >= u'a' && character <= u'z' ? static_cast<CHAR16>(character - 32) : character;
		}

		Kernel::IO::BlockIoStatus ValidateExFATBootRegion(const Kernel::IO::BlockDevice& device,
			UINT64 partitionStartLba)
		{
			UINT8 sectorBuffer[4096]{};
			UINT32 checksum = 0;
			for (UINT64 sectorIndex = 0; sectorIndex < 11; ++sectorIndex)
			{
				const Kernel::IO::BlockIoStatus status = device.ReadBlocks(partitionStartLba + sectorIndex, 1, sectorBuffer);
				if (status != Kernel::IO::BlockIoStatus::Success)
					return status;
				for (UINTN byteIndex = 0; byteIndex < device.BlockSize; ++byteIndex)
				{
					if (sectorIndex == 0 && (byteIndex == 106 || byteIndex == 107 || byteIndex == 112))
						continue;
					checksum = (checksum >> 1) | (checksum << 31);
					checksum += sectorBuffer[byteIndex];
				}
			}
			const Kernel::IO::BlockIoStatus checksumStatus = device.ReadBlocks(partitionStartLba + 11, 1, sectorBuffer);
			if (checksumStatus != Kernel::IO::BlockIoStatus::Success)
				return checksumStatus;
			for (UINTN byteIndex = 0; byteIndex < device.BlockSize; byteIndex += sizeof(UINT32))
			{
				const UINT32 storedChecksum = static_cast<UINT32>(sectorBuffer[byteIndex]) |
					(static_cast<UINT32>(sectorBuffer[byteIndex + 1]) << 8) |
					(static_cast<UINT32>(sectorBuffer[byteIndex + 2]) << 16) |
					(static_cast<UINT32>(sectorBuffer[byteIndex + 3]) << 24);
				if (storedChecksum != checksum)
					return Kernel::IO::BlockIoStatus::IoError;
			}
			return Kernel::IO::BlockIoStatus::Success;
		}

		class ScopedAllocation
		{
		private:
			Kernel::System::MemoryManagement::Allocator& m_allocator;
			void* m_buffer;

		public:
			ScopedAllocation(Kernel::System::MemoryManagement::Allocator& allocator, UINTN size)
				: m_allocator(allocator), m_buffer(allocator.Allocate(size))
			{
			}

			~ScopedAllocation()
			{
				if (m_buffer != nullptr)
					m_allocator.Free(m_buffer);
			}

			void* Get() const { return m_buffer; }
		};
	}

	namespace FAT12Helpers
	{
		bool IsValid(const FAT16BootSector& boot_sector)
		{
			if (boot_sector.boot_signature_word != 0xAA55 || boot_sector.reserved_sectors == 0 ||
				boot_sector.bytes_per_sector < 512 || boot_sector.bytes_per_sector > 4096 ||
				!IsPowerOfTwo(boot_sector.bytes_per_sector) ||
				!IsPowerOfTwo(boot_sector.sectors_per_cluster) || boot_sector.sectors_per_cluster > 128 ||
				boot_sector.fat_count == 0 || boot_sector.fat_count > 2 ||
				boot_sector.root_entry_count == 0 || boot_sector.sectors_per_fat == 0 || GetTotalSectors(boot_sector) == 0)
				return false;

			const UINT64 overheadSectors = boot_sector.reserved_sectors
				+ static_cast<UINT64>(boot_sector.fat_count) * boot_sector.sectors_per_fat
				+ GetFAT16RootDirectorySectors(boot_sector);
			const UINT32 clusterCount = GetDataClusterCount(GetTotalSectors(boot_sector), overheadSectors,
				boot_sector.sectors_per_cluster);
			if (clusterCount == 0 || clusterCount >= 4085)
				return false;
			const UINT64 fatBytes = static_cast<UINT64>(boot_sector.sectors_per_fat) * boot_sector.bytes_per_sector;
			return (fatBytes * 2) / 3 >= static_cast<UINT64>(clusterCount) + 2;
		}

		UINT64 CalculateSectorAddress(UINT32 cluster_number, const FAT16BootSector& boot_sector, UINT64 partition_start_lba)
		{
			if (cluster_number < 2 || !IsValid(boot_sector))
				return 0;
			const UINT64 overheadSectors = boot_sector.reserved_sectors
				+ static_cast<UINT64>(boot_sector.fat_count) * boot_sector.sectors_per_fat
				+ GetFAT16RootDirectorySectors(boot_sector);
			const UINT32 clusterCount = GetDataClusterCount(GetTotalSectors(boot_sector), overheadSectors,
				boot_sector.sectors_per_cluster);
			if (cluster_number > clusterCount + 1)
				return 0;
			const UINT64 sector = partition_start_lba + overheadSectors
				+ static_cast<UINT64>(cluster_number - 2) * boot_sector.sectors_per_cluster;
			return sector < partition_start_lba ? 0 : sector;
		}

		UINT64 GetRootDirectorySector(const FAT16BootSector& boot_sector, UINT64 partition_start_lba)
		{
			if (!IsValid(boot_sector))
				return 0;
			const UINT64 sector = partition_start_lba + boot_sector.reserved_sectors
				+ static_cast<UINT64>(boot_sector.fat_count) * boot_sector.sectors_per_fat;
			return sector < partition_start_lba ? 0 : sector;
		}

		UINT64 GetFATEntrySector(UINT32 cluster_number, const FAT16BootSector& boot_sector, UINT64 partition_start_lba)
		{
			if (cluster_number < 2 || !IsValid(boot_sector))
				return 0;
			const UINT64 overheadSectors = boot_sector.reserved_sectors
				+ static_cast<UINT64>(boot_sector.fat_count) * boot_sector.sectors_per_fat
				+ GetFAT16RootDirectorySectors(boot_sector);
			const UINT32 clusterCount = GetDataClusterCount(GetTotalSectors(boot_sector), overheadSectors,
				boot_sector.sectors_per_cluster);
			if (cluster_number > clusterCount + 1)
				return 0;
			const UINT64 fatOffsetBytes = cluster_number + cluster_number / 2;
			const UINT64 fatSectorIndex = fatOffsetBytes / boot_sector.bytes_per_sector;
			if (fatSectorIndex >= boot_sector.sectors_per_fat)
				return 0;
			const UINT64 sector = partition_start_lba + boot_sector.reserved_sectors + fatSectorIndex;
			return sector < partition_start_lba ? 0 : sector;
		}

		UINT32 GetFATEntryOffset(UINT32 cluster_number, const FAT16BootSector& boot_sector)
		{
			if (boot_sector.bytes_per_sector == 0)
				return 0;
			const UINT64 fatOffsetBytes = cluster_number + cluster_number / 2;
			return static_cast<UINT32>(fatOffsetBytes % boot_sector.bytes_per_sector);
		}

		bool IsEndOfChain(UINT16 fat_entry_value) { return fat_entry_value >= 0x0FF8; }
		bool IsBadCluster(UINT16 fat_entry_value) { return fat_entry_value == 0x0FF7; }
		bool IsFreeCluster(UINT16 fat_entry_value) { return fat_entry_value == 0; }

		Kernel::IO::BlockIoStatus GetNextCluster(const Kernel::IO::BlockDevice& device, UINT32 current_cluster,
			const FAT16BootSector& boot_sector, UINT64 partition_start_lba, UINT8* sector_scratch_pad,
			UINTN scratch_pad_size, UINT32* next_cluster)
		{
			if (next_cluster == nullptr || sector_scratch_pad == nullptr || !IsValid(boot_sector) || current_cluster < 2 ||
				device.BlockSize != boot_sector.bytes_per_sector || scratch_pad_size < device.BlockSize)
				return Kernel::IO::BlockIoStatus::InvalidParameters;
			*next_cluster = 0;

			const UINT64 fatOffsetBytes = current_cluster + current_cluster / 2;
			const UINT64 fatSectorIndex = fatOffsetBytes / boot_sector.bytes_per_sector;
			const UINT64 overheadSectors = boot_sector.reserved_sectors
				+ static_cast<UINT64>(boot_sector.fat_count) * boot_sector.sectors_per_fat
				+ GetFAT16RootDirectorySectors(boot_sector);
			const UINT32 clusterCount = GetDataClusterCount(GetTotalSectors(boot_sector), overheadSectors,
				boot_sector.sectors_per_cluster);
			if (current_cluster > clusterCount + 1 || fatSectorIndex >= boot_sector.sectors_per_fat)
				return Kernel::IO::BlockIoStatus::OutOfRange;
			const UINT64 fatSector = partition_start_lba + boot_sector.reserved_sectors + fatSectorIndex;
			if (fatSector < partition_start_lba)
				return Kernel::IO::BlockIoStatus::OutOfRange;
			Kernel::IO::BlockIoStatus status = device.ReadBlocks(fatSector, 1, sector_scratch_pad);
			if (status != Kernel::IO::BlockIoStatus::Success)
				return status;

			const UINT32 byteOffset = static_cast<UINT32>(fatOffsetBytes % boot_sector.bytes_per_sector);
			const UINT8 firstByte = sector_scratch_pad[byteOffset];
			UINT8 secondByte = 0;
			if (byteOffset + 1 < device.BlockSize)
				secondByte = sector_scratch_pad[byteOffset + 1];
			else
			{
				if (fatSectorIndex + 1 >= boot_sector.sectors_per_fat || fatSector + 1 <= fatSector)
					return Kernel::IO::BlockIoStatus::OutOfRange;
				status = device.ReadBlocks(fatSector + 1, 1, sector_scratch_pad);
				if (status != Kernel::IO::BlockIoStatus::Success)
					return status;
				secondByte = sector_scratch_pad[0];
			}
			const UINT16 packedEntry = (current_cluster & 1) == 0
				? static_cast<UINT16>(firstByte | ((secondByte & 0x0F) << 8))
				: static_cast<UINT16>((firstByte >> 4) | (secondByte << 4));
			*next_cluster = packedEntry & 0x0FFF;
			return Kernel::IO::BlockIoStatus::Success;
		}
	}

	namespace FAT16Helpers
	{
		// ============================================================================
		// FAT16 Helpers Implementation
		// ============================================================================
		UINT64 CalculateSectorAddress(UINT32 cluster_number, const FAT16BootSector& boot_sector, UINT64 partition_start_lba)
		{
			if (cluster_number < 2 || !IsValid(boot_sector)) return 0;
			UINT64 overhead_sectors = boot_sector.reserved_sectors
				+ static_cast<UINT64>(boot_sector.fat_count) * boot_sector.sectors_per_fat
				+ GetFAT16RootDirectorySectors(boot_sector);
			UINT32 cluster_count = GetDataClusterCount(GetTotalSectors(boot_sector), overhead_sectors, boot_sector.sectors_per_cluster);
			if (static_cast<UINT64>(cluster_number) > static_cast<UINT64>(cluster_count) + 1) return 0;
			return partition_start_lba + overhead_sectors
				+ static_cast<UINT64>(cluster_number - 2) * boot_sector.sectors_per_cluster;
		}

		UINT64 GetRootDirectorySector(const FAT16BootSector& boot_sector, UINT64 partition_start_lba)
		{
			return boot_sector.bytes_per_sector == 0 ? 0 : partition_start_lba + boot_sector.reserved_sectors
				+ static_cast<UINT64>(boot_sector.fat_count) * boot_sector.sectors_per_fat;
		}

		UINT64 GetDataRegionSector(const FAT16BootSector& boot_sector, UINT64 partition_start_lba)
		{
			if (boot_sector.bytes_per_sector == 0) return 0;
			return partition_start_lba + boot_sector.reserved_sectors
				+ static_cast<UINT64>(boot_sector.fat_count) * boot_sector.sectors_per_fat
				+ GetFAT16RootDirectorySectors(boot_sector);
		}

		// FIXED: Added missing internal calculation layout maps for FAT16 Allocation Tables (2 bytes per entry)
		UINT64 GetFATEntrySector(UINT32 cluster_number, const FAT16BootSector& boot_sector, UINT64 partition_start_lba)
		{
			if (cluster_number < 2 || !IsValid(boot_sector)) return 0;
			UINT32 cluster_count = GetDataClusterCount(GetTotalSectors(boot_sector),
				boot_sector.reserved_sectors + static_cast<UINT64>(boot_sector.fat_count) * boot_sector.sectors_per_fat
					+ GetFAT16RootDirectorySectors(boot_sector), boot_sector.sectors_per_cluster);
			if (static_cast<UINT64>(cluster_number) > static_cast<UINT64>(cluster_count) + 1) return 0;
			UINT64 fat_offset_bytes = static_cast<UINT64>(cluster_number) * sizeof(UINT16);
			return partition_start_lba + boot_sector.reserved_sectors + fat_offset_bytes / boot_sector.bytes_per_sector;
		}

		UINT32 GetFATEntryOffset(UINT32 cluster_number, const FAT16BootSector& boot_sector)
		{
			return boot_sector.bytes_per_sector == 0
				? 0
				: static_cast<UINT32>((static_cast<UINT64>(cluster_number) * sizeof(UINT16)) % boot_sector.bytes_per_sector);
		}

		bool IsValid(const FAT16BootSector& boot_sector)
		{
			if (boot_sector.boot_signature_word != 0xAA55) return false;
			if (boot_sector.bytes_per_sector < 512 || boot_sector.bytes_per_sector > 4096 || !IsPowerOfTwo(boot_sector.bytes_per_sector)) return false;
			if (!IsPowerOfTwo(boot_sector.sectors_per_cluster) || boot_sector.sectors_per_cluster > 128) return false;
			if (boot_sector.fat_count == 0 || boot_sector.fat_count > 2) return false;
			if (boot_sector.root_entry_count == 0 || boot_sector.sectors_per_fat == 0) return false;
			UINT32 total_sectors = GetTotalSectors(boot_sector);
			UINT64 overhead_sectors = boot_sector.reserved_sectors
				+ static_cast<UINT64>(boot_sector.fat_count) * boot_sector.sectors_per_fat
				+ GetFAT16RootDirectorySectors(boot_sector);
			UINT32 cluster_count = GetDataClusterCount(total_sectors, overhead_sectors, boot_sector.sectors_per_cluster);
			if (cluster_count < 4085 || cluster_count >= 65525) return false;
			if (static_cast<UINT64>(boot_sector.sectors_per_fat) * boot_sector.bytes_per_sector / sizeof(UINT16) < cluster_count + 2) return false;
			return true;
		}

		bool IsEndOfChain(UINT16 fat_entry_value)
		{
			return (fat_entry_value >= 0xFFF8);
		}

		bool IsBadCluster(UINT16 fat_entry_value)
		{
			return (fat_entry_value == 0xFFF7);
		}

		bool IsFreeCluster(UINT16 fat_entry_value)
		{
			return (fat_entry_value == 0x0000);
		}

		Kernel::IO::BlockIoStatus GetNextCluster(const Kernel::IO::BlockDevice& device, UINT32 current_cluster, const FAT16BootSector& boot_sector, UINT64 partition_start_lba, UINT8* sector_scratch_pad, UINTN scratch_pad_size, UINT32* next_cluster)
		{
			if (next_cluster == nullptr || sector_scratch_pad == nullptr || !IsValid(boot_sector) || current_cluster < 2 ||
				device.BlockSize != boot_sector.bytes_per_sector || scratch_pad_size < device.BlockSize)
				return Kernel::IO::BlockIoStatus::InvalidParameters;
			*next_cluster = 0xFFFF;
			UINT64 fat_sector = GetFATEntrySector(current_cluster, boot_sector, partition_start_lba);
			if (fat_sector == 0)
				return Kernel::IO::BlockIoStatus::OutOfRange;
			UINT32 fat_offset = GetFATEntryOffset(current_cluster, boot_sector);
			if (fat_offset + sizeof(UINT16) > device.BlockSize)
				return Kernel::IO::BlockIoStatus::InvalidParameters;
			Kernel::IO::BlockIoStatus status = device.ReadBlocks(fat_sector, 1, sector_scratch_pad);
			if (status != Kernel::IO::BlockIoStatus::Success)
				return status;
			*next_cluster = static_cast<UINT32>(static_cast<UINT16>(sector_scratch_pad[fat_offset]) | (static_cast<UINT16>(sector_scratch_pad[fat_offset + 1]) << 8));
			return Kernel::IO::BlockIoStatus::Success;
		}
	}

	namespace FAT32Helpers
	{
		// ============================================================================
		// FAT32 Helpers Implementation
		// ============================================================================

		UINT64 CalculateSectorAddress(UINT32 cluster_number, const FAT32BootSector& boot_sector, UINT64 partition_start_lba)
		{
			if (cluster_number < 2 || !IsValid(boot_sector)) return 0;
			UINT64 overhead_sectors = boot_sector.reserved_sectors
				+ static_cast<UINT64>(boot_sector.fat_count) * boot_sector.sectors_per_fat_32;
			UINT32 cluster_count = GetDataClusterCount(boot_sector.total_sectors_32,
				overhead_sectors, boot_sector.sectors_per_cluster);
			if (static_cast<UINT64>(cluster_number) > static_cast<UINT64>(cluster_count) + 1) return 0;
			return partition_start_lba + overhead_sectors
				+ static_cast<UINT64>(cluster_number - 2) * boot_sector.sectors_per_cluster;
		}

		UINT64 GetFATEntrySector(UINT32 cluster_number, const FAT32BootSector& boot_sector, UINT64 partition_start_lba)
		{
			if (cluster_number < 2 || !IsValid(boot_sector)) return 0;
			UINT64 overhead_sectors = boot_sector.reserved_sectors
				+ static_cast<UINT64>(boot_sector.fat_count) * boot_sector.sectors_per_fat_32;
			UINT32 cluster_count = GetDataClusterCount(boot_sector.total_sectors_32,
				overhead_sectors, boot_sector.sectors_per_cluster);
			if (cluster_number > cluster_count + 1) return 0;
			UINT64 fat_offset_bytes = static_cast<UINT64>(cluster_number) * sizeof(UINT32);
			return partition_start_lba + boot_sector.reserved_sectors + fat_offset_bytes / boot_sector.bytes_per_sector;
		}

		UINT32 FAT32Helpers::GetFATEntryOffset(UINT32 cluster_number, const FAT32BootSector& boot_sector)
		{
			return boot_sector.bytes_per_sector == 0
				? 0
				: static_cast<UINT32>((static_cast<UINT64>(cluster_number) * sizeof(UINT32)) % boot_sector.bytes_per_sector);
		}

		bool FAT32Helpers::IsValid(const FAT32BootSector& boot_sector)
		{
			if (boot_sector.boot_signature_word != 0xAA55) return false;
			if (boot_sector.bytes_per_sector < 512 || boot_sector.bytes_per_sector > 4096 || !IsPowerOfTwo(boot_sector.bytes_per_sector)) return false;
			if (!IsPowerOfTwo(boot_sector.sectors_per_cluster) || boot_sector.sectors_per_cluster > 128) return false;
			if (boot_sector.fat_count == 0 || boot_sector.fat_count > 2) return false;
			if (boot_sector.root_entry_count != 0 || boot_sector.total_sectors_16 != 0) return false;
			if (boot_sector.sectors_per_fat_16 != 0 || boot_sector.sectors_per_fat_32 == 0 || boot_sector.fs_version != 0) return false;
			if ((boot_sector.mirror_flags & 0x0080) != 0
				&& (boot_sector.mirror_flags & 0x000F) >= boot_sector.fat_count) return false;
			if (boot_sector.root_cluster < 2) return false;
			UINT32 total_sectors = boot_sector.total_sectors_32;
			UINT64 overhead_sectors = boot_sector.reserved_sectors
				+ static_cast<UINT64>(boot_sector.fat_count) * boot_sector.sectors_per_fat_32;
			UINT32 cluster_count = GetDataClusterCount(total_sectors, overhead_sectors, boot_sector.sectors_per_cluster);
			if (cluster_count < 65525 || cluster_count > 0x0FFFFFEE
				|| static_cast<UINT64>(boot_sector.root_cluster) > static_cast<UINT64>(cluster_count) + 1) return false;
			if (static_cast<UINT64>(boot_sector.sectors_per_fat_32) * boot_sector.bytes_per_sector / sizeof(UINT32) < cluster_count + 2) return false;
			return true;
		}

		bool FAT32Helpers::IsEndOfChain(UINT32 fat_entry_value)
		{
			UINT32 masked = fat_entry_value & 0x0FFFFFFF;
			return (masked >= 0x0FFFFFF8);
		}

		bool FAT32Helpers::IsBadCluster(UINT32 fat_entry_value)
		{
			return ((fat_entry_value & 0x0FFFFFFF) == 0x0FFFFFF7);
		}

		bool FAT32Helpers::IsFreeCluster(UINT32 fat_entry_value)
		{
			return ((fat_entry_value & 0x0FFFFFFF) == 0x00000000);
		}

		Kernel::IO::BlockIoStatus GetNextCluster(const Kernel::IO::BlockDevice& device, UINT32 current_cluster, const FAT32BootSector& boot_sector, UINT64 partition_start_lba, UINT8* sector_scratch_pad, UINTN scratch_pad_size, UINT32* next_cluster)
		{
			if (next_cluster == nullptr || sector_scratch_pad == nullptr || !IsValid(boot_sector) || current_cluster < 2 || device.BlockSize != boot_sector.bytes_per_sector || scratch_pad_size < device.BlockSize)
				return Kernel::IO::BlockIoStatus::InvalidParameters;
			*next_cluster = 0x0FFFFFFF;
			UINT64 fat_sector = GetFATEntrySector(current_cluster, boot_sector, partition_start_lba);
			if (fat_sector == 0)
				return Kernel::IO::BlockIoStatus::OutOfRange;
			UINT32 fat_offset = GetFATEntryOffset(current_cluster, boot_sector);
			if (fat_offset + sizeof(UINT32) > device.BlockSize)
				return Kernel::IO::BlockIoStatus::InvalidParameters;
			Kernel::IO::BlockIoStatus status = device.ReadBlocks(fat_sector, 1, sector_scratch_pad);
			if (status != Kernel::IO::BlockIoStatus::Success)
				return status;
			UINT32 raw_entry = static_cast<UINT32>(sector_scratch_pad[fat_offset])
				| (static_cast<UINT32>(sector_scratch_pad[fat_offset + 1]) << 8)
				| (static_cast<UINT32>(sector_scratch_pad[fat_offset + 2]) << 16)
				| (static_cast<UINT32>(sector_scratch_pad[fat_offset + 3]) << 24);
			*next_cluster = raw_entry & 0x0FFFFFFF;
			return Kernel::IO::BlockIoStatus::Success;
		}

	}
	namespace ExFATHelpers
	{
		// ============================================================================
		// exFAT Helpers Implementation
		// ============================================================================

		UINT64 CalculateSectorAddress(UINT32 cluster_number, const ExFATBootSector& boot_sector, UINT64 partition_start_lba)
		{
			if (cluster_number < 2 || !IsValid(boot_sector)
				|| static_cast<UINT64>(cluster_number) >= static_cast<UINT64>(boot_sector.cluster_count) + 2) return 0;
			const UINT64 volumeOffset = static_cast<UINT64>(boot_sector.cluster_heap_offset)
				+ static_cast<UINT64>(cluster_number - 2) * GetSectorsPerCluster(boot_sector);
			return volumeOffset > MAX_UINT64 - partition_start_lba ? 0 : partition_start_lba + volumeOffset;
		}

		UINT32 GetBytesPerSector(const ExFATBootSector& boot_sector)
		{
			return boot_sector.bytes_per_sector_shift >= 9 && boot_sector.bytes_per_sector_shift <= 12
				? 1U << boot_sector.bytes_per_sector_shift
				: 0;
		}

		UINT32 GetSectorsPerCluster(const ExFATBootSector& boot_sector)
		{
			return boot_sector.sectors_per_cluster_shift < 25
				? 1U << boot_sector.sectors_per_cluster_shift
				: 0;
		}

		UINT64 GetBytesPerCluster(const ExFATBootSector& boot_sector)
		{
			return (UINT64)GetBytesPerSector(boot_sector) * GetSectorsPerCluster(boot_sector);
		}

		UINT64 GetExFATEntrySector(UINT32 cluster_number, const ExFATBootSector& boot_sector, UINT64 partition_start_lba)
		{
			if (cluster_number < 2 || !IsValid(boot_sector) ||
				static_cast<UINT64>(cluster_number) >= static_cast<UINT64>(boot_sector.cluster_count) + 2) return 0;
			UINT64 fat_offset_bytes = static_cast<UINT64>(cluster_number) * sizeof(UINT32);
			UINT64 fat_sector = fat_offset_bytes / GetBytesPerSector(boot_sector);
			if (fat_sector >= boot_sector.fat_length)
				return 0;
			const UINT64 activeFatOffset = (boot_sector.volume_flags & 1) != 0 ? boot_sector.fat_length : 0;
			const UINT64 volumeOffset = static_cast<UINT64>(boot_sector.fat_offset) + activeFatOffset + fat_sector;
			return volumeOffset > MAX_UINT64 - partition_start_lba ? 0 : partition_start_lba + volumeOffset;
		}

		UINT32 GetExFATEntryOffset(UINT32 cluster_number, const ExFATBootSector& boot_sector)
		{
			UINT32 bytes_per_sector = GetBytesPerSector(boot_sector);
			return bytes_per_sector == 0
				? 0
				: static_cast<UINT32>((static_cast<UINT64>(cluster_number) * sizeof(UINT32)) % bytes_per_sector);
		}

		bool IsClusterAllocated(UINT32 cluster_number, const UINT8* bitmap_buffer)
		{
			if (cluster_number < 2 || bitmap_buffer == nullptr) return false;
			UINT32 bitmap_index = cluster_number - 2;
			UINT32 byte_offset = bitmap_index / 8;
			UINT8 bit_offset = bitmap_index % 8;
			return (bitmap_buffer[byte_offset] & (1 << bit_offset)) != 0;
		}

		bool IsValid(const ExFATBootSector& boot_sector)
		{
			if (boot_sector.boot_signature_word != 0xAA55) return false;
			for (UINTN index = 0; index < sizeof(boot_sector.must_be_zero); ++index)
				if (boot_sector.must_be_zero[index] != 0) return false;

			const CHAR expected_name[8] = { 'E', 'X', 'F', 'A', 'T', ' ', ' ', ' ' };
			for (int i = 0; i < 8; ++i)
			{
				if (boot_sector.fs_name[i] != expected_name[i]) return false;
			}

			if (boot_sector.bytes_per_sector_shift < 9 || boot_sector.bytes_per_sector_shift > 12) return false;
			if (boot_sector.bytes_per_sector_shift + boot_sector.sectors_per_cluster_shift > 25) return false;
			if (boot_sector.sectors_per_cluster_shift >= 25) return false;
			if (boot_sector.number_of_fats == 0 || boot_sector.number_of_fats > 2) return false;
			if (boot_sector.number_of_fats == 1 && (boot_sector.volume_flags & 1) != 0) return false;
			if (boot_sector.volume_length < 24 || boot_sector.fat_offset < 24 ||
				boot_sector.fat_length == 0 || boot_sector.cluster_count == 0) return false;
			if (boot_sector.root_dir_cluster < 2
				|| static_cast<UINT64>(boot_sector.root_dir_cluster) >= static_cast<UINT64>(boot_sector.cluster_count) + 2) return false;
			const UINT64 bytesPerSector = GetBytesPerSector(boot_sector);
			const UINT64 sectorsPerCluster = GetSectorsPerCluster(boot_sector);
			const UINT64 fatEnd = static_cast<UINT64>(boot_sector.fat_offset)
				+ static_cast<UINT64>(boot_sector.number_of_fats) * boot_sector.fat_length;
			if (fatEnd > boot_sector.cluster_heap_offset) return false;
			const UINT64 clusterHeapSectors = static_cast<UINT64>(boot_sector.cluster_count) * sectorsPerCluster;
			if (boot_sector.cluster_heap_offset > boot_sector.volume_length ||
				clusterHeapSectors > boot_sector.volume_length - boot_sector.cluster_heap_offset) return false;
			const UINT64 requiredFatBytes = (static_cast<UINT64>(boot_sector.cluster_count) + 2) * sizeof(UINT32);
			if (static_cast<UINT64>(boot_sector.fat_length) * bytesPerSector < requiredFatBytes) return false;
			return true;
		}

		bool IsEndOfChain(UINT32 fat_entry_value)
		{
			return (fat_entry_value >= 0xFFFFFFF8);
		}

		bool IsBadCluster(UINT32 fat_entry_value)
		{
			return (fat_entry_value == 0xFFFFFFF7);
		}

		bool IsFreeCluster(UINT32 fat_entry_value)
		{
			return (fat_entry_value == 0x00000000);
		}

		Kernel::IO::BlockIoStatus GetNextCluster(const Kernel::IO::BlockDevice& device, UINT32 current_cluster, const ExFATBootSector& boot_sector, UINT64 partition_start_lba, bool is_contiguous, UINT8* sector_scratch_pad, UINTN scratch_pad_size, UINT32* next_cluster)
		{
			if (next_cluster == nullptr || sector_scratch_pad == nullptr || !IsValid(boot_sector) || current_cluster < 2 ||
				device.BlockSize != GetBytesPerSector(boot_sector) || scratch_pad_size < device.BlockSize)
				return Kernel::IO::BlockIoStatus::InvalidParameters;
			*next_cluster = 0xFFFFFFFF;
			if (static_cast<UINT64>(current_cluster) >= static_cast<UINT64>(boot_sector.cluster_count) + 2)
				return Kernel::IO::BlockIoStatus::OutOfRange;
			if (is_contiguous)
			{
				const UINT64 nextValue = static_cast<UINT64>(current_cluster) + 1;
				if (nextValue >= static_cast<UINT64>(boot_sector.cluster_count) + 2 || nextValue > MAX_UINT32)
					return Kernel::IO::BlockIoStatus::OutOfRange;
				*next_cluster = static_cast<UINT32>(nextValue);
				return Kernel::IO::BlockIoStatus::Success;
			}
			UINT64 fat_sector = GetExFATEntrySector(current_cluster, boot_sector, partition_start_lba);
			if (fat_sector == 0)
				return Kernel::IO::BlockIoStatus::OutOfRange;
			UINT32 fat_offset = GetExFATEntryOffset(current_cluster, boot_sector);
			if (fat_offset + sizeof(UINT32) > device.BlockSize)
				return Kernel::IO::BlockIoStatus::InvalidParameters;
			Kernel::IO::BlockIoStatus status = device.ReadBlocks(fat_sector, 1, sector_scratch_pad);
			if (status != Kernel::IO::BlockIoStatus::Success)
				return status;
			UINT32 raw_entry = static_cast<UINT32>(sector_scratch_pad[fat_offset])
				| (static_cast<UINT32>(sector_scratch_pad[fat_offset + 1]) << 8)
				| (static_cast<UINT32>(sector_scratch_pad[fat_offset + 2]) << 16)
				| (static_cast<UINT32>(sector_scratch_pad[fat_offset + 3]) << 24);
			*next_cluster = raw_entry & 0x0FFFFFFF;
			return Kernel::IO::BlockIoStatus::Success;
		}

		bool AssembleEntrySet(const UINT8* entry_stream_buffer, UINT32 entries_available, AssembledExFATRecord& out_record, UINT32& out_entries_consumed)
		{
			out_record.Clear();
			out_entries_consumed = 0;
			if (entry_stream_buffer == nullptr || entries_available == 0)
				return false;

			const auto* fileEntry = reinterpret_cast<const ExFATFileEntry*>(entry_stream_buffer);
			const UINT32 entryCount = static_cast<UINT32>(fileEntry->secondary_count) + 1;
			if (fileEntry->entry_type != 0x85 || fileEntry->secondary_count < 2 || entryCount > entries_available ||
				fileEntry->reserved1 != 0)
				return false;
			for (UINTN index = 0; index < sizeof(fileEntry->reserved2); ++index)
				if (fileEntry->reserved2[index] != 0)
					return false;

			UINT16 checksum = 0;
			const UINT32 byteCount = entryCount * sizeof(ExFATGenericEntry);
			for (UINT32 index = 0; index < byteCount; ++index)
			{
				if (index == 2 || index == 3)
					continue;
				checksum = static_cast<UINT16>((checksum >> 1) | (checksum << 15));
				checksum = static_cast<UINT16>(checksum + entry_stream_buffer[index]);
			}
			if (checksum != fileEntry->set_checksum)
				return false;

			const ExFATStreamExtensionEntry* stream = nullptr;
			UINT32 nameCharactersWritten = 0;
			UINT32 nameEntryCount = 0;
			CHAR16 fileName[255]{};
			for (UINT32 index = 1; index < entryCount; ++index)
			{
				const auto* generic = reinterpret_cast<const ExFATGenericEntry*>(entry_stream_buffer + index * sizeof(ExFATGenericEntry));
				if ((generic->entry_type & 0xC0) != 0xC0)
					return false;
				if (generic->entry_type == 0xC0)
				{
					if (stream != nullptr || index != 1)
						return false;
					stream = reinterpret_cast<const ExFATStreamExtensionEntry*>(generic);
					if ((stream->general_flags & 0xFC) != 0 || stream->reserved1 != 0 ||
						stream->reserved2 != 0 || stream->reserved3 != 0)
						return false;
				}
				else if (generic->entry_type == 0xC1)
				{
					if (stream == nullptr)
						return false;
					const auto* nameEntry = reinterpret_cast<const ExFATFileNameEntry*>(generic);
					if (nameEntry->general_flags != 0)
						return false;
					++nameEntryCount;
					for (UINTN character = 0; character < 15 && nameCharactersWritten < 255; ++character)
						fileName[nameCharactersWritten++] = nameEntry->file_name[character];
				}
				else if ((generic->entry_type & 0x20) == 0)
				{
					return false;
				}
			}

			if (stream == nullptr || stream->name_length == 0 || stream->name_length > nameCharactersWritten ||
				nameEntryCount != (static_cast<UINT32>(stream->name_length) + 14) / 15 ||
				stream->valid_data_length > stream->file_length ||
				(stream->file_length != 0 && stream->first_cluster < 2))
			{
				out_record.Clear();
				return false;
			}
			for (UINTN index = 0; index < stream->name_length; ++index)
				if (fileName[index] == 0)
					return false;

			out_record.attributes = fileEntry->file_attributes;
			out_record.first_cluster = stream->first_cluster;
			out_record.file_length = stream->file_length;
			out_record.valid_data_length = stream->valid_data_length;
			out_record.is_contiguous = (stream->general_flags & EXFAT_FLAG_NO_FAT_CHAIN) != 0;
			out_record.is_directory = (fileEntry->file_attributes & FAT_ATTR_DIRECTORY) != 0;
			out_record.name_length = stream->name_length;
			for (UINTN index = 0; index < stream->name_length; ++index)
				out_record.file_name[index] = fileName[index];
			out_record.file_name[stream->name_length] = 0;
			out_entries_consumed = entryCount;
			return true;
		}
	}
	// ============================================================================
	// General Volume Identification
	// ============================================================================
	FATType DetectFileSystem(const void* boot_sector_buffer)
	{
		if (boot_sector_buffer == nullptr) return FATType::Unknown;
		const auto* bytes = static_cast<const UINT8*>(boot_sector_buffer);
		if (bytes[510] != 0x55 || bytes[511] != 0xAA) return FATType::Unknown;

		// 1. Check for exFAT signature first (Offset byte 3 to 10)
		const auto* exfat_boot_sector = reinterpret_cast<const ExFATBootSector*>(boot_sector_buffer);
		if (ExFATHelpers::IsValid(*exfat_boot_sector))
		{
			return FATType::ExFAT;
		}

		// 2. Safely parse BPB values (avoiding unaligned pointer casting faults on ARM/strict CPUs)
		UINT16 bytes_per_sec = static_cast<UINT16>(bytes[0x0B] | (bytes[0x0C] << 8));
		UINT8  sec_per_clus = bytes[0x0D];
		UINT16 rsvd_sec_cnt = static_cast<UINT16>(bytes[0x0E] | (bytes[0x0F] << 8));
		UINT8  num_fats = bytes[0x10];
		UINT16 root_ent_cnt = static_cast<UINT16>(bytes[0x11] | (bytes[0x12] << 8));

		UINT16 tot_sec16 = static_cast<UINT16>(bytes[0x13] | (bytes[0x14] << 8));
		UINT16 fat_sz16 = static_cast<UINT16>(bytes[0x16] | (bytes[0x17] << 8));
		UINT32 tot_sec32 = static_cast<UINT32>(bytes[0x20] | (bytes[0x21] << 8) | (bytes[0x22] << 16) | (bytes[0x23] << 24));
		UINT32 fat_sz32 = static_cast<UINT32>(bytes[0x24] | (bytes[0x25] << 8) | (bytes[0x26] << 16) | (bytes[0x27] << 24));

		// Sanity check to prevent division by zero or malformed sectors
		if (bytes_per_sec == 0 || sec_per_clus == 0 || bytes_per_sec < 512 || bytes_per_sec > 4096)
		{
			return FATType::Unknown;
		}

		// 3. Determine true Total Sectors
		UINT32 total_sectors = (tot_sec16 != 0) ? tot_sec16 : tot_sec32;
		if (total_sectors == 0) return FATType::Unknown;

		// 4. Determine true FAT Size (Sectors per FAT)
		UINT32 fat_size = (fat_sz16 != 0) ? fat_sz16 : fat_sz32;
		if (fat_size == 0) return FATType::Unknown;

		// 5. Calculate Root Directory Sectors (Always 0 on FAT32 volumes)
		UINT32 root_dir_sectors = ((root_ent_cnt * 32) + (bytes_per_sec - 1)) / bytes_per_sec;

		// 6. Calculate Data Sectors
		UINT32 non_data_sectors = rsvd_sec_cnt + (static_cast<UINT32>(num_fats) * fat_size) + root_dir_sectors;
		if (total_sectors <= non_data_sectors)
		{
			return FATType::Unknown; // Corrupt filesystem structure or overflow
		}
		UINT32 data_sectors = total_sectors - non_data_sectors;

		// 7. Calculate total Data Clusters
		UINT32 total_clusters = data_sectors / sec_per_clus;

		// 8. Evaluate absolute thresholds defined by Microsoft specification
		if (total_clusters < 4085)
		{
			return FATType::FAT12;
		}
		else if (total_clusters < 65526)
		{
			return FATType::FAT16;
		}
		else
		{
			return FATType::FAT32;
		}
	}

	Kernel::IO::BlockIoStatus FATVolume::Mount(const Kernel::IO::BlockDevice& device, UINT64 partitionStartLba, UINT64 partitionBlockCount, FATVolume* volume)
	{
		if (volume == nullptr || device.BlockSize < 512 || device.BlockSize > 4096 || !IsPowerOfTwo(device.BlockSize) || partitionBlockCount == 0 ||
			partitionStartLba >= device.BlockCount || partitionBlockCount > device.BlockCount - partitionStartLba)
			return Kernel::IO::BlockIoStatus::InvalidParameters;

		UINT8 bootSector[4096];

		const Kernel::IO::BlockIoStatus readStatus = device.ReadBlocks(partitionStartLba, 1, bootSector);
		if (readStatus != Kernel::IO::BlockIoStatus::Success)
			return readStatus;

		FATVolume candidate{};
		candidate.m_device = &device;
		candidate.m_partitionStartLba = partitionStartLba;
		candidate.m_partitionBlockCount = partitionBlockCount;
		candidate.m_type = DetectFileSystem(bootSector);

		UINT64 volumeBlockCount = 0;
		switch (candidate.m_type)
		{
		case FATType::FAT16:
			candidate.m_fat16 = *reinterpret_cast<const FAT16BootSector*>(bootSector);
			if (candidate.m_fat16.bytes_per_sector != device.BlockSize || !FAT16Helpers::IsValid(candidate.m_fat16))
				return Kernel::IO::BlockIoStatus::InvalidParameters;
			volumeBlockCount = GetTotalSectors(candidate.m_fat16);
			break;
		case FATType::FAT32:
			candidate.m_fat32 = *reinterpret_cast<const FAT32BootSector*>(bootSector);
			if (candidate.m_fat32.bytes_per_sector != device.BlockSize || !FAT32Helpers::IsValid(candidate.m_fat32))
				return Kernel::IO::BlockIoStatus::InvalidParameters;
			volumeBlockCount = candidate.m_fat32.total_sectors_32;
			break;
		case FATType::ExFAT:
			candidate.m_exfat = *reinterpret_cast<const ExFATBootSector*>(bootSector);
			if (ExFATHelpers::GetBytesPerSector(candidate.m_exfat) != device.BlockSize ||
				!ExFATHelpers::IsValid(candidate.m_exfat))
				return Kernel::IO::BlockIoStatus::InvalidParameters;
			volumeBlockCount = candidate.m_exfat.volume_length;
			break;
		case FATType::FAT12:
			candidate.m_fat16 = *reinterpret_cast<const FAT16BootSector*>(bootSector);
			if (candidate.m_fat16.bytes_per_sector != device.BlockSize || !FAT12Helpers::IsValid(candidate.m_fat16))
				return Kernel::IO::BlockIoStatus::InvalidParameters;
			volumeBlockCount = GetTotalSectors(candidate.m_fat16);
			break;
		default:
			return Kernel::IO::BlockIoStatus::InvalidParameters;
		}

		if (volumeBlockCount == 0 || volumeBlockCount > partitionBlockCount)
			return Kernel::IO::BlockIoStatus::OutOfRange;
		if (candidate.m_type == FATType::ExFAT)
		{
			const Kernel::IO::BlockIoStatus checksumStatus = ValidateExFATBootRegion(device, partitionStartLba);
			if (checksumStatus != Kernel::IO::BlockIoStatus::Success)
				return checksumStatus;
		}
		*volume = candidate;
		return Kernel::IO::BlockIoStatus::Success;
	}

	Kernel::IO::BlockIoStatus FATVolume::InitializeExFATUpcaseTable(UINT16* table, UINTN entryCount)
	{
		m_exfatUpcaseTable = nullptr;
		constexpr UINTN RequiredEntries = 65536;
		constexpr UINT64 MaximumEncodedSize = RequiredEntries * sizeof(UINT32);
		if (!IsMounted() || m_type != FATType::ExFAT || table == nullptr || entryCount < RequiredEntries)
			return Kernel::IO::BlockIoStatus::InvalidParameters;

		auto* allocator = Kernel::System::MemoryManagement::Allocator::GetInstance();
		if (allocator == nullptr || !allocator->IsInitalized())
			return Kernel::IO::BlockIoStatus::NotReady;

		const UINT32 sectorsPerCluster = ExFATHelpers::GetSectorsPerCluster(m_exfat);
		if (sectorsPerCluster == 0 || m_device->BlockSize != ExFATHelpers::GetBytesPerSector(m_exfat) ||
			m_exfat.root_dir_cluster < 2 ||
			static_cast<UINT64>(m_exfat.root_dir_cluster) >= static_cast<UINT64>(m_exfat.cluster_count) + 2)
			return Kernel::IO::BlockIoStatus::IoError;

		UINT8 sectorBuffer[4096]{};
		ExFATUpcaseTableEntry upcaseEntry{};
		UINT32 cluster = m_exfat.root_dir_cluster;
		UINT32 slowCluster = cluster;
		UINT64 transitions = 0;
		const UINT64 partitionEnd = m_partitionStartLba + m_partitionBlockCount;
		BOOLEAN found = FALSE;
		for (UINT64 clusterIndex = 0; clusterIndex < m_exfat.cluster_count && !found; ++clusterIndex)
		{
			const UINT64 firstSector = ExFATHelpers::CalculateSectorAddress(cluster, m_exfat, m_partitionStartLba);
			if (firstSector < m_partitionStartLba || firstSector >= partitionEnd ||
				sectorsPerCluster > partitionEnd - firstSector)
				return Kernel::IO::BlockIoStatus::OutOfRange;

			for (UINT32 sectorIndex = 0; sectorIndex < sectorsPerCluster && !found; ++sectorIndex)
			{
				const Kernel::IO::BlockIoStatus readStatus = m_device->ReadBlocks(firstSector + sectorIndex, 1, sectorBuffer);
				if (readStatus != Kernel::IO::BlockIoStatus::Success)
					return readStatus;
				const auto* entries = reinterpret_cast<const ExFATGenericEntry*>(sectorBuffer);
				for (UINTN entryIndex = 0; entryIndex < m_device->BlockSize / sizeof(ExFATGenericEntry); ++entryIndex)
				{
					const UINT8 entryType = entries[entryIndex].entry_type;
					if (entryType == 0)
						return Kernel::IO::BlockIoStatus::NotFound;
					if (entryType != 0x82)
						continue;
					upcaseEntry = *reinterpret_cast<const ExFATUpcaseTableEntry*>(&entries[entryIndex]);
					found = TRUE;
					break;
				}
			}
			if (found)
				break;

			UINT32 nextCluster = 0;
			const Kernel::IO::BlockIoStatus nextStatus = ExFATHelpers::GetNextCluster(*m_device, cluster,
				m_exfat, m_partitionStartLba, false, sectorBuffer, sizeof(sectorBuffer), &nextCluster);
			if (nextStatus != Kernel::IO::BlockIoStatus::Success)
				return nextStatus;
			if (ExFATHelpers::IsEndOfChain(nextCluster))
				return Kernel::IO::BlockIoStatus::NotFound;
			if (ExFATHelpers::IsBadCluster(nextCluster) || ExFATHelpers::IsFreeCluster(nextCluster) ||
				nextCluster < 2 || static_cast<UINT64>(nextCluster) >= static_cast<UINT64>(m_exfat.cluster_count) + 2)
				return Kernel::IO::BlockIoStatus::IoError;
			cluster = nextCluster;
			if ((++transitions & 1) == 0)
			{
				UINT32 nextSlowCluster = 0;
				const Kernel::IO::BlockIoStatus slowStatus = ExFATHelpers::GetNextCluster(*m_device, slowCluster,
					m_exfat, m_partitionStartLba, false, sectorBuffer, sizeof(sectorBuffer), &nextSlowCluster);
				if (slowStatus != Kernel::IO::BlockIoStatus::Success || ExFATHelpers::IsEndOfChain(nextSlowCluster) ||
					ExFATHelpers::IsBadCluster(nextSlowCluster) || ExFATHelpers::IsFreeCluster(nextSlowCluster) ||
					nextSlowCluster < 2 ||
					static_cast<UINT64>(nextSlowCluster) >= static_cast<UINT64>(m_exfat.cluster_count) + 2)
					return Kernel::IO::BlockIoStatus::IoError;
				slowCluster = nextSlowCluster;
				if (slowCluster == cluster)
					return Kernel::IO::BlockIoStatus::IoError;
			}
		}
		if (!found)
			return Kernel::IO::BlockIoStatus::IoError;

		if (upcaseEntry.entry_type != 0x82 || upcaseEntry.data_length < sizeof(UINT16) ||
			upcaseEntry.data_length > MaximumEncodedSize || (upcaseEntry.data_length & 1) != 0 ||
			upcaseEntry.data_length > MAX_UINTN || upcaseEntry.first_cluster < 2 ||
			static_cast<UINT64>(upcaseEntry.first_cluster) >= static_cast<UINT64>(m_exfat.cluster_count) + 2)
			return Kernel::IO::BlockIoStatus::IoError;

		ScopedAllocation encodedTable(*allocator, static_cast<UINTN>(upcaseEntry.data_length));
		if (encodedTable.Get() == nullptr)
			return Kernel::IO::BlockIoStatus::IoError;
		UINTN bytesRead = 0;
		const Kernel::IO::BlockIoStatus dataStatus = ReadFileDataAt(upcaseEntry.first_cluster,
			upcaseEntry.data_length, false, 0, static_cast<UINTN>(upcaseEntry.data_length), encodedTable.Get(), &bytesRead);
		if (dataStatus != Kernel::IO::BlockIoStatus::Success || bytesRead != upcaseEntry.data_length)
			return dataStatus == Kernel::IO::BlockIoStatus::Success ? Kernel::IO::BlockIoStatus::IoError : dataStatus;

		const auto* encodedBytes = static_cast<const UINT8*>(encodedTable.Get());
		UINT32 checksum = 0;
		for (UINTN index = 0; index < bytesRead; ++index)
		{
			checksum = (checksum >> 1) | (checksum << 31);
			checksum += encodedBytes[index];
		}
		if (checksum != upcaseEntry.checksum)
			return Kernel::IO::BlockIoStatus::IoError;

		UINTN encodedOffset = 0;
		UINTN outputIndex = 0;
		while (encodedOffset < bytesRead)
		{
			const UINT16 value = static_cast<UINT16>(encodedBytes[encodedOffset]) |
				static_cast<UINT16>(static_cast<UINT16>(encodedBytes[encodedOffset + 1]) << 8);
			encodedOffset += sizeof(UINT16);
			if (value != 0xFFFF)
			{
				if (outputIndex >= RequiredEntries)
					return Kernel::IO::BlockIoStatus::IoError;
				table[outputIndex++] = value;
				continue;
			}
			if (encodedOffset >= bytesRead)
				return Kernel::IO::BlockIoStatus::IoError;
			const UINT16 runLength = static_cast<UINT16>(encodedBytes[encodedOffset]) |
				static_cast<UINT16>(static_cast<UINT16>(encodedBytes[encodedOffset + 1]) << 8);
			encodedOffset += sizeof(UINT16);
			if (runLength == 0 || runLength > RequiredEntries - outputIndex)
				return Kernel::IO::BlockIoStatus::IoError;
			for (UINTN index = 0; index < runLength; ++index)
			{
				table[outputIndex] = static_cast<UINT16>(outputIndex);
				++outputIndex;
			}
		}
		if (outputIndex != RequiredEntries)
			return Kernel::IO::BlockIoStatus::IoError;

		m_exfatUpcaseTable = table;
		return Kernel::IO::BlockIoStatus::Success;
	}

	CHAR16 FATVolume::FoldExFATCase(CHAR16 character) const
	{
		if (m_exfatUpcaseTable != nullptr)
			return static_cast<CHAR16>(m_exfatUpcaseTable[static_cast<UINT16>(character)]);
		return FoldAsciiCase(character);
	}

	Kernel::IO::BlockIoStatus FATVolume::ReadFile(const FATDirectoryEntry& entry, UINTN bufferSize, void* buffer, UINTN* bytesRead) const
	{
		if (m_type == FATType::ExFAT || (entry.attributes & (FAT_ATTR_DIRECTORY | FAT_ATTR_VOLUME_ID)) != 0)
			return Kernel::IO::BlockIoStatus::InvalidParameters;
		if (entry.file_size > bufferSize || entry.file_size > MAX_UINTN)
			return Kernel::IO::BlockIoStatus::OutOfRange;
		return ReadFileAt(entry, 0, static_cast<UINTN>(entry.file_size), buffer, bytesRead);
	}

	Kernel::IO::BlockIoStatus FATVolume::ReadFileAt(const FATDirectoryEntry& entry, UINT64 offset, UINTN requested, void* buffer, UINTN* bytesRead) const
	{
		if ((m_type != FATType::FAT12 && m_type != FATType::FAT16 && m_type != FATType::FAT32) ||
			(entry.attributes & (FAT_ATTR_DIRECTORY | FAT_ATTR_VOLUME_ID)) != 0)
			return Kernel::IO::BlockIoStatus::InvalidParameters;
		const UINT32 firstCluster = m_type == FATType::FAT32 ? entry.GetFirstCluster() : entry.cluster_low;
		return ReadFileDataAt(firstCluster, entry.file_size, false, offset, requested, buffer, bytesRead);
	}

	Kernel::IO::BlockIoStatus FATVolume::ReadFile(const ExFATHelpers::AssembledExFATRecord& entry, UINTN bufferSize, void* buffer, UINTN* bytesRead) const
	{
		if (m_type != FATType::ExFAT || entry.is_directory)
			return Kernel::IO::BlockIoStatus::InvalidParameters;
		if (bytesRead == nullptr)
			return Kernel::IO::BlockIoStatus::InvalidParameters;
		*bytesRead = 0;
		if (entry.file_length > bufferSize || entry.file_length > MAX_UINTN)
			return Kernel::IO::BlockIoStatus::OutOfRange;
		return ReadFileAt(entry, 0, static_cast<UINTN>(entry.file_length), buffer, bytesRead);
	}

	Kernel::IO::BlockIoStatus FATVolume::ReadFileAt(const ExFATHelpers::AssembledExFATRecord& entry, UINT64 offset, UINTN requested, void* buffer, UINTN* bytesRead) const
	{
		if (m_type != FATType::ExFAT || entry.is_directory || bytesRead == nullptr)
			return Kernel::IO::BlockIoStatus::InvalidParameters;
		*bytesRead = 0;
		if (entry.valid_data_length > entry.file_length || offset > entry.file_length)
			return Kernel::IO::BlockIoStatus::InvalidParameters;
		if (offset == entry.file_length || requested == 0)
			return Kernel::IO::BlockIoStatus::Success;
		if (buffer == nullptr)
			return Kernel::IO::BlockIoStatus::InvalidParameters;

		const UINT64 available = entry.file_length - offset;
		const UINTN bytesToRead = static_cast<UINTN>(available < requested ? available : requested);
		UINTN dataBytesRead = 0;
		if (offset < entry.valid_data_length)
		{
			const UINT64 dataAvailable = entry.valid_data_length - offset;
			const UINTN dataRequest = static_cast<UINTN>(dataAvailable < bytesToRead ? dataAvailable : bytesToRead);
			const Kernel::IO::BlockIoStatus status = ReadFileDataAt(entry.first_cluster, entry.valid_data_length,
				entry.is_contiguous, offset, dataRequest, buffer, &dataBytesRead);
			if (status != Kernel::IO::BlockIoStatus::Success)
			{
				*bytesRead = dataBytesRead;
				return status;
			}
		}

		auto* output = static_cast<UINT8*>(buffer);
		for (UINTN index = dataBytesRead; index < bytesToRead; ++index)
			output[index] = 0;
		*bytesRead = bytesToRead;
		return Kernel::IO::BlockIoStatus::Success;
	}

	Kernel::IO::BlockIoStatus FATVolume::ReadRootFile(const CHAR16* fileName, UINTN bufferSize, void* buffer, UINTN* bytesRead) const
	{
		return ReadRootFileInternal(fileName, 0, bufferSize, buffer, bytesRead, TRUE, nullptr);
	}

	Kernel::IO::BlockIoStatus FATVolume::LookupPath(const CHAR16* path, FATFileReference* file) const
	{
		if (!IsMounted())
			return Kernel::IO::BlockIoStatus::NotReady;
		if (path == nullptr || file == nullptr)
			return Kernel::IO::BlockIoStatus::InvalidParameters;
		return m_type == FATType::ExFAT ? ResolveExFATFilePath(path, file) : ResolveFATFilePath(path, file);
	}

	Kernel::IO::BlockIoStatus FATVolume::ResolveExFATFilePath(const CHAR16* path, FATFileReference* file) const
	{
		if (m_type != FATType::ExFAT || path == nullptr || file == nullptr)
			return Kernel::IO::BlockIoStatus::InvalidParameters;
		const CHAR16* cursor = path;
		while (*cursor == u'/' || *cursor == u'\\')
			++cursor;
		if (*cursor == 0)
			return Kernel::IO::BlockIoStatus::InvalidParameters;

		auto* allocator = Kernel::System::MemoryManagement::Allocator::GetInstance();
		if (allocator == nullptr || !allocator->IsInitalized())
			return Kernel::IO::BlockIoStatus::NotReady;
		ScopedAllocation entrySetBuffer(*allocator, 256 * sizeof(ExFATGenericEntry));
		if (entrySetBuffer.Get() == nullptr)
			return Kernel::IO::BlockIoStatus::NotReady;
		UINT8* entrySet = static_cast<UINT8*>(entrySetBuffer.Get());
		UINT8 sectorBuffer[4096]{};
		const UINT32 bytesPerSector = ExFATHelpers::GetBytesPerSector(m_exfat);
		const UINT32 sectorsPerCluster = ExFATHelpers::GetSectorsPerCluster(m_exfat);
		const UINT64 bytesPerCluster = ExFATHelpers::GetBytesPerCluster(m_exfat);
		if (bytesPerSector == 0 || m_device->BlockSize == 0 || bytesPerSector != m_device->BlockSize ||
			sectorsPerCluster == 0 || bytesPerCluster == 0)
			return Kernel::IO::BlockIoStatus::IoError;

		UINT32 directoryCluster = m_exfat.root_dir_cluster;
		UINT64 directoryLength = 0;
		BOOLEAN directoryContiguous = FALSE;
		BOOLEAN isRootDirectory = TRUE;
		while (*cursor != 0)
		{
			CHAR16 component[256]{};
			UINTN componentLength = 0;
			while (*cursor != 0 && *cursor != u'/' && *cursor != u'\\')
			{
				if (componentLength >= 255)
					return Kernel::IO::BlockIoStatus::InvalidParameters;
				component[componentLength++] = *cursor++;
			}
			while (*cursor == u'/' || *cursor == u'\\')
				++cursor;
			const BOOLEAN hasMoreComponents = *cursor != 0;
			if (componentLength == 0 || (componentLength == 1 && component[0] == u'.') ||
				(componentLength == 2 && component[0] == u'.' && component[1] == u'.'))
				return Kernel::IO::BlockIoStatus::InvalidParameters;
			if (directoryCluster < 2 || static_cast<UINT64>(directoryCluster) >= static_cast<UINT64>(m_exfat.cluster_count) + 2)
				return Kernel::IO::BlockIoStatus::IoError;
			if (!isRootDirectory && (directoryLength / bytesPerSector > m_exfat.volume_length ||
				(directoryLength / bytesPerSector == m_exfat.volume_length && directoryLength % bytesPerSector != 0)))
				return Kernel::IO::BlockIoStatus::IoError;

			const UINT64 directoryClusterLimit = isRootDirectory ? m_exfat.cluster_count
				: directoryLength / bytesPerCluster + (directoryLength % bytesPerCluster != 0 ? 1 : 0);
			if (directoryClusterLimit > m_exfat.cluster_count)
				return Kernel::IO::BlockIoStatus::IoError;
			UINT32 cluster = directoryCluster;
			UINT32 slowCluster = directoryCluster;
			UINT64 transitions = 0;
			UINT64 directoryBytesRead = 0;
			UINT32 pendingEntries = 0;
			UINT32 requiredEntries = 0;
			BOOLEAN directoryEnded = FALSE;
			BOOLEAN found = FALSE;
			ExFATHelpers::AssembledExFATRecord foundRecord{};

			for (UINT64 clusterIndex = 0; clusterIndex < directoryClusterLimit && !found && !directoryEnded; ++clusterIndex)
			{
				const UINT64 firstSector = ExFATHelpers::CalculateSectorAddress(cluster, m_exfat, m_partitionStartLba);
				if (firstSector == 0)
					return Kernel::IO::BlockIoStatus::OutOfRange;
				for (UINT32 sectorIndex = 0; sectorIndex < sectorsPerCluster && !found && !directoryEnded; ++sectorIndex)
				{
					if (!isRootDirectory && directoryBytesRead >= directoryLength)
						break;
					Kernel::IO::BlockIoStatus status = m_device->ReadBlocks(firstSector + sectorIndex, 1, sectorBuffer);
					if (status != Kernel::IO::BlockIoStatus::Success)
						return status;
					UINTN bytesToScan = bytesPerSector;
					if (!isRootDirectory && directoryLength - directoryBytesRead < bytesToScan)
						bytesToScan = static_cast<UINTN>(directoryLength - directoryBytesRead);
					if (bytesToScan % sizeof(ExFATGenericEntry) != 0)
						return Kernel::IO::BlockIoStatus::IoError;
					const auto* sectorEntries = reinterpret_cast<const ExFATGenericEntry*>(sectorBuffer);
					const UINTN entryCount = bytesToScan / sizeof(ExFATGenericEntry);
					for (UINTN entryIndex = 0; entryIndex < entryCount && !found && !directoryEnded; ++entryIndex)
					{
						const UINT8* currentEntry = reinterpret_cast<const UINT8*>(&sectorEntries[entryIndex]);
						if (pendingEntries == 0)
						{
							if (sectorEntries[entryIndex].entry_type == 0)
							{
								directoryEnded = TRUE;
								break;
							}
							if (sectorEntries[entryIndex].entry_type != 0x85)
								continue;
							requiredEntries = static_cast<UINT32>(reinterpret_cast<const ExFATFileEntry*>(currentEntry)->secondary_count) + 1;
							if (requiredEntries < 3 || requiredEntries > 256)
							{
								requiredEntries = 0;
								continue;
							}
						}
						if (sectorEntries[entryIndex].entry_type == 0)
							return Kernel::IO::BlockIoStatus::IoError;
						for (UINTN byte = 0; byte < sizeof(ExFATGenericEntry); ++byte)
							entrySet[pendingEntries * sizeof(ExFATGenericEntry) + byte] = currentEntry[byte];
						++pendingEntries;
						if (pendingEntries == requiredEntries)
						{
							ExFATHelpers::AssembledExFATRecord record{};
							UINT32 consumedEntries = 0;
							if (ExFATHelpers::AssembleEntrySet(entrySet, pendingEntries, record, consumedEntries) &&
								consumedEntries == pendingEntries && record.name_length == componentLength)
							{
								BOOLEAN matches = TRUE;
								for (UINTN character = 0; character < componentLength; ++character)
					if (FoldExFATCase(record.file_name[character]) != FoldExFATCase(component[character]))
								matches = FALSE;
								if (matches)
								{
									foundRecord = record;
									found = TRUE;
								}
							}
							pendingEntries = 0;
							requiredEntries = 0;
						}
					}
					const UINT64 bytesScanned = bytesToScan;
					directoryBytesRead += bytesScanned;
				}
				if (found || directoryEnded || (!isRootDirectory && directoryBytesRead >= directoryLength))
					break;

				if (!directoryContiguous && !isRootDirectory && directoryBytesRead < directoryLength)
				{
					UINT32 nextCluster = 0;
					const Kernel::IO::BlockIoStatus status = ExFATHelpers::GetNextCluster(*m_device, cluster,
						m_exfat, m_partitionStartLba, FALSE, sectorBuffer, sizeof(sectorBuffer), &nextCluster);
					if (status != Kernel::IO::BlockIoStatus::Success)
						return status;
					if (ExFATHelpers::IsEndOfChain(nextCluster))
						return Kernel::IO::BlockIoStatus::IoError;
					if (ExFATHelpers::IsBadCluster(nextCluster) || ExFATHelpers::IsFreeCluster(nextCluster) ||
						nextCluster < 2 || static_cast<UINT64>(nextCluster) >= static_cast<UINT64>(m_exfat.cluster_count) + 2)
						return Kernel::IO::BlockIoStatus::IoError;
					cluster = nextCluster;
					if ((++transitions & 1) == 0)
					{
						UINT32 nextSlowCluster = 0;
						const Kernel::IO::BlockIoStatus slowStatus = ExFATHelpers::GetNextCluster(*m_device, slowCluster,
							m_exfat, m_partitionStartLba, FALSE, sectorBuffer, sizeof(sectorBuffer), &nextSlowCluster);
						if (slowStatus != Kernel::IO::BlockIoStatus::Success)
							return slowStatus;
						if (ExFATHelpers::IsEndOfChain(nextSlowCluster) || nextSlowCluster < 2 ||
							static_cast<UINT64>(nextSlowCluster) >= static_cast<UINT64>(m_exfat.cluster_count) + 2)
							return Kernel::IO::BlockIoStatus::IoError;
						slowCluster = nextSlowCluster;
						if (slowCluster == cluster)
							return Kernel::IO::BlockIoStatus::IoError;
					}
				}
				else if (directoryContiguous)
				{
					if (clusterIndex + 1 >= directoryClusterLimit)
						break;
					if (cluster == MAX_UINT32)
						return Kernel::IO::BlockIoStatus::IoError;
					++cluster;
					if (static_cast<UINT64>(cluster) >= static_cast<UINT64>(m_exfat.cluster_count) + 2)
						return Kernel::IO::BlockIoStatus::IoError;
				}
				else
				{
					UINT32 nextCluster = 0;
					const Kernel::IO::BlockIoStatus status = ExFATHelpers::GetNextCluster(*m_device, cluster,
						m_exfat, m_partitionStartLba, FALSE, sectorBuffer, sizeof(sectorBuffer), &nextCluster);
					if (status != Kernel::IO::BlockIoStatus::Success)
						return status;
					if (ExFATHelpers::IsEndOfChain(nextCluster))
						break;
					if (ExFATHelpers::IsBadCluster(nextCluster) || ExFATHelpers::IsFreeCluster(nextCluster) ||
						nextCluster < 2 || static_cast<UINT64>(nextCluster) >= static_cast<UINT64>(m_exfat.cluster_count) + 2)
						return Kernel::IO::BlockIoStatus::IoError;
					cluster = nextCluster;
					if ((++transitions & 1) == 0)
					{
						UINT32 nextSlowCluster = 0;
						const Kernel::IO::BlockIoStatus slowStatus = ExFATHelpers::GetNextCluster(*m_device, slowCluster,
							m_exfat, m_partitionStartLba, FALSE, sectorBuffer, sizeof(sectorBuffer), &nextSlowCluster);
						if (slowStatus != Kernel::IO::BlockIoStatus::Success)
							return slowStatus;
						if (ExFATHelpers::IsEndOfChain(nextSlowCluster) || nextSlowCluster < 2 ||
							static_cast<UINT64>(nextSlowCluster) >= static_cast<UINT64>(m_exfat.cluster_count) + 2)
							return Kernel::IO::BlockIoStatus::IoError;
						slowCluster = nextSlowCluster;
						if (slowCluster == cluster)
							return Kernel::IO::BlockIoStatus::IoError;
					}
				}
			}
			if (!found)
				return Kernel::IO::BlockIoStatus::NotFound;
			if (hasMoreComponents)
			{
				if (!foundRecord.is_directory)
					return Kernel::IO::BlockIoStatus::NotFound;
				if (foundRecord.file_length == 0)
					return Kernel::IO::BlockIoStatus::NotFound;
				directoryCluster = foundRecord.first_cluster;
				directoryLength = foundRecord.file_length;
				directoryContiguous = foundRecord.is_contiguous;
				isRootDirectory = FALSE;
				continue;
			}
			file->Type = m_type;
			file->ExFatEntry = foundRecord;
			return Kernel::IO::BlockIoStatus::Success;
		}
		return Kernel::IO::BlockIoStatus::InvalidParameters;
	}
	Kernel::IO::BlockIoStatus FATVolume::MountFirstRecognizedVolume(const Kernel::IO::BlockDevice& device, FATVolume* volume)
	{
		if (volume == nullptr || device.BlockSize < 512 || device.BlockSize > 4096 || !IsPowerOfTwo(device.BlockSize) || device.BlockCount == 0)
			return Kernel::IO::BlockIoStatus::InvalidParameters;

		FATVolume candidate{};
		if (Mount(device, 0, device.BlockCount, &candidate) == Kernel::IO::BlockIoStatus::Success)
		{
			*volume = candidate;
			return Kernel::IO::BlockIoStatus::Success;
		}

		UINT8 sector[4096];
		Kernel::IO::BlockIoStatus status = device.ReadBlocks(0, 1, sector);
		if (status != Kernel::IO::BlockIoStatus::Success)
			return status;
		const auto* mbr = reinterpret_cast<const MBRData*>(sector);
		if (mbr->Signature != 0xAA55)
			return Kernel::IO::BlockIoStatus::Unsupported;

		BOOLEAN hasProtectivePartition = FALSE;
		for (const auto& partition : mbr->Partitions)
		{
			if (partition.PartitionType == 0xEE)
			{
				hasProtectivePartition = TRUE;
				continue;
			}
			if (partition.PartitionType == 0 || partition.SizeInLBA == 0)
				continue;
			status = Mount(device, partition.StartingLBA, partition.SizeInLBA, &candidate);
			if (status == Kernel::IO::BlockIoStatus::Success)
			{
				*volume = candidate;
				return Kernel::IO::BlockIoStatus::Success;
			}
		}

		if (!hasProtectivePartition || device.BlockCount <= 1)
			return Kernel::IO::BlockIoStatus::Unsupported;

		status = device.ReadBlocks(1, 1, sector);
		if (status != Kernel::IO::BlockIoStatus::Success)
			return status;
		const auto* gpt = reinterpret_cast<const GPTHeader*>(sector);
		constexpr UINT64 GptSignature = 0x5452415020494645;
		if (gpt->signature != GptSignature || gpt->header_size < sizeof(GPTHeader) || gpt->header_size > device.BlockSize ||
			gpt->partition_entry_lba >= device.BlockCount || gpt->num_partition_entries > 4096 ||
			gpt->size_partition_entry != sizeof(GPTPartitionEntry))
			return Kernel::IO::BlockIoStatus::Unsupported;

		const UINT64 entriesPerSector = device.BlockSize / sizeof(GPTPartitionEntry);
		for (UINT32 firstEntry = 0; firstEntry < gpt->num_partition_entries;)
		{
			const UINT64 tableSector = gpt->partition_entry_lba + firstEntry / entriesPerSector;
			if (tableSector >= device.BlockCount)
				return Kernel::IO::BlockIoStatus::OutOfRange;
			status = device.ReadBlocks(tableSector, 1, sector);
			if (status != Kernel::IO::BlockIoStatus::Success)
				return status;
			const UINT32 entriesThisSector = static_cast<UINT32>(
				((gpt->num_partition_entries - firstEntry) < entriesPerSector)
				? (gpt->num_partition_entries - firstEntry)
				: entriesPerSector);
			for (UINT32 localIndex = 0; localIndex < entriesThisSector; ++localIndex)
			{
				const auto* partition = reinterpret_cast<const GPTPartitionEntry*>(sector + localIndex * sizeof(GPTPartitionEntry));
				if (partition->start_lba == 0 || partition->end_lba < partition->start_lba || partition->end_lba >= device.BlockCount)
					continue;
				const UINT64 partitionBlockCount = partition->end_lba - partition->start_lba + 1;
				status = Mount(device, partition->start_lba, partitionBlockCount, &candidate);
				if (status == Kernel::IO::BlockIoStatus::Success)
				{
					*volume = candidate;
					return Kernel::IO::BlockIoStatus::Success;
				}
			}
			firstEntry += entriesThisSector;
		}
		return Kernel::IO::BlockIoStatus::Unsupported;
	}
	Kernel::IO::BlockIoStatus FATVolume::ReadRootFileAt(
		const CHAR16* fileName,
		UINT64 offset,
		UINTN requested,
		void* buffer,
		UINTN* bytesRead,
		FATFileReference* cachedFile) const
	{
		return ReadRootFileInternal(fileName, offset, requested, buffer, bytesRead, FALSE, cachedFile);
	}

	Kernel::IO::BlockIoStatus FATVolume::ResolveFATFilePath(const CHAR16* path, FATFileReference* file) const
	{
		if (path == nullptr || file == nullptr || (m_type != FATType::FAT12 && m_type != FATType::FAT16 && m_type != FATType::FAT32))
			return Kernel::IO::BlockIoStatus::InvalidParameters;
		const UINT32 sectorsPerCluster = m_type == FATType::FAT32 ? m_fat32.sectors_per_cluster : m_fat16.sectors_per_cluster;
		const UINT64 volumeSectors = m_type == FATType::FAT32 ? m_fat32.total_sectors_32 : GetTotalSectors(m_fat16);
		if (sectorsPerCluster == 0 || volumeSectors == 0)
			return Kernel::IO::BlockIoStatus::IoError;
		const UINT64 maximumClusters = volumeSectors / sectorsPerCluster;
		UINT32 directoryCluster = m_type == FATType::FAT32 ? m_fat32.root_cluster : 0;
		BOOLEAN fixedRoot = m_type == FATType::FAT12 || m_type == FATType::FAT16;
		const CHAR16* cursor = path;
		while (*cursor == u'/' || *cursor == u'\\')
			++cursor;
		if (*cursor == 0)
			return Kernel::IO::BlockIoStatus::InvalidParameters;

		UINT8 sectorBuffer[4096];
		while (*cursor != 0)
		{
			CHAR16 component[256]{};
			UINTN componentLength = 0;
			while (*cursor != 0 && *cursor != u'/' && *cursor != u'\\')
			{
				if (componentLength >= 255)
					return Kernel::IO::BlockIoStatus::InvalidParameters;
				component[componentLength++] = *cursor++;
			}
			while (*cursor == u'/' || *cursor == u'\\')
				++cursor;
			const BOOLEAN hasMoreComponents = *cursor != 0;
			if (componentLength == 0 || (componentLength == 1 && component[0] == u'.') ||
				(componentLength == 2 && component[0] == u'.' && component[1] == u'.'))
				return Kernel::IO::BlockIoStatus::InvalidParameters;

			UINT8 requestedName[11]{};
			const BOOLEAN shortNameValid = MakeShortFileName(component, requestedName);
			FATDirectoryEntry foundEntry{};
			BOOLEAN found = FALSE;
			BOOLEAN directoryEnded = FALSE;
			CHAR16 longName[260]{};
			UINT8 longNameChecksum = 0;
			UINT8 expectedSequence = 0;
			BOOLEAN longNameActive = FALSE;
			auto resetLongName = [&]()
			{
				for (UINTN index = 0; index < sizeof(longName) / sizeof(longName[0]); ++index)
					longName[index] = 0;
				longNameChecksum = 0;
				expectedSequence = 0;
				longNameActive = FALSE;
			};
			auto scanSector = [&](UINT64 sector) -> Kernel::IO::BlockIoStatus
			{
				if (sector < m_partitionStartLba || sector >= m_partitionStartLba + m_partitionBlockCount)
					return Kernel::IO::BlockIoStatus::OutOfRange;
				const Kernel::IO::BlockIoStatus readStatus = m_device->ReadBlocks(sector, 1, sectorBuffer);
				if (readStatus != Kernel::IO::BlockIoStatus::Success)
					return readStatus;
				const auto* entries = reinterpret_cast<const FATDirectoryEntry*>(sectorBuffer);
				for (UINTN entryIndex = 0; entryIndex < m_device->BlockSize / sizeof(FATDirectoryEntry); ++entryIndex)
				{
					const FATDirectoryEntry& entry = entries[entryIndex];
					if (static_cast<UINT8>(entry.filename[0]) == 0)
					{
						directoryEnded = TRUE;
						return Kernel::IO::BlockIoStatus::Success;
					}
					if (static_cast<UINT8>(entry.filename[0]) == 0xE5)
					{
						resetLongName();
						continue;
					}
					if (entry.attributes == FAT_ATTR_LONG_NAME)
					{
						const auto& lfnEntry = reinterpret_cast<const FATLongNameEntry&>(entry);
						const UINT8 rawSequence = lfnEntry.sequence_number;
						const UINT8 sequence = rawSequence & 0x1F;
						if ((rawSequence & 0x40) != 0)
						{
							resetLongName();
							if ((rawSequence & 0xA0) != 0 || sequence == 0 || sequence > 20)
								continue;
							longNameActive = TRUE;
							longNameChecksum = lfnEntry.checksum;
							expectedSequence = sequence;
						}
						if (!longNameActive || sequence == 0 || sequence != expectedSequence ||
							lfnEntry.checksum != longNameChecksum || (rawSequence & 0xA0) != 0 ||
							lfnEntry.reserved1 != 0 || lfnEntry.reserved2 != 0)
						{
							resetLongName();
							continue;
						}
						CHAR16 characters[13]{};
						DirectoryHelpers::ExtractLFNChars(lfnEntry, characters);
						BOOLEAN terminatorSeen = FALSE;
						for (UINTN characterIndex = 0; characterIndex < 13; ++characterIndex)
						{
							const UINTN destinationIndex = static_cast<UINTN>(sequence - 1) * 13 + characterIndex;
							if (characters[characterIndex] == 0 || characters[characterIndex] == 0xFFFF)
							{
								longName[destinationIndex] = 0;
								terminatorSeen = TRUE;
							}
							else if (terminatorSeen || destinationIndex >= 255)
							{
								resetLongName();
								break;
							}
							else
								longName[destinationIndex] = characters[characterIndex];
						}
						if (longNameActive)
							--expectedSequence;
						continue;
					}

					BOOLEAN longNameMatches = FALSE;
					if (longNameActive && expectedSequence == 0 && longNameChecksum == DirectoryHelpers::CalculateSFNChecksum(entry))
					{
						UINTN nameLength = 0;
						while (nameLength < 255 && longName[nameLength] != 0)
							++nameLength;
						longNameMatches = nameLength == componentLength;
						for (UINTN index = 0; longNameMatches && index < nameLength; ++index)
							if (FoldAsciiCase(longName[index]) != FoldAsciiCase(component[index]))
								longNameMatches = FALSE;
					}
					resetLongName();
					if ((entry.attributes & (FAT_ATTR_DIRECTORY | FAT_ATTR_VOLUME_ID)) == FAT_ATTR_VOLUME_ID)
						continue;
					BOOLEAN shortNameMatches = shortNameValid;
					for (UINTN index = 0; shortNameMatches && index < 8; ++index)
					{
						UINT8 value = static_cast<UINT8>(entry.filename[index]);
						if (value >= 'a' && value <= 'z') value -= 32;
						if (value != requestedName[index]) shortNameMatches = FALSE;
					}
					for (UINTN index = 0; shortNameMatches && index < 3; ++index)
					{
						UINT8 value = static_cast<UINT8>(entry.extension[index]);
						if (value >= 'a' && value <= 'z') value -= 32;
						if (value != requestedName[8 + index]) shortNameMatches = FALSE;
					}
					if (shortNameMatches || longNameMatches)
					{
						foundEntry = entry;
						found = TRUE;
						return Kernel::IO::BlockIoStatus::Success;
					}
				}
				return Kernel::IO::BlockIoStatus::Success;
			};

			if (fixedRoot)
			{
				const UINT64 rootSector = m_type == FATType::FAT12
					? FAT12Helpers::GetRootDirectorySector(m_fat16, m_partitionStartLba)
					: FAT16Helpers::GetRootDirectorySector(m_fat16, m_partitionStartLba);
				const UINT64 rootSectorCount = GetFAT16RootDirectorySectors(m_fat16);
				for (UINT64 index = 0; index < rootSectorCount && !found && !directoryEnded; ++index)
				{
					const Kernel::IO::BlockIoStatus status = scanSector(rootSector + index);
					if (status != Kernel::IO::BlockIoStatus::Success)
						return status;
				}
			}
			else
			{
				if (directoryCluster < 2 || directoryCluster >= maximumClusters + 2)
					return Kernel::IO::BlockIoStatus::IoError;
				UINT32 cluster = directoryCluster;
				UINT32 slowCluster = directoryCluster;
				UINT64 transitions = 0;
				for (UINT64 clusterIndex = 0; clusterIndex < maximumClusters && !found && !directoryEnded; ++clusterIndex)
				{
					const UINT64 firstSector = m_type == FATType::FAT32
						? FAT32Helpers::CalculateSectorAddress(cluster, m_fat32, m_partitionStartLba)
						: m_type == FATType::FAT12
							? FAT12Helpers::CalculateSectorAddress(cluster, m_fat16, m_partitionStartLba)
							: FAT16Helpers::CalculateSectorAddress(cluster, m_fat16, m_partitionStartLba);
					if (firstSector == 0)
						return Kernel::IO::BlockIoStatus::OutOfRange;
					for (UINT32 sectorIndex = 0; sectorIndex < sectorsPerCluster && !found && !directoryEnded; ++sectorIndex)
					{
						const Kernel::IO::BlockIoStatus status = scanSector(firstSector + sectorIndex);
						if (status != Kernel::IO::BlockIoStatus::Success)
							return status;
					}
					if (found || directoryEnded)
						break;

					UINT32 nextCluster = 0;
					Kernel::IO::BlockIoStatus status;
					if (m_type == FATType::FAT12)
						status = FAT12Helpers::GetNextCluster(*m_device, cluster, m_fat16, m_partitionStartLba,
							sectorBuffer, sizeof(sectorBuffer), &nextCluster);
					else if (m_type == FATType::FAT16)
						status = FAT16Helpers::GetNextCluster(*m_device, cluster, m_fat16, m_partitionStartLba,
							sectorBuffer, sizeof(sectorBuffer), &nextCluster);
					else
						status = FAT32Helpers::GetNextCluster(*m_device, cluster, m_fat32, m_partitionStartLba,
							sectorBuffer, sizeof(sectorBuffer), &nextCluster);
					if (status != Kernel::IO::BlockIoStatus::Success)
						return status;
					if (m_type == FATType::FAT32)
						nextCluster &= 0x0FFFFFFF;
					if ((m_type == FATType::FAT12 && FAT12Helpers::IsEndOfChain(static_cast<UINT16>(nextCluster))) ||
						(m_type == FATType::FAT16 && FAT16Helpers::IsEndOfChain(static_cast<UINT16>(nextCluster))) ||
						(m_type == FATType::FAT32 && FAT32Helpers::IsEndOfChain(nextCluster)))
						break;
					if ((m_type == FATType::FAT12 && (FAT12Helpers::IsBadCluster(static_cast<UINT16>(nextCluster)) || FAT12Helpers::IsFreeCluster(static_cast<UINT16>(nextCluster)))) ||
						(m_type == FATType::FAT16 && (FAT16Helpers::IsBadCluster(static_cast<UINT16>(nextCluster)) || FAT16Helpers::IsFreeCluster(static_cast<UINT16>(nextCluster)))) ||
						(m_type == FATType::FAT32 && (FAT32Helpers::IsBadCluster(nextCluster) || FAT32Helpers::IsFreeCluster(nextCluster))) ||
						nextCluster < 2 || nextCluster >= maximumClusters + 2)
						return Kernel::IO::BlockIoStatus::IoError;
					++transitions;
					if ((transitions & 1) == 0)
					{
						UINT32 nextSlowCluster = 0;
						if (m_type == FATType::FAT12)
							status = FAT12Helpers::GetNextCluster(*m_device, slowCluster, m_fat16, m_partitionStartLba,
								sectorBuffer, sizeof(sectorBuffer), &nextSlowCluster);
						else if (m_type == FATType::FAT16)
							status = FAT16Helpers::GetNextCluster(*m_device, slowCluster, m_fat16, m_partitionStartLba,
								sectorBuffer, sizeof(sectorBuffer), &nextSlowCluster);
						else
							status = FAT32Helpers::GetNextCluster(*m_device, slowCluster, m_fat32, m_partitionStartLba,
								sectorBuffer, sizeof(sectorBuffer), &nextSlowCluster);
						if (status != Kernel::IO::BlockIoStatus::Success)
							return status;
						if (m_type == FATType::FAT32)
							nextSlowCluster &= 0x0FFFFFFF;
						slowCluster = nextSlowCluster;
						if (slowCluster == nextCluster)
							return Kernel::IO::BlockIoStatus::IoError;
					}
					cluster = nextCluster;
				}
			}

			if (!found)
				return Kernel::IO::BlockIoStatus::NotFound;
			if (hasMoreComponents)
			{
				if ((foundEntry.attributes & FAT_ATTR_DIRECTORY) == 0)
					return Kernel::IO::BlockIoStatus::NotFound;
				directoryCluster = m_type == FATType::FAT32 ? foundEntry.GetFirstCluster() : foundEntry.cluster_low;
				fixedRoot = FALSE;
				continue;
			}
			if ((foundEntry.attributes & FAT_ATTR_VOLUME_ID) != 0)
				return Kernel::IO::BlockIoStatus::InvalidParameters;
			file->Type = m_type;
			file->FatEntry = foundEntry;
			return Kernel::IO::BlockIoStatus::Success;
		}
		return Kernel::IO::BlockIoStatus::InvalidParameters;
	}

	Kernel::IO::BlockIoStatus FATVolume::EnumerateDirectory(const CHAR16* path,
		FATDirectoryEntryInfo* entries, UINTN capacity, UINTN* count) const
	{
		if (count == nullptr || (capacity != 0 && entries == nullptr))
			return Kernel::IO::BlockIoStatus::InvalidParameters;
		*count = 0;
		if (!IsMounted())
			return Kernel::IO::BlockIoStatus::NotReady;
		if (m_type == FATType::ExFAT)
		{
			auto* allocator = Kernel::System::MemoryManagement::Allocator::GetInstance();
			if (allocator == nullptr || !allocator->IsInitalized())
				return Kernel::IO::BlockIoStatus::NotReady;
			ScopedAllocation entrySetBuffer(*allocator, 256 * sizeof(ExFATGenericEntry));
			if (entrySetBuffer.Get() == nullptr)
				return Kernel::IO::BlockIoStatus::IoError;
			UINT8* entrySet = static_cast<UINT8*>(entrySetBuffer.Get());
			UINT8 sectorBuffer[4096]{};
			UINT32 pendingEntries = 0;
			UINT32 requiredEntries = 0;
			UINT32 cluster = m_exfat.root_dir_cluster;
			UINT64 directoryLength = 0;
			BOOLEAN directoryContiguous = FALSE;
			BOOLEAN isRootDirectory = TRUE;
			if (path != nullptr)
			{
				const CHAR16* pathCursor = path;
				while (*pathCursor == u'/' || *pathCursor == u'\\')
					++pathCursor;
				if (*pathCursor != 0)
				{
					FATFileReference directoryReference{};
					const Kernel::IO::BlockIoStatus lookupStatus = ResolveExFATFilePath(pathCursor, &directoryReference);
					if (lookupStatus != Kernel::IO::BlockIoStatus::Success)
						return lookupStatus;
					if (!directoryReference.ExFatEntry.is_directory)
						return Kernel::IO::BlockIoStatus::InvalidParameters;
					cluster = directoryReference.ExFatEntry.first_cluster;
					directoryLength = directoryReference.ExFatEntry.file_length;
					directoryContiguous = directoryReference.ExFatEntry.is_contiguous;
					isRootDirectory = FALSE;
				}
			}
			UINT32 slowCluster = cluster;
			UINT64 transitions = 0;
			UINT64 directoryBytesRead = 0;
			const UINT32 sectorsPerCluster = ExFATHelpers::GetSectorsPerCluster(m_exfat);
			const UINT64 bytesPerCluster = ExFATHelpers::GetBytesPerCluster(m_exfat);
			if (sectorsPerCluster == 0 || bytesPerCluster == 0 || m_device->BlockSize == 0 ||
				m_device->BlockSize != ExFATHelpers::GetBytesPerSector(m_exfat) ||
				(!isRootDirectory && (directoryLength / m_device->BlockSize > m_exfat.volume_length ||
				(directoryLength / m_device->BlockSize == m_exfat.volume_length && directoryLength % m_device->BlockSize != 0))))
				return Kernel::IO::BlockIoStatus::IoError;
			if (!isRootDirectory && directoryLength == 0)
				return Kernel::IO::BlockIoStatus::Success;
			const UINT64 clusterLimit = isRootDirectory ? m_exfat.cluster_count
				: directoryLength / bytesPerCluster + (directoryLength % bytesPerCluster != 0 ? 1 : 0);
			if (clusterLimit > m_exfat.cluster_count)
				return Kernel::IO::BlockIoStatus::IoError;
			for (UINT64 clusterIndex = 0; clusterIndex < clusterLimit; ++clusterIndex)
			{
				const UINT64 firstSector = ExFATHelpers::CalculateSectorAddress(cluster, m_exfat, m_partitionStartLba);
				if (firstSector == 0)
					return Kernel::IO::BlockIoStatus::OutOfRange;
				for (UINT32 sectorIndex = 0; sectorIndex < sectorsPerCluster; ++sectorIndex)
				{
					if (!isRootDirectory && directoryBytesRead >= directoryLength)
						break;
					const Kernel::IO::BlockIoStatus readStatus = m_device->ReadBlocks(firstSector + sectorIndex, 1, sectorBuffer);
					if (readStatus != Kernel::IO::BlockIoStatus::Success)
						return readStatus;
					UINTN bytesToScan = m_device->BlockSize;
					if (!isRootDirectory && directoryLength - directoryBytesRead < bytesToScan)
						bytesToScan = static_cast<UINTN>(directoryLength - directoryBytesRead);
					if (bytesToScan % sizeof(ExFATGenericEntry) != 0)
						return Kernel::IO::BlockIoStatus::IoError;
					const auto* sectorEntries = reinterpret_cast<const ExFATGenericEntry*>(sectorBuffer);
					for (UINTN entryIndex = 0; entryIndex < bytesToScan / sizeof(ExFATGenericEntry); ++entryIndex)
					{
						const UINT8* currentEntry = reinterpret_cast<const UINT8*>(&sectorEntries[entryIndex]);
						if (pendingEntries == 0)
						{
							if (sectorEntries[entryIndex].entry_type == 0)
								return Kernel::IO::BlockIoStatus::Success;
							if (sectorEntries[entryIndex].entry_type != 0x85)
								continue;
							requiredEntries = static_cast<UINT32>(reinterpret_cast<const ExFATFileEntry*>(currentEntry)->secondary_count) + 1;
							if (requiredEntries < 3 || requiredEntries > 256)
							{
								requiredEntries = 0;
								continue;
							}
						}
						if (sectorEntries[entryIndex].entry_type == 0)
							return Kernel::IO::BlockIoStatus::IoError;
						for (UINTN byte = 0; byte < sizeof(ExFATGenericEntry); ++byte)
							entrySet[pendingEntries * sizeof(ExFATGenericEntry) + byte] = currentEntry[byte];
						++pendingEntries;
						if (pendingEntries == requiredEntries)
						{
							ExFATHelpers::AssembledExFATRecord record{};
							UINT32 consumedEntries = 0;
							if (ExFATHelpers::AssembleEntrySet(entrySet, pendingEntries, record, consumedEntries) &&
								consumedEntries == pendingEntries)
							{
								if (*count >= capacity)
									return Kernel::IO::BlockIoStatus::BufferTooSmall;
								FATDirectoryEntryInfo& result = entries[*count];
								for (UINTN character = 0; character <= record.name_length; ++character)
									result.Name[character] = record.file_name[character];
								result.FileSize = record.file_length;
								result.Attributes = static_cast<UINT8>(record.attributes);
								++*count;
							}
							pendingEntries = 0;
							requiredEntries = 0;
						}
					}
					directoryBytesRead += bytesToScan;
				}
				if (!isRootDirectory && directoryBytesRead >= directoryLength)
					return pendingEntries == 0 ? Kernel::IO::BlockIoStatus::Success : Kernel::IO::BlockIoStatus::IoError;
				if (directoryContiguous)
				{
					if (clusterIndex + 1 >= clusterLimit || cluster == MAX_UINT32)
						return pendingEntries == 0 ? Kernel::IO::BlockIoStatus::Success : Kernel::IO::BlockIoStatus::IoError;
					++cluster;
					if (static_cast<UINT64>(cluster) >= static_cast<UINT64>(m_exfat.cluster_count) + 2)
						return Kernel::IO::BlockIoStatus::IoError;
					continue;
				}
				UINT32 nextCluster = 0;
				const Kernel::IO::BlockIoStatus nextStatus = ExFATHelpers::GetNextCluster(*m_device, cluster,
					m_exfat, m_partitionStartLba, false, sectorBuffer, sizeof(sectorBuffer), &nextCluster);
				if (nextStatus != Kernel::IO::BlockIoStatus::Success)
					return nextStatus;
				if (ExFATHelpers::IsEndOfChain(nextCluster))
					return pendingEntries == 0 && (isRootDirectory || directoryBytesRead >= directoryLength)
						? Kernel::IO::BlockIoStatus::Success : Kernel::IO::BlockIoStatus::IoError;
				if (ExFATHelpers::IsBadCluster(nextCluster) || ExFATHelpers::IsFreeCluster(nextCluster) ||
					nextCluster < 2 || static_cast<UINT64>(nextCluster) >= static_cast<UINT64>(m_exfat.cluster_count) + 2)
					return Kernel::IO::BlockIoStatus::IoError;
				cluster = nextCluster;
				if ((++transitions & 1) == 0)
				{
					UINT32 nextSlowCluster = 0;
					const Kernel::IO::BlockIoStatus slowStatus = ExFATHelpers::GetNextCluster(*m_device, slowCluster,
						m_exfat, m_partitionStartLba, false, sectorBuffer, sizeof(sectorBuffer), &nextSlowCluster);
					if (slowStatus != Kernel::IO::BlockIoStatus::Success)
						return slowStatus;
					if (ExFATHelpers::IsEndOfChain(nextSlowCluster))
						return Kernel::IO::BlockIoStatus::IoError;
					slowCluster = nextSlowCluster;
					if (slowCluster == cluster)
						return Kernel::IO::BlockIoStatus::IoError;
				}
			}
			return Kernel::IO::BlockIoStatus::IoError;
		}
		if (m_type != FATType::FAT12 && m_type != FATType::FAT16 && m_type != FATType::FAT32)
			return Kernel::IO::BlockIoStatus::Unsupported;

		BOOLEAN fixedRoot = m_type == FATType::FAT12 || m_type == FATType::FAT16;
		UINT32 directoryCluster = m_type == FATType::FAT32 ? m_fat32.root_cluster : 0;
		if (path != nullptr)
		{
			const CHAR16* pathCursor = path;
			while (*pathCursor == u'/' || *pathCursor == u'\\')
				++pathCursor;
			if (*pathCursor != 0)
			{
				FATFileReference directoryReference{};
				const Kernel::IO::BlockIoStatus lookupStatus = ResolveFATFilePath(pathCursor, &directoryReference);
				if (lookupStatus != Kernel::IO::BlockIoStatus::Success)
					return lookupStatus;
				if ((directoryReference.FatEntry.attributes & FAT_ATTR_DIRECTORY) == 0)
					return Kernel::IO::BlockIoStatus::InvalidParameters;
				directoryCluster = m_type == FATType::FAT32
					? directoryReference.FatEntry.GetFirstCluster() : directoryReference.FatEntry.cluster_low;
				fixedRoot = FALSE;
			}
		}

		const UINT32 sectorsPerCluster = m_type == FATType::FAT32 ? m_fat32.sectors_per_cluster : m_fat16.sectors_per_cluster;
		const UINT64 volumeSectors = m_type == FATType::FAT32 ? m_fat32.total_sectors_32 : GetTotalSectors(m_fat16);
		if (sectorsPerCluster == 0 || volumeSectors == 0)
			return Kernel::IO::BlockIoStatus::IoError;
		const UINT64 maximumClusters = volumeSectors / sectorsPerCluster;
		UINT8 sectorBuffer[4096];
		BOOLEAN directoryEnded = FALSE;
		CHAR16 longName[260]{};
		UINT8 longNameChecksum = 0;
		UINT8 expectedSequence = 0;
		BOOLEAN longNameActive = FALSE;
		auto resetLongName = [&]()
		{
			for (UINTN index = 0; index < sizeof(longName) / sizeof(longName[0]); ++index)
				longName[index] = 0;
			longNameChecksum = 0;
			expectedSequence = 0;
			longNameActive = FALSE;
		};
		auto scanSector = [&](UINT64 sector) -> Kernel::IO::BlockIoStatus
		{
			if (sector < m_partitionStartLba || sector >= m_partitionStartLba + m_partitionBlockCount)
				return Kernel::IO::BlockIoStatus::OutOfRange;
			const Kernel::IO::BlockIoStatus readStatus = m_device->ReadBlocks(sector, 1, sectorBuffer);
			if (readStatus != Kernel::IO::BlockIoStatus::Success)
				return readStatus;
			const auto* diskEntries = reinterpret_cast<const FATDirectoryEntry*>(sectorBuffer);
			for (UINTN entryIndex = 0; entryIndex < m_device->BlockSize / sizeof(FATDirectoryEntry); ++entryIndex)
			{
				const FATDirectoryEntry& diskEntry = diskEntries[entryIndex];
				if (static_cast<UINT8>(diskEntry.filename[0]) == 0)
				{
					directoryEnded = TRUE;
					return Kernel::IO::BlockIoStatus::Success;
				}
				if (static_cast<UINT8>(diskEntry.filename[0]) == 0xE5)
				{
					resetLongName();
					continue;
				}
				if (diskEntry.attributes == FAT_ATTR_LONG_NAME)
				{
					const auto& lfnEntry = reinterpret_cast<const FATLongNameEntry&>(diskEntry);
					const UINT8 rawSequence = lfnEntry.sequence_number;
					const UINT8 sequence = rawSequence & 0x1F;
					if ((rawSequence & 0x40) != 0)
					{
						resetLongName();
						if ((rawSequence & 0xA0) != 0 || sequence == 0 || sequence > 20)
							continue;
						longNameActive = TRUE;
						longNameChecksum = lfnEntry.checksum;
						expectedSequence = sequence;
					}
					if (!longNameActive || sequence == 0 || sequence != expectedSequence ||
						lfnEntry.checksum != longNameChecksum || (rawSequence & 0xA0) != 0 ||
						lfnEntry.reserved1 != 0 || lfnEntry.reserved2 != 0)
					{
						resetLongName();
						continue;
					}
					CHAR16 characters[13]{};
					DirectoryHelpers::ExtractLFNChars(lfnEntry, characters);
					BOOLEAN terminatorSeen = FALSE;
					for (UINTN characterIndex = 0; characterIndex < 13; ++characterIndex)
					{
						const UINTN destinationIndex = static_cast<UINTN>(sequence - 1) * 13 + characterIndex;
						if (characters[characterIndex] == 0 || characters[characterIndex] == 0xFFFF)
						{
							longName[destinationIndex] = 0;
							terminatorSeen = TRUE;
						}
						else if (terminatorSeen || destinationIndex >= 255)
						{
							resetLongName();
							break;
						}
						else
							longName[destinationIndex] = characters[characterIndex];
					}
					if (longNameActive)
						--expectedSequence;
					continue;
				}

				BOOLEAN useLongName = longNameActive && expectedSequence == 0 &&
					longNameChecksum == DirectoryHelpers::CalculateSFNChecksum(diskEntry);
				if ((diskEntry.attributes & FAT_ATTR_VOLUME_ID) != 0)
				{
					resetLongName();
					continue;
				}
				FATDirectoryEntryInfo result{};
				if (useLongName)
				{
					UINTN nameLength = 0;
					while (nameLength < 255 && longName[nameLength] != 0)
						++nameLength;
					if (nameLength == 0)
					{
						resetLongName();
						continue;
					}
					for (UINTN index = 0; index < nameLength; ++index)
						result.Name[index] = longName[index];
				}
				else
				{
					CHAR shortName[14]{};
					DirectoryHelpers::UnpackSFN(diskEntry, shortName, sizeof(shortName));
					UINTN nameLength = 0;
					while (nameLength + 1 < sizeof(shortName) && shortName[nameLength] != 0)
					{
						result.Name[nameLength] = static_cast<CHAR16>(static_cast<UINT8>(shortName[nameLength]));
						++nameLength;
					}
					if (nameLength == 0)
					{
						resetLongName();
						continue;
					}
				}
				resetLongName();
				if ((result.Name[0] == u'.' && result.Name[1] == 0) ||
					(result.Name[0] == u'.' && result.Name[1] == u'.' && result.Name[2] == 0))
					continue;
				if (*count >= capacity)
					return Kernel::IO::BlockIoStatus::BufferTooSmall;
				result.FileSize = diskEntry.file_size;
				result.Attributes = diskEntry.attributes;
				entries[*count] = result;
				++*count;
			}
			return Kernel::IO::BlockIoStatus::Success;
		};

		if (fixedRoot)
		{
			const UINT64 rootSector = m_type == FATType::FAT12
				? FAT12Helpers::GetRootDirectorySector(m_fat16, m_partitionStartLba)
				: FAT16Helpers::GetRootDirectorySector(m_fat16, m_partitionStartLba);
			const UINT64 rootSectorCount = GetFAT16RootDirectorySectors(m_fat16);
			for (UINT64 index = 0; index < rootSectorCount && !directoryEnded; ++index)
			{
				const Kernel::IO::BlockIoStatus status = scanSector(rootSector + index);
				if (status != Kernel::IO::BlockIoStatus::Success)
					return status;
			}
			return Kernel::IO::BlockIoStatus::Success;
		}

		if (directoryCluster < 2 || directoryCluster >= maximumClusters + 2)
			return Kernel::IO::BlockIoStatus::IoError;
		UINT32 cluster = directoryCluster;
		UINT32 slowCluster = directoryCluster;
		UINT64 transitions = 0;
		for (UINT64 clusterIndex = 0; clusterIndex < maximumClusters && !directoryEnded; ++clusterIndex)
		{
			const UINT64 firstSector = m_type == FATType::FAT32
				? FAT32Helpers::CalculateSectorAddress(cluster, m_fat32, m_partitionStartLba)
				: m_type == FATType::FAT12
					? FAT12Helpers::CalculateSectorAddress(cluster, m_fat16, m_partitionStartLba)
					: FAT16Helpers::CalculateSectorAddress(cluster, m_fat16, m_partitionStartLba);
			if (firstSector == 0)
				return Kernel::IO::BlockIoStatus::OutOfRange;
			for (UINT32 sectorIndex = 0; sectorIndex < sectorsPerCluster && !directoryEnded; ++sectorIndex)
			{
				const Kernel::IO::BlockIoStatus status = scanSector(firstSector + sectorIndex);
				if (status != Kernel::IO::BlockIoStatus::Success)
					return status;
			}
			if (directoryEnded)
				break;
			UINT32 nextCluster = 0;
			Kernel::IO::BlockIoStatus status;
			if (m_type == FATType::FAT12)
				status = FAT12Helpers::GetNextCluster(*m_device, cluster, m_fat16, m_partitionStartLba, sectorBuffer, sizeof(sectorBuffer), &nextCluster);
			else if (m_type == FATType::FAT16)
				status = FAT16Helpers::GetNextCluster(*m_device, cluster, m_fat16, m_partitionStartLba, sectorBuffer, sizeof(sectorBuffer), &nextCluster);
			else
				status = FAT32Helpers::GetNextCluster(*m_device, cluster, m_fat32, m_partitionStartLba, sectorBuffer, sizeof(sectorBuffer), &nextCluster);
			if (status != Kernel::IO::BlockIoStatus::Success)
				return status;
			if (m_type == FATType::FAT32)
				nextCluster &= 0x0FFFFFFF;
			if ((m_type == FATType::FAT12 && FAT12Helpers::IsEndOfChain(static_cast<UINT16>(nextCluster))) ||
				(m_type == FATType::FAT16 && FAT16Helpers::IsEndOfChain(static_cast<UINT16>(nextCluster))) ||
				(m_type == FATType::FAT32 && FAT32Helpers::IsEndOfChain(nextCluster)))
				return Kernel::IO::BlockIoStatus::Success;
			if ((m_type == FATType::FAT12 && (FAT12Helpers::IsBadCluster(static_cast<UINT16>(nextCluster)) || FAT12Helpers::IsFreeCluster(static_cast<UINT16>(nextCluster)))) ||
				(m_type == FATType::FAT16 && (FAT16Helpers::IsBadCluster(static_cast<UINT16>(nextCluster)) || FAT16Helpers::IsFreeCluster(static_cast<UINT16>(nextCluster)))) ||
				(m_type == FATType::FAT32 && (FAT32Helpers::IsBadCluster(nextCluster) || FAT32Helpers::IsFreeCluster(nextCluster))) ||
				nextCluster < 2 || nextCluster >= maximumClusters + 2)
				return Kernel::IO::BlockIoStatus::IoError;
			++transitions;
			if ((transitions & 1) == 0)
			{
				UINT32 nextSlowCluster = 0;
				if (m_type == FATType::FAT12)
					status = FAT12Helpers::GetNextCluster(*m_device, slowCluster, m_fat16, m_partitionStartLba, sectorBuffer, sizeof(sectorBuffer), &nextSlowCluster);
				else if (m_type == FATType::FAT16)
					status = FAT16Helpers::GetNextCluster(*m_device, slowCluster, m_fat16, m_partitionStartLba, sectorBuffer, sizeof(sectorBuffer), &nextSlowCluster);
				else
					status = FAT32Helpers::GetNextCluster(*m_device, slowCluster, m_fat32, m_partitionStartLba, sectorBuffer, sizeof(sectorBuffer), &nextSlowCluster);
				if (status != Kernel::IO::BlockIoStatus::Success)
					return status;
				if (m_type == FATType::FAT32)
					nextSlowCluster &= 0x0FFFFFFF;
				if ((m_type == FATType::FAT12 && FAT12Helpers::IsEndOfChain(static_cast<UINT16>(nextSlowCluster))) ||
					(m_type == FATType::FAT16 && FAT16Helpers::IsEndOfChain(static_cast<UINT16>(nextSlowCluster))) ||
					(m_type == FATType::FAT32 && FAT32Helpers::IsEndOfChain(nextSlowCluster)))
					return Kernel::IO::BlockIoStatus::IoError;
				slowCluster = nextSlowCluster;
				if (slowCluster == nextCluster)
					return Kernel::IO::BlockIoStatus::IoError;
			}
			cluster = nextCluster;
		}
		return directoryEnded ? Kernel::IO::BlockIoStatus::Success : Kernel::IO::BlockIoStatus::IoError;
	}

	Kernel::IO::BlockIoStatus FATVolume::ReadRootFileInternal(
		const CHAR16* fileName,
		UINT64 offset,
		UINTN requested,
		void* buffer,
		UINTN* bytesRead,
		BOOLEAN requireComplete,
		FATFileReference* cachedFile) const
	{
		if (!IsMounted())
			return Kernel::IO::BlockIoStatus::NotReady;
		if (fileName == nullptr || fileName[0] == 0 || bytesRead == nullptr)
			return Kernel::IO::BlockIoStatus::InvalidParameters;
		if (cachedFile != nullptr && cachedFile->Type != FATType::Unknown)
		{
			if (cachedFile->Type != m_type)
				return Kernel::IO::BlockIoStatus::InvalidParameters;
			if (m_type == FATType::ExFAT)
			{
				if (requireComplete && cachedFile->ExFatEntry.file_length > requested)
					return Kernel::IO::BlockIoStatus::OutOfRange;
				return ReadFileAt(cachedFile->ExFatEntry, offset, requested, buffer, bytesRead);
			}
			if (requireComplete && cachedFile->FatEntry.file_size > requested)
				return Kernel::IO::BlockIoStatus::OutOfRange;
			return ReadFileAt(cachedFile->FatEntry, offset, requested, buffer, bytesRead);
		}

		if (m_type == FATType::FAT12 || m_type == FATType::FAT16 || m_type == FATType::FAT32)
		{
			BOOLEAN hasDirectorySeparator = FALSE;
			for (const CHAR16* character = fileName; *character != 0; ++character)
				if (*character == u'/' || *character == u'\\')
					hasDirectorySeparator = TRUE;
			if (hasDirectorySeparator)
			{
				FATFileReference resolvedFile{};
				const Kernel::IO::BlockIoStatus lookupStatus = ResolveFATFilePath(fileName, &resolvedFile);
				if (lookupStatus != Kernel::IO::BlockIoStatus::Success)
					return lookupStatus;
				if (cachedFile != nullptr)
					*cachedFile = resolvedFile;
				if (requireComplete && resolvedFile.FatEntry.file_size > requested)
					return Kernel::IO::BlockIoStatus::OutOfRange;
				return ReadFileAt(resolvedFile.FatEntry, offset, requested, buffer, bytesRead);
			}
			for (const CHAR16* character = fileName; *character != 0; ++character)
				if (*character == u'/' || *character == u'\\')
					return Kernel::IO::BlockIoStatus::Unsupported;
			UINT8 requestedName[11]{};
			const BOOLEAN shortNameValid = MakeShortFileName(fileName, requestedName);
			CHAR16 longName[260]{};
			UINT8 longNameChecksum = 0;
			UINT8 expectedSequence = 0;
			BOOLEAN longNameActive = FALSE;
			auto resetLongName = [&]()
			{
				for (UINTN index = 0; index < sizeof(longName) / sizeof(longName[0]); ++index)
					longName[index] = 0;
				longNameChecksum = 0;
				expectedSequence = 0;
				longNameActive = FALSE;
			};
			auto matchesLongName = [&]() -> BOOLEAN
			{
				if (!longNameActive || expectedSequence != 0)
					return FALSE;
				UINTN length = 0;
				while (length < 255 && longName[length] != 0)
					++length;
				if (length == 0 || (length == 255 && longName[length] != 0) || fileName[length] != 0)
					return FALSE;
				for (UINTN index = length + 1; index < sizeof(longName) / sizeof(longName[0]); ++index)
					if (longName[index] != 0)
						return FALSE;
				for (UINTN index = 0; index < length; ++index)
					if (FoldAsciiCase(fileName[index]) != FoldAsciiCase(longName[index]))
						return FALSE;
				return TRUE;
			};

			UINT8 sectorBuffer[4096];
			auto findInSector = [&](UINT64 sector) -> Kernel::IO::BlockIoStatus
			{
				if (sector < m_partitionStartLba || sector >= m_partitionStartLba + m_partitionBlockCount)
					return Kernel::IO::BlockIoStatus::OutOfRange;
				const Kernel::IO::BlockIoStatus readStatus = m_device->ReadBlocks(sector, 1, sectorBuffer);
				if (readStatus != Kernel::IO::BlockIoStatus::Success)
					return readStatus;
				const auto* entries = reinterpret_cast<const FATDirectoryEntry*>(sectorBuffer);
				for (UINTN index = 0; index < m_device->BlockSize / sizeof(FATDirectoryEntry); ++index)
				{
					const FATDirectoryEntry& entry = entries[index];
					if (static_cast<UINT8>(entry.filename[0]) == 0)
						return Kernel::IO::BlockIoStatus::NotFound;
					if (static_cast<UINT8>(entry.filename[0]) == 0xE5)
					{
						resetLongName();
						continue;
					}
					if (entry.attributes == FAT_ATTR_LONG_NAME)
					{
						const auto& lfnEntry = reinterpret_cast<const FATLongNameEntry&>(entry);
						const UINT8 rawSequence = lfnEntry.sequence_number;
						const UINT8 sequence = rawSequence & 0x1F;
						if ((rawSequence & 0x40) != 0)
						{
							resetLongName();
							if ((rawSequence & 0xA0) != 0 || sequence == 0 || sequence > 20)
								continue;
							longNameActive = TRUE;
							longNameChecksum = lfnEntry.checksum;
							expectedSequence = sequence;
						}
						if (!longNameActive || sequence == 0 || sequence != expectedSequence || lfnEntry.checksum != longNameChecksum ||
							(rawSequence & 0xA0) != 0 || lfnEntry.reserved1 != 0 || lfnEntry.reserved2 != 0)
						{
							resetLongName();
							continue;
						}
						CHAR16 characters[13]{};
						DirectoryHelpers::ExtractLFNChars(lfnEntry, characters);
						BOOLEAN terminatorSeen = FALSE;
						for (UINTN characterIndex = 0; characterIndex < 13; ++characterIndex)
						{
							const UINTN destinationIndex = static_cast<UINTN>(sequence - 1) * 13 + characterIndex;
							if (characters[characterIndex] == 0 || characters[characterIndex] == 0xFFFF)
							{
								longName[destinationIndex] = 0;
								terminatorSeen = TRUE;
							}
							else if (terminatorSeen || destinationIndex >= 255)
							{
								resetLongName();
								break;
							}
							else
								longName[destinationIndex] = characters[characterIndex];
						}
						if (!longNameActive)
							continue;
						--expectedSequence;
						continue;
					}
					const BOOLEAN longNameMatches = longNameActive && expectedSequence == 0 &&
						longNameChecksum == DirectoryHelpers::CalculateSFNChecksum(entry) && matchesLongName();
					resetLongName();
					if ((entry.attributes & (FAT_ATTR_DIRECTORY | FAT_ATTR_VOLUME_ID)) != 0)
						continue;
					BOOLEAN matches = shortNameValid;
					for (UINTN character = 0; character < 8; ++character)
					{
						UINT8 value = static_cast<UINT8>(entry.filename[character]);
						if (value >= 'a' && value <= 'z') value -= 32;
						if (value != requestedName[character]) matches = FALSE;
					}
					for (UINTN character = 0; character < 3; ++character)
					{
						UINT8 value = static_cast<UINT8>(entry.extension[character]);
						if (value >= 'a' && value <= 'z') value -= 32;
						if (value != requestedName[8 + character]) matches = FALSE;
					}
					if (matches || longNameMatches)
					{
						if (cachedFile != nullptr)
						{
							cachedFile->Type = m_type;
							cachedFile->FatEntry = entry;
						}
						if (requireComplete && entry.file_size > requested)
							return Kernel::IO::BlockIoStatus::OutOfRange;
						return ReadFileAt(entry, offset, requested, buffer, bytesRead);
					}
				}
				return Kernel::IO::BlockIoStatus::Success;
			};

			if (m_type == FATType::FAT12 || m_type == FATType::FAT16)
			{
				const UINT64 rootSector = m_type == FATType::FAT12
					? FAT12Helpers::GetRootDirectorySector(m_fat16, m_partitionStartLba)
					: FAT16Helpers::GetRootDirectorySector(m_fat16, m_partitionStartLba);
				const UINT64 rootSectorCount = GetFAT16RootDirectorySectors(m_fat16);
				for (UINT64 index = 0; index < rootSectorCount; ++index)
				{
					const Kernel::IO::BlockIoStatus status = findInSector(rootSector + index);
					if (status != Kernel::IO::BlockIoStatus::Success)
						return status;
				}
				return Kernel::IO::BlockIoStatus::NotFound;
			}

			UINT32 cluster = m_fat32.root_cluster;
			const UINT64 maximumClusters = m_fat32.total_sectors_32 / m_fat32.sectors_per_cluster;
			for (UINT64 clusterIndex = 0; clusterIndex < maximumClusters; ++clusterIndex)
			{
				const UINT64 firstSector = FAT32Helpers::CalculateSectorAddress(cluster, m_fat32, m_partitionStartLba);
				if (firstSector == 0)
					return Kernel::IO::BlockIoStatus::OutOfRange;
				for (UINT32 sectorIndex = 0; sectorIndex < m_fat32.sectors_per_cluster; ++sectorIndex)
				{
					const Kernel::IO::BlockIoStatus status = findInSector(firstSector + sectorIndex);
					if (status != Kernel::IO::BlockIoStatus::Success)
						return status;
				}
				UINT32 nextCluster = 0;
				const Kernel::IO::BlockIoStatus status = FAT32Helpers::GetNextCluster(*m_device, cluster, m_fat32,
					m_partitionStartLba, sectorBuffer, sizeof(sectorBuffer), &nextCluster);
				if (status != Kernel::IO::BlockIoStatus::Success)
					return status;
				nextCluster &= 0x0FFFFFFF;
				if (FAT32Helpers::IsEndOfChain(nextCluster))
					return Kernel::IO::BlockIoStatus::NotFound;
				if (FAT32Helpers::IsBadCluster(nextCluster) || FAT32Helpers::IsFreeCluster(nextCluster))
					return Kernel::IO::BlockIoStatus::IoError;
				cluster = nextCluster;
			}
			return Kernel::IO::BlockIoStatus::IoError;
		}

		if (m_type != FATType::ExFAT)
			return Kernel::IO::BlockIoStatus::Unsupported;

		auto* allocator = Kernel::System::MemoryManagement::Allocator::GetInstance();
		if (allocator == nullptr || !allocator->IsInitalized())
			return Kernel::IO::BlockIoStatus::NotReady;
		ScopedAllocation entrySetBuffer(*allocator, 256 * sizeof(ExFATGenericEntry));
		if (entrySetBuffer.Get() == nullptr)
			return Kernel::IO::BlockIoStatus::IoError;
		UINT8* entrySet = static_cast<UINT8*>(entrySetBuffer.Get());

		UINT8 sectorBuffer[4096];
		UINT32 pendingEntries = 0;
		UINT32 requiredEntries = 0;
		UINT32 cluster = m_exfat.root_dir_cluster;
		const UINT64 maximumClusters = m_exfat.cluster_count;
		const UINT32 sectorsPerCluster = ExFATHelpers::GetSectorsPerCluster(m_exfat);
		for (UINT64 clusterIndex = 0; clusterIndex < maximumClusters; ++clusterIndex)
		{
			const UINT64 firstSector = ExFATHelpers::CalculateSectorAddress(cluster, m_exfat, m_partitionStartLba);
			if (firstSector == 0)
				return Kernel::IO::BlockIoStatus::OutOfRange;
			for (UINT32 sectorIndex = 0; sectorIndex < sectorsPerCluster; ++sectorIndex)
			{
				const Kernel::IO::BlockIoStatus readStatus = m_device->ReadBlocks(firstSector + sectorIndex, 1, sectorBuffer);
				if (readStatus != Kernel::IO::BlockIoStatus::Success)
					return readStatus;
				const auto* entries = reinterpret_cast<const ExFATGenericEntry*>(sectorBuffer);
				for (UINTN entryIndex = 0; entryIndex < m_device->BlockSize / sizeof(ExFATGenericEntry); ++entryIndex)
				{
					const UINT8* currentEntry = reinterpret_cast<const UINT8*>(&entries[entryIndex]);
					if (pendingEntries == 0)
					{
						if (entries[entryIndex].entry_type == 0)
							return Kernel::IO::BlockIoStatus::NotFound;
						if (entries[entryIndex].entry_type != 0x85)
							continue;
						requiredEntries = static_cast<UINT32>(reinterpret_cast<const ExFATFileEntry*>(currentEntry)->secondary_count) + 1;
						if (requiredEntries < 3 || requiredEntries > 256)
						{
							requiredEntries = 0;
							continue;
						}
					}
					for (UINTN byte = 0; byte < sizeof(ExFATGenericEntry); ++byte)
						entrySet[pendingEntries * sizeof(ExFATGenericEntry) + byte] = currentEntry[byte];
					++pendingEntries;
					if (pendingEntries == requiredEntries)
					{
						ExFATHelpers::AssembledExFATRecord record{};
						UINT32 entriesConsumed = 0;
						if (ExFATHelpers::AssembleEntrySet(entrySet, pendingEntries, record, entriesConsumed))
						{
							BOOLEAN matches = record.name_length == 0 ? FALSE : TRUE;
						UINTN nameIndex = 0;
						for (; matches && nameIndex < record.name_length; ++nameIndex)
						{
					if (fileName[nameIndex] == 0 || FoldExFATCase(fileName[nameIndex]) != FoldExFATCase(record.file_name[nameIndex]))
								matches = FALSE;
						}
						if (matches && fileName[nameIndex] == 0)
						{
							if (cachedFile != nullptr)
							{
								cachedFile->Type = m_type;
							cachedFile->ExFatEntry = record;
							}
							if (requireComplete && record.file_length > requested)
								return Kernel::IO::BlockIoStatus::OutOfRange;
							return ReadFileAt(record, offset, requested, buffer, bytesRead);
						}
					}
					pendingEntries = 0;
					requiredEntries = 0;
				}
				}
			}
			UINT32 nextCluster = 0;
			const Kernel::IO::BlockIoStatus status = ExFATHelpers::GetNextCluster(*m_device, cluster, m_exfat,
				m_partitionStartLba, false, sectorBuffer, sizeof(sectorBuffer), &nextCluster);
			if (status != Kernel::IO::BlockIoStatus::Success)
				return status;
			if (ExFATHelpers::IsEndOfChain(nextCluster))
				return Kernel::IO::BlockIoStatus::NotFound;
			if (ExFATHelpers::IsBadCluster(nextCluster) || ExFATHelpers::IsFreeCluster(nextCluster))
				return Kernel::IO::BlockIoStatus::IoError;
			cluster = nextCluster;
		}
		return Kernel::IO::BlockIoStatus::IoError;
	}

	Kernel::IO::BlockIoStatus FATVolume::ReadFileData(UINT32 firstCluster, UINT64 fileSize, bool isContiguous, UINTN bufferSize, void* buffer, UINTN* bytesRead) const
	{
		if (bytesRead == nullptr)
			return Kernel::IO::BlockIoStatus::InvalidParameters;
		*bytesRead = 0;
		if (fileSize > bufferSize || fileSize > MAX_UINTN)
			return Kernel::IO::BlockIoStatus::OutOfRange;
		return ReadFileDataAt(firstCluster, fileSize, isContiguous, 0, static_cast<UINTN>(fileSize), buffer, bytesRead);
	}

	Kernel::IO::BlockIoStatus FATVolume::ReadFileDataAt(
		UINT32 firstCluster,
		UINT64 fileSize,
		bool isContiguous,
		UINT64 offset,
		UINTN requested,
		void* buffer,
		UINTN* bytesRead) const
	{
		if (bytesRead == nullptr)
			return Kernel::IO::BlockIoStatus::InvalidParameters;
		*bytesRead = 0;
		if (!IsMounted())
			return Kernel::IO::BlockIoStatus::NotReady;
		if (offset > fileSize)
			return Kernel::IO::BlockIoStatus::OutOfRange;
		if (offset == fileSize || requested == 0)
			return Kernel::IO::BlockIoStatus::Success;
		if (buffer == nullptr)
			return Kernel::IO::BlockIoStatus::InvalidParameters;

		UINT32 sectorsPerCluster = 0;
		UINT64 maximumClusterCount = 0;
		switch (m_type)
		{
		case FATType::FAT12:
			sectorsPerCluster = m_fat16.sectors_per_cluster;
			break;
		case FATType::FAT16:
			sectorsPerCluster = m_fat16.sectors_per_cluster;
			break;
		case FATType::FAT32:
			sectorsPerCluster = m_fat32.sectors_per_cluster;
			break;
		case FATType::ExFAT:
			sectorsPerCluster = ExFATHelpers::GetSectorsPerCluster(m_exfat);
			break;
		default:
			return Kernel::IO::BlockIoStatus::Unsupported;
		}
		if (sectorsPerCluster == 0 || firstCluster < 2)
			return Kernel::IO::BlockIoStatus::InvalidParameters;
		switch (m_type)
		{
		case FATType::FAT12:
		{
			const UINT64 overheadSectors = m_fat16.reserved_sectors
				+ static_cast<UINT64>(m_fat16.fat_count) * m_fat16.sectors_per_fat
				+ GetFAT16RootDirectorySectors(m_fat16);
			maximumClusterCount = GetDataClusterCount(GetTotalSectors(m_fat16), overheadSectors, sectorsPerCluster);
			break;
		}
		case FATType::FAT16:
			maximumClusterCount = GetTotalSectors(m_fat16) / sectorsPerCluster;
			break;
		case FATType::FAT32:
			maximumClusterCount = m_fat32.total_sectors_32 / sectorsPerCluster;
			break;
		case FATType::ExFAT:
			maximumClusterCount = m_exfat.cluster_count;
			break;
		}
		if (maximumClusterCount == 0)
			return Kernel::IO::BlockIoStatus::InvalidParameters;

		const UINT64 clusterSize = static_cast<UINT64>(sectorsPerCluster) * m_device->BlockSize;
		const UINT64 clustersRequired = (fileSize - 1) / clusterSize + 1;
		if (clustersRequired > maximumClusterCount || firstCluster >= maximumClusterCount + 2)
			return Kernel::IO::BlockIoStatus::OutOfRange;

		const UINT64 availableBytes = fileSize - offset;
		const UINTN bytesToRead = static_cast<UINTN>(availableBytes < requested ? availableBytes : requested);
		const UINT64 firstClusterIndex = offset / clusterSize;
		UINT64 clusterIndex = 0;
		UINT32 cluster = firstCluster;
		UINT8 sectorScratch[4096];

		auto getNextCluster = [&](UINT32 current, UINT32* nextCluster) -> Kernel::IO::BlockIoStatus
		{
			Kernel::IO::BlockIoStatus status = Kernel::IO::BlockIoStatus::Unsupported;
			switch (m_type)
			{
			case FATType::FAT12:
				status = FAT12Helpers::GetNextCluster(*m_device, current, m_fat16, m_partitionStartLba,
					sectorScratch, sizeof(sectorScratch), nextCluster);
				if (status == Kernel::IO::BlockIoStatus::Success &&
					(FAT12Helpers::IsBadCluster(static_cast<UINT16>(*nextCluster)) ||
						FAT12Helpers::IsFreeCluster(static_cast<UINT16>(*nextCluster))))
					return Kernel::IO::BlockIoStatus::IoError;
				break;
			case FATType::FAT16:
				status = FAT16Helpers::GetNextCluster(*m_device, current, m_fat16, m_partitionStartLba,
					sectorScratch, sizeof(sectorScratch), nextCluster);
				if (status == Kernel::IO::BlockIoStatus::Success &&
					(FAT16Helpers::IsBadCluster(static_cast<UINT16>(*nextCluster)) ||
						FAT16Helpers::IsFreeCluster(static_cast<UINT16>(*nextCluster))))
					return Kernel::IO::BlockIoStatus::IoError;
				break;
			case FATType::FAT32:
				status = FAT32Helpers::GetNextCluster(*m_device, current, m_fat32, m_partitionStartLba,
					sectorScratch, sizeof(sectorScratch), nextCluster);
				*nextCluster &= 0x0FFFFFFF;
				if (status == Kernel::IO::BlockIoStatus::Success &&
					(FAT32Helpers::IsBadCluster(*nextCluster) || FAT32Helpers::IsFreeCluster(*nextCluster)))
					return Kernel::IO::BlockIoStatus::IoError;
				break;
			case FATType::ExFAT:
				status = ExFATHelpers::GetNextCluster(*m_device, current, m_exfat, m_partitionStartLba,
					isContiguous, sectorScratch, sizeof(sectorScratch), nextCluster);
				if (status == Kernel::IO::BlockIoStatus::Success &&
					(ExFATHelpers::IsBadCluster(*nextCluster) || ExFATHelpers::IsFreeCluster(*nextCluster)))
					return Kernel::IO::BlockIoStatus::IoError;
				break;
			default:
				return Kernel::IO::BlockIoStatus::Unsupported;
			}
			if (status != Kernel::IO::BlockIoStatus::Success)
				return status;
			if (m_type == FATType::FAT12 && FAT12Helpers::IsEndOfChain(static_cast<UINT16>(*nextCluster)))
				return Kernel::IO::BlockIoStatus::IoError;
			if (m_type == FATType::FAT16 && FAT16Helpers::IsEndOfChain(static_cast<UINT16>(*nextCluster)))
				return Kernel::IO::BlockIoStatus::IoError;
			if (m_type == FATType::FAT32 && FAT32Helpers::IsEndOfChain(*nextCluster))
				return Kernel::IO::BlockIoStatus::IoError;
			if (m_type == FATType::ExFAT && ExFATHelpers::IsEndOfChain(*nextCluster))
				return Kernel::IO::BlockIoStatus::IoError;
			return *nextCluster < 2 || *nextCluster >= maximumClusterCount + 2
				? Kernel::IO::BlockIoStatus::IoError : Kernel::IO::BlockIoStatus::Success;
		};
		UINT32 slowCluster = firstCluster;
		UINT64 chainStep = 0;
		auto advanceCluster = [&](UINT32 current, UINT32* nextCluster) -> Kernel::IO::BlockIoStatus
		{
			if (isContiguous && m_type == FATType::ExFAT)
			{
				if (current == MAX_UINT32)
					return Kernel::IO::BlockIoStatus::IoError;
				*nextCluster = current + 1;
				if (*nextCluster < 2 || *nextCluster >= maximumClusterCount + 2)
					return Kernel::IO::BlockIoStatus::IoError;
				return Kernel::IO::BlockIoStatus::Success;
			}

			const Kernel::IO::BlockIoStatus status = getNextCluster(current, nextCluster);
			if (status != Kernel::IO::BlockIoStatus::Success)
				return status;
			++chainStep;
			if ((chainStep & 1) == 0)
			{
				UINT32 nextSlowCluster = 0;
				const Kernel::IO::BlockIoStatus slowStatus = getNextCluster(slowCluster, &nextSlowCluster);
				if (slowStatus != Kernel::IO::BlockIoStatus::Success)
					return slowStatus;
				slowCluster = nextSlowCluster;
			}
			return *nextCluster == slowCluster ? Kernel::IO::BlockIoStatus::IoError
				: Kernel::IO::BlockIoStatus::Success;
		};

		for (; clusterIndex < firstClusterIndex; ++clusterIndex)
		{
			UINT32 nextCluster = 0;
			const Kernel::IO::BlockIoStatus status = advanceCluster(cluster, &nextCluster);
			if (status != Kernel::IO::BlockIoStatus::Success)
				return status;
			cluster = nextCluster;
		}
		UINT8* output = static_cast<UINT8*>(buffer);
		UINTN remaining = bytesToRead;
		UINT64 offsetInCluster = offset % clusterSize;
		const UINT64 partitionEnd = m_partitionStartLba + m_partitionBlockCount;
		while (remaining != 0)
		{
			UINT64 firstSector = 0;
			switch (m_type)
			{
			case FATType::FAT12:
				firstSector = FAT12Helpers::CalculateSectorAddress(cluster, m_fat16, m_partitionStartLba);
				break;
			case FATType::FAT16:
				firstSector = FAT16Helpers::CalculateSectorAddress(cluster, m_fat16, m_partitionStartLba);
				break;
			case FATType::FAT32:
				firstSector = FAT32Helpers::CalculateSectorAddress(cluster, m_fat32, m_partitionStartLba);
				break;
			case FATType::ExFAT:
				firstSector = ExFATHelpers::CalculateSectorAddress(cluster, m_exfat, m_partitionStartLba);
				break;
			default:
				return Kernel::IO::BlockIoStatus::Unsupported;
			}
			if (firstSector == 0 || firstSector < m_partitionStartLba || firstSector >= partitionEnd ||
				sectorsPerCluster > partitionEnd - firstSector)
				return Kernel::IO::BlockIoStatus::OutOfRange;

			while (offsetInCluster < clusterSize && remaining != 0)
			{
				const UINT64 sectorIndex = offsetInCluster / m_device->BlockSize;
				const UINTN sectorOffset = static_cast<UINTN>(offsetInCluster % m_device->BlockSize);
				const UINT64 sector = firstSector + sectorIndex;
				if (sector >= partitionEnd || sectorIndex >= sectorsPerCluster)
					return Kernel::IO::BlockIoStatus::OutOfRange;
				const Kernel::IO::BlockIoStatus status = m_device->ReadBlocks(sector, 1, sectorScratch);
				if (status != Kernel::IO::BlockIoStatus::Success)
					return status;
				UINTN bytesThisSector = m_device->BlockSize - sectorOffset;
				const UINT64 bytesInCluster = clusterSize - offsetInCluster;
				if (bytesInCluster < bytesThisSector)
					bytesThisSector = static_cast<UINTN>(bytesInCluster);
				if (remaining < bytesThisSector)
					bytesThisSector = remaining;
				for (UINTN byte = 0; byte < bytesThisSector; ++byte)
					output[byte] = sectorScratch[sectorOffset + byte];
				*bytesRead += bytesThisSector;
				output += bytesThisSector;
				remaining -= bytesThisSector;
				offsetInCluster += bytesThisSector;
			}

			if (remaining != 0)
			{
				if (clusterIndex + 1 >= clustersRequired)
					return Kernel::IO::BlockIoStatus::IoError;
				UINT32 nextCluster = 0;
				const Kernel::IO::BlockIoStatus status = advanceCluster(cluster, &nextCluster);
				if (status != Kernel::IO::BlockIoStatus::Success)
					return status;
				cluster = nextCluster;
				++clusterIndex;
				offsetInCluster = 0;
			}
		}

		return Kernel::IO::BlockIoStatus::Success;
	}

	namespace DirectoryHelpers
	{
		// ============================================================================
		// Directory and String Parsing Implementation
		// ============================================================================

		UINT8 CalculateSFNChecksum(const FATDirectoryEntry& entry)
		{
			UINT8 checksum = 0;
			const UINT8* namePtr = reinterpret_cast<const UINT8*>(entry.filename);

			// Run the standard Microsoft-defined circular shift accumulation checksum over all 11 characters of the 8.3 entry
			for (int i = 0; i < 11; ++i)
			{
				checksum = ((checksum & 1) ? 0x80 : 0) + (checksum >> 1) + namePtr[i];
			}
			return checksum;
		}

		void UnpackSFN(const FATDirectoryEntry& entry, char* outBuffer, UINTN maxLen)
		{
			if (maxLen == 0 || outBuffer == nullptr) return;

			UINTN outIdx = 0;

			// Step 1: Unpack Main Filename (Up to 8 characters)
			for (int i = 0; i < 8 && outIdx < (maxLen - 1); ++i)
			{
				// SFN filesystems fill unused space with 0x20 spaces
				if (entry.filename[i] == ' ') break;

				// Handle structural case mitigation rules (such as low-case translation hooks for specific flags)
				char c = entry.filename[i];
				if (entry.reserved_nt & 0x08) // NT case mitigation: lower-case name flag
				{
					if (c >= 'A' && c <= 'Z') c += 32;
				}
				outBuffer[outIdx++] = c;
			}

			// Step 2: Evaluate extension presence (Up to 3 characters)
			if (entry.extension[0] != ' ' && outIdx < (maxLen - 2))
			{
				outBuffer[outIdx++] = '.'; // Append explicit extension separator dots
				for (int i = 0; i < 3 && outIdx < (maxLen - 1); ++i)
				{
					if (entry.extension[i] == ' ') break;

					char c = entry.extension[i];
					if (entry.reserved_nt & 0x16) // NT case mitigation: lower-case extension flag
					{
						if (c >= 'A' && c <= 'Z') c += 32;
					}
					outBuffer[outIdx++] = c;
				}
			}

			outBuffer[outIdx] = '\0'; // Guarantee safe string bounds truncation termination
		}

		void ExtractLFNChars(const FATLongNameEntry& lfnEntry, CHAR16* outBuffer13)
		{
			int dstIdx = 0;

			// A standard LFN block distributes string values across three discrete internal segment splits
			// Part 1: First 5 characters
			for (int i = 0; i < 5; ++i) outBuffer13[dstIdx++] = lfnEntry.name_characters_1[i];

			// Part 2: Middle 6 characters
			for (int i = 0; i < 6; ++i) outBuffer13[dstIdx++] = lfnEntry.name_characters_2[i];

			// Part 3: Final 2 characters
			for (int i = 0; i < 2; ++i) outBuffer13[dstIdx++] = lfnEntry.name_characters_3[i];
		}

	}
}