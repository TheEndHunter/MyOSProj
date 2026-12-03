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
			if (next_cluster == nullptr || sector_scratch_pad == nullptr || !IsValid(boot_sector) || current_cluster < 2 || device.BlockSize != boot_sector.bytes_per_sector || scratch_pad_size < device.BlockSize)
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
			return partition_start_lba + boot_sector.cluster_heap_offset
				+ static_cast<UINT64>(cluster_number - 2) * GetSectorsPerCluster(boot_sector);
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
			if (cluster_number < 2 || !IsValid(boot_sector) || cluster_number >= boot_sector.cluster_count + 2) return 0;
			UINT64 fat_offset_bytes = static_cast<UINT64>(cluster_number) * sizeof(UINT32);
			UINT64 fat_sector = fat_offset_bytes / GetBytesPerSector(boot_sector);
			return partition_start_lba + boot_sector.fat_offset + fat_sector;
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
			if (boot_sector.volume_length == 0 || boot_sector.fat_length == 0 || boot_sector.cluster_count == 0) return false;
			if (boot_sector.root_dir_cluster < 2
				|| static_cast<UINT64>(boot_sector.root_dir_cluster) >= static_cast<UINT64>(boot_sector.cluster_count) + 2) return false;
			if (boot_sector.fat_offset >= boot_sector.cluster_heap_offset) return false;
			if (static_cast<UINT64>(boot_sector.fat_offset)
				+ static_cast<UINT64>(boot_sector.number_of_fats) * boot_sector.fat_length > boot_sector.cluster_heap_offset) return false;
			if (static_cast<UINT64>(boot_sector.cluster_heap_offset)
				+ static_cast<UINT64>(boot_sector.cluster_count) * GetSectorsPerCluster(boot_sector) > boot_sector.volume_length) return false;
			if ((static_cast<UINT64>(boot_sector.cluster_count) + 2) * sizeof(UINT32)
				> static_cast<UINT64>(boot_sector.fat_length) * GetBytesPerSector(boot_sector)) return false;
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
			if (next_cluster == nullptr || !IsValid(boot_sector) || current_cluster < 2 || static_cast<UINT64>(current_cluster) >= static_cast<UINT64>(boot_sector.cluster_count) + 2)
				return Kernel::IO::BlockIoStatus::InvalidParameters;
			*next_cluster = 0xFFFFFFFF;
			if (is_contiguous)
			{
				UINT32 next_value = current_cluster + 1;
				if (static_cast<UINT64>(next_value) >= static_cast<UINT64>(boot_sector.cluster_count) + 2)
					return Kernel::IO::BlockIoStatus::OutOfRange;
				*next_cluster = next_value;
				return Kernel::IO::BlockIoStatus::Success;
			}
			UINT32 bytes_per_sector = GetBytesPerSector(boot_sector);
			if (sector_scratch_pad == nullptr || device.BlockSize != bytes_per_sector || scratch_pad_size < device.BlockSize)
				return Kernel::IO::BlockIoStatus::InvalidParameters;
			UINT64 fat_sector = GetExFATEntrySector(current_cluster, boot_sector, partition_start_lba);
			if (fat_sector == 0)
				return Kernel::IO::BlockIoStatus::OutOfRange;
			UINT32 fat_offset = GetExFATEntryOffset(current_cluster, boot_sector);
			if (fat_offset + sizeof(UINT32) > device.BlockSize)
				return Kernel::IO::BlockIoStatus::InvalidParameters;
			Kernel::IO::BlockIoStatus status = device.ReadBlocks(fat_sector, 1, sector_scratch_pad);
			if (status != Kernel::IO::BlockIoStatus::Success)
				return status;
			*next_cluster = static_cast<UINT32>(sector_scratch_pad[fat_offset])
				| (static_cast<UINT32>(sector_scratch_pad[fat_offset + 1]) << 8)
				| (static_cast<UINT32>(sector_scratch_pad[fat_offset + 2]) << 16)
				| (static_cast<UINT32>(sector_scratch_pad[fat_offset + 3]) << 24);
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
			if (fileEntry->entry_type != 0x85 || fileEntry->secondary_count < 2 || entryCount > entries_available)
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
			for (UINT32 index = 1; index < entryCount; ++index)
			{
				const auto* generic = reinterpret_cast<const ExFATGenericEntry*>(entry_stream_buffer + index * sizeof(ExFATGenericEntry));
				if (generic->entry_type == 0xC0)
				{
					if (stream != nullptr)
						return false;
					stream = reinterpret_cast<const ExFATStreamExtensionEntry*>(generic);
				}
				else if (generic->entry_type == 0xC1)
				{
					const auto* nameEntry = reinterpret_cast<const ExFATFileNameEntry*>(generic);
					for (UINTN character = 0; character < 15 && nameCharactersWritten < 255; ++character)
						out_record.file_name[nameCharactersWritten++] = nameEntry->file_name[character];
				}
			}

			if (stream == nullptr || stream->name_length == 0 || stream->name_length > nameCharactersWritten ||
				stream->valid_data_length > stream->file_length ||
				(stream->file_length != 0 && stream->first_cluster < 2))
			{
				out_record.Clear();
				return false;
			}

			out_record.attributes = fileEntry->file_attributes;
			out_record.first_cluster = stream->first_cluster;
			out_record.file_length = stream->file_length;
			out_record.valid_data_length = stream->valid_data_length;
			out_record.is_contiguous = (stream->general_flags & EXFAT_FLAG_NO_FAT_CHAIN) != 0;
			out_record.is_directory = (fileEntry->file_attributes & FAT_ATTR_DIRECTORY) != 0;
			out_record.name_length = stream->name_length;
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

		UINT8* bootSector = new  UINT8[device.BlockSize]; // Ensure block size is valid for reading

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
			volumeBlockCount = GetTotalSectors(candidate.m_fat16);
			break;
		case FATType::FAT32:
			candidate.m_fat32 = *reinterpret_cast<const FAT32BootSector*>(bootSector);
			volumeBlockCount = candidate.m_fat32.total_sectors_32;
			break;
		case FATType::ExFAT:
			candidate.m_exfat = *reinterpret_cast<const ExFATBootSector*>(bootSector);
			volumeBlockCount = candidate.m_exfat.volume_length;
			break;
		case FATType::FAT12:
			return Kernel::IO::BlockIoStatus::Unsupported;
		default:
			return Kernel::IO::BlockIoStatus::InvalidParameters;
		}

		if (volumeBlockCount == 0 || volumeBlockCount > partitionBlockCount)
			return Kernel::IO::BlockIoStatus::OutOfRange;
		*volume = candidate;
		return Kernel::IO::BlockIoStatus::Success;
	}

	Kernel::IO::BlockIoStatus FATVolume::ReadFile(const FATDirectoryEntry& entry, UINTN bufferSize, void* buffer, UINTN* bytesRead) const
	{
		if (m_type == FATType::ExFAT || (entry.attributes & (FAT_ATTR_DIRECTORY | FAT_ATTR_VOLUME_ID)) != 0)
			return Kernel::IO::BlockIoStatus::InvalidParameters;
		return ReadFileData(entry.GetFirstCluster(), entry.file_size, false, bufferSize, buffer, bytesRead);
	}

	Kernel::IO::BlockIoStatus FATVolume::ReadFile(const ExFATHelpers::AssembledExFATRecord& entry, UINTN bufferSize, void* buffer, UINTN* bytesRead) const
	{
		if (m_type != FATType::ExFAT || entry.is_directory)
			return Kernel::IO::BlockIoStatus::InvalidParameters;
		if (bytesRead == nullptr)
			return Kernel::IO::BlockIoStatus::InvalidParameters;
		*bytesRead = 0;
		if (entry.file_length > bufferSize || entry.file_length > MAX_UINTN || (entry.file_length != 0 && buffer == nullptr))
			return Kernel::IO::BlockIoStatus::OutOfRange;
		if (entry.valid_data_length > entry.file_length)
			return Kernel::IO::BlockIoStatus::InvalidParameters;

		UINTN validBytesRead = 0;
		const Kernel::IO::BlockIoStatus status = ReadFileData(entry.first_cluster, entry.valid_data_length, entry.is_contiguous,
			bufferSize, buffer, &validBytesRead);
		if (status != Kernel::IO::BlockIoStatus::Success)
			return status;
		UINT8* output = static_cast<UINT8*>(buffer);
		for (UINTN index = validBytesRead; index < static_cast<UINTN>(entry.file_length); ++index)
			output[index] = 0;
		*bytesRead = static_cast<UINTN>(entry.file_length);
		return Kernel::IO::BlockIoStatus::Success;
	}

	Kernel::IO::BlockIoStatus FATVolume::ReadRootFile(const CHAR16* fileName, UINTN bufferSize, void* buffer, UINTN* bytesRead) const
	{
		if (!IsMounted())
			return Kernel::IO::BlockIoStatus::NotReady;
		if (fileName == nullptr || fileName[0] == 0 || bytesRead == nullptr)
			return Kernel::IO::BlockIoStatus::InvalidParameters;

		if (m_type == FATType::FAT16 || m_type == FATType::FAT32)
		{
			UINT8 requestedName[11];
			if (!MakeShortFileName(fileName, requestedName))
				return Kernel::IO::BlockIoStatus::Unsupported;

			UINT8 sectorBuffer[512];
			auto findInSector = [&](UINT64 sector) -> Kernel::IO::BlockIoStatus
			{
				const Kernel::IO::BlockIoStatus readStatus = m_device->ReadBlocks(sector, 1, sectorBuffer);
				if (readStatus != Kernel::IO::BlockIoStatus::Success)
					return readStatus;
				const auto* entries = reinterpret_cast<const FATDirectoryEntry*>(sectorBuffer);
				for (UINTN index = 0; index < m_device->BlockSize / sizeof(FATDirectoryEntry); ++index)
				{
					const FATDirectoryEntry& entry = entries[index];
					if (static_cast<UINT8>(entry.filename[0]) == 0)
						return Kernel::IO::BlockIoStatus::NotFound;
					if (static_cast<UINT8>(entry.filename[0]) == 0xE5 || entry.attributes == FAT_ATTR_LONG_NAME ||
						(entry.attributes & (FAT_ATTR_DIRECTORY | FAT_ATTR_VOLUME_ID)) != 0)
						continue;
					BOOLEAN matches = TRUE;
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
					if (matches)
						return ReadFile(entry, bufferSize, buffer, bytesRead);
				}
				return Kernel::IO::BlockIoStatus::Success;
			};

			if (m_type == FATType::FAT16)
			{
				const UINT64 rootSector = FAT16Helpers::GetRootDirectorySector(m_fat16, m_partitionStartLba);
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

		UINT8 sectorBuffer[512];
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
							if (fileName[nameIndex] == 0 || FoldAsciiCase(fileName[nameIndex]) != FoldAsciiCase(record.file_name[nameIndex]))
								matches = FALSE;
						}
						if (matches && fileName[nameIndex] == 0)
							return ReadFile(record, bufferSize, buffer, bytesRead);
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
		if (!IsMounted())
			return Kernel::IO::BlockIoStatus::NotReady;
		if (fileSize == 0)
			return Kernel::IO::BlockIoStatus::Success;
		if (buffer == nullptr || fileSize > bufferSize || fileSize > MAX_UINTN)
			return Kernel::IO::BlockIoStatus::OutOfRange;

		UINT32 sectorsPerCluster = 0;
		UINT64 maximumClusterCount = 0;
		switch (m_type)
		{
		case FATType::FAT16:
			sectorsPerCluster = m_fat16.sectors_per_cluster;
			maximumClusterCount = GetTotalSectors(m_fat16) / sectorsPerCluster;
			break;
		case FATType::FAT32:
			sectorsPerCluster = m_fat32.sectors_per_cluster;
			maximumClusterCount = m_fat32.total_sectors_32 / sectorsPerCluster;
			break;
		case FATType::ExFAT:
			sectorsPerCluster = ExFATHelpers::GetSectorsPerCluster(m_exfat);
			maximumClusterCount = m_exfat.cluster_count;
			break;
		default:
			return Kernel::IO::BlockIoStatus::Unsupported;
		}
		if (sectorsPerCluster == 0 || firstCluster < 2)
			return Kernel::IO::BlockIoStatus::InvalidParameters;

		const UINT64 clusterSize = static_cast<UINT64>(sectorsPerCluster) * m_device->BlockSize;
		const UINT64 clustersRequired = (fileSize - 1) / clusterSize + 1;
		if (clustersRequired > maximumClusterCount)
			return Kernel::IO::BlockIoStatus::OutOfRange;

		UINT8 sectorScratch[512];
		UINT8* output = static_cast<UINT8*>(buffer);
		UINT64 remaining = fileSize;
		UINT32 cluster = firstCluster;
		for (UINT64 clusterIndex = 0; clusterIndex < clustersRequired; ++clusterIndex)
		{
			UINT64 firstSector = 0;
			switch (m_type)
			{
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
			if (firstSector < m_partitionStartLba || firstSector >= m_partitionStartLba + m_partitionBlockCount)
				return Kernel::IO::BlockIoStatus::OutOfRange;

			for (UINT32 sectorIndex = 0; sectorIndex < sectorsPerCluster && remaining != 0; ++sectorIndex)
			{
				const UINT64 sector = firstSector + sectorIndex;
				if (sector >= m_partitionStartLba + m_partitionBlockCount)
					return Kernel::IO::BlockIoStatus::OutOfRange;
				const UINTN bytesThisSector = static_cast<UINTN>(remaining < m_device->BlockSize ? remaining : m_device->BlockSize);
				void* destination = bytesThisSector == m_device->BlockSize ? static_cast<void*>(output) : static_cast<void*>(sectorScratch);
				const Kernel::IO::BlockIoStatus status = m_device->ReadBlocks(sector, 1, destination);
				if (status != Kernel::IO::BlockIoStatus::Success)
					return status;
				if (bytesThisSector != m_device->BlockSize)
					for (UINTN byte = 0; byte < bytesThisSector; ++byte) output[byte] = sectorScratch[byte];
				output += bytesThisSector;
				remaining -= bytesThisSector;
			}

			if (remaining == 0)
				break;

			// Only look up the next cluster if more data remains to be read
			if (clusterIndex + 1 < clustersRequired)
			{
				UINT32 nextCluster = 0;
				Kernel::IO::BlockIoStatus status = Kernel::IO::BlockIoStatus::Unsupported;
				switch (m_type)
				{
				case FATType::FAT16:
					status = FAT16Helpers::GetNextCluster(*m_device, cluster, m_fat16, m_partitionStartLba, sectorScratch, sizeof(sectorScratch), &nextCluster);
					if (status == Kernel::IO::BlockIoStatus::Success && (FAT16Helpers::IsBadCluster(static_cast<UINT16>(nextCluster)) || FAT16Helpers::IsFreeCluster(static_cast<UINT16>(nextCluster))))
						return Kernel::IO::BlockIoStatus::IoError;
					break;
				case FATType::FAT32:
					status = FAT32Helpers::GetNextCluster(*m_device, cluster, m_fat32, m_partitionStartLba, sectorScratch, sizeof(sectorScratch), &nextCluster);
					nextCluster &= 0x0FFFFFFF;
					if (status == Kernel::IO::BlockIoStatus::Success && (FAT32Helpers::IsBadCluster(nextCluster) || FAT32Helpers::IsFreeCluster(nextCluster)))
						return Kernel::IO::BlockIoStatus::IoError;
					break;
				case FATType::ExFAT:
					status = ExFATHelpers::GetNextCluster(*m_device, cluster, m_exfat, m_partitionStartLba, isContiguous, sectorScratch, sizeof(sectorScratch), &nextCluster);
					if (status == Kernel::IO::BlockIoStatus::Success && (ExFATHelpers::IsBadCluster(nextCluster) || ExFATHelpers::IsFreeCluster(nextCluster)))
						return Kernel::IO::BlockIoStatus::IoError;
					break;
				default:
					return Kernel::IO::BlockIoStatus::Unsupported;
				}
				if (status != Kernel::IO::BlockIoStatus::Success)
					return status;
				cluster = nextCluster;
			}
		}

		if (remaining != 0)
			return Kernel::IO::BlockIoStatus::IoError;
		*bytesRead = static_cast<UINTN>(fileSize);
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