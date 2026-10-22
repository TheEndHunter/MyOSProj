#include "FAT.h"

namespace Common::System::IO::FileSystems::FAT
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

		UINT32 GetNextCluster(UINT32 current_cluster, const FAT16BootSector& boot_sector, UINT64 partition_start_lba, UINT8* sector_scratch_pad)
		{
			if (sector_scratch_pad == nullptr || !IsValid(boot_sector) || current_cluster < 2) return 0xFFFF;

			// FIXED: These now link and compile perfectly with your header declarations
			UINT64 fat_sector = GetFATEntrySector(current_cluster, boot_sector, partition_start_lba);
			if (fat_sector == 0) return 0xFFFF;
			UINT32 fat_offset = GetFATEntryOffset(current_cluster, boot_sector);

			if (!ReadDiskSector(fat_sector, sector_scratch_pad))
			{
				return 0x0000;
			}

			UINT16 next_cluster = static_cast<UINT16>(sector_scratch_pad[fat_offset])
				| static_cast<UINT16>(sector_scratch_pad[fat_offset + 1] << 8);
			return static_cast<UINT32>(next_cluster);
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

		UINT32 FAT32Helpers::GetNextCluster(UINT32 current_cluster, const FAT32BootSector& boot_sector, UINT64 partition_start_lba, UINT8* sector_scratch_pad)
		{
			if (sector_scratch_pad == nullptr || !IsValid(boot_sector) || current_cluster < 2) return 0x0FFFFFFF;

			UINT64 fat_sector = GetFATEntrySector(current_cluster, boot_sector, partition_start_lba);
			if (fat_sector == 0) return 0x0FFFFFFF;
			UINT32 fat_offset = GetFATEntryOffset(current_cluster, boot_sector);

			if (!ReadDiskSector(fat_sector, sector_scratch_pad))
			{
				return 0x00000000;
			}

			UINT32 raw_entry = static_cast<UINT32>(sector_scratch_pad[fat_offset])
				| (static_cast<UINT32>(sector_scratch_pad[fat_offset + 1]) << 8)
				| (static_cast<UINT32>(sector_scratch_pad[fat_offset + 2]) << 16)
				| (static_cast<UINT32>(sector_scratch_pad[fat_offset + 3]) << 24);
			return raw_entry & 0x0FFFFFFF;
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

		UINT32 GetNextCluster(UINT32 current_cluster, const ExFATBootSector& boot_sector, UINT64 partition_start_lba, bool is_contiguous, UINT8* sector_scratch_pad)
		{
			if (sector_scratch_pad == nullptr || !IsValid(boot_sector)
				|| current_cluster < 2
				|| static_cast<UINT64>(current_cluster) >= static_cast<UINT64>(boot_sector.cluster_count) + 2) return 0xFFFFFFFF;

			if (is_contiguous)
			{
				UINT32 next_cluster = current_cluster + 1;
				if (static_cast<UINT64>(next_cluster) >= static_cast<UINT64>(boot_sector.cluster_count) + 2)
				{
					return 0xFFFFFFFF;
				}
				return next_cluster;
			}
			UINT64 fat_sector = GetExFATEntrySector(current_cluster, boot_sector, partition_start_lba);
			if (fat_sector == 0) return 0xFFFFFFFF;
			UINT32 fat_offset = GetExFATEntryOffset(current_cluster, boot_sector);
			if (!ReadDiskSector(fat_sector, sector_scratch_pad))
			{
				return 0x00000000;
			}
			return static_cast<UINT32>(sector_scratch_pad[fat_offset])
				| (static_cast<UINT32>(sector_scratch_pad[fat_offset + 1]) << 8)
				| (static_cast<UINT32>(sector_scratch_pad[fat_offset + 2]) << 16)
				| (static_cast<UINT32>(sector_scratch_pad[fat_offset + 3]) << 24);
		}

		bool AssembleEntrySet(
			const UINT8* entry_stream_buffer,
			UINT32 entries_available,
			AssembledExFATRecord& out_record,
			UINT32& out_entries_consumed)
		{
			out_entries_consumed = 0;
			if (entries_available == 0 || entry_stream_buffer == nullptr) return false;

			out_record.Clear();

			// Map the initial pointer to generic entry types to check visibility codes
			const auto* generic_entries = reinterpret_cast<const ExFATGenericEntry*>(entry_stream_buffer);
			UINT8 master_type = generic_entries[0].entry_type;

			// Rule A: 0x00 marks absolute termination point of directory stream block
			if (master_type == 0x00) return false;

			// Rule B: If bit 7 is clear, this specific entry slot is inactive/deleted
			if ((master_type & 0x80) == 0)
			{
				out_entries_consumed = 1; // Advance the parsing window by exactly 1 entry slot
				return false;
			}

			// Rule C: We must encounter a primary File Directory entry (0x85) to start an assembly set
			if (master_type != 0x85)
			{
				out_entries_consumed = 1; // Skip unexpected types safely
				return false;
			}

			// Safely cast to the true structural File metadata layout
			const auto* file_entry = reinterpret_cast<const ExFATFileEntry*>(&generic_entries[0]);
			UINT32 required_secondaries = file_entry->secondary_count;

			// Integrity check: Ensure the stream buffer contains the entire set before proceeding
			if (required_secondaries < 2 || (required_secondaries + 1) > entries_available)
			{
				out_entries_consumed = 1; // Malformed boundary step fallback
				return false;
			}

			// Populate base record parameters from primary block
			out_record.attributes = file_entry->file_attributes;
			out_record.is_directory = (file_entry->file_attributes & FAT_ATTR_DIRECTORY) != 0;

			// Step 2: Unpack the mandatory Stream Extension entry (Guaranteed to sit at index 1)
			UINT8 stream_type = generic_entries[1].entry_type;
			if (stream_type != 0xC0) // Must match Stream Extension type signature code
			{
				out_entries_consumed = 1;
				return false;
			}

			const auto* stream_entry = reinterpret_cast<const ExFATStreamExtensionEntry*>(&generic_entries[1]);
			out_record.first_cluster = stream_entry->first_cluster;
			out_record.file_length = stream_entry->file_length;
			out_record.valid_data_length = stream_entry->valid_data_length;
			out_record.name_length = stream_entry->name_length;
			out_record.is_contiguous = (stream_entry->general_flags & EXFAT_FLAG_NO_FAT_CHAIN) != 0;

			// Step 3: Unpack string block array loops (Spans from index 2 onwards)
			UINT32 name_char_copied = 0;
			for (UINT32 sub_idx = 2; sub_idx <= required_secondaries; ++sub_idx)
			{
				if (generic_entries[sub_idx].entry_type != 0xC1) // Verify File Name secondary signature
				{
					break; // Break if sub-component block signature validation fails
				}

				const auto* name_entry = reinterpret_cast<const ExFATFileNameEntry*>(&generic_entries[sub_idx]);

				// Copy up to 15 characters out of the sub-entry character block array context
				for (int c = 0; c < 15; ++c)
				{
					if (name_char_copied >= out_record.name_length) break;
					out_record.file_name[name_char_copied++] = name_entry->file_name[c];
				}
			}

			// Set fully consumed window limits (Primary + all related active secondary blocks)
			out_entries_consumed = 1 + required_secondaries;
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

		const auto* exfat_boot_sector = reinterpret_cast<const ExFATBootSector*>(boot_sector_buffer);
		if (ExFATHelpers::IsValid(*exfat_boot_sector))
		{
			return FATType::ExFAT;
		}

		const auto* b16 = reinterpret_cast<const FAT16BootSector*>(boot_sector_buffer);
		if (FAT16Helpers::IsValid(*b16)) return FATType::FAT16;

		const auto* b32 = reinterpret_cast<const FAT32BootSector*>(boot_sector_buffer);
		if (FAT32Helpers::IsValid(*b32)) return FATType::FAT32;

		if (b16->bytes_per_sector < 512 || b16->bytes_per_sector > 4096
			|| !IsPowerOfTwo(b16->bytes_per_sector)
			|| !IsPowerOfTwo(b16->sectors_per_cluster)
			|| b16->fat_count == 0 || b16->fat_count > 2) return FATType::Unknown;
		UINT32 total_sectors = GetTotalSectors(*b16);
		UINT32 fat_size = b16->sectors_per_fat != 0 ? b16->sectors_per_fat : b32->sectors_per_fat_32;
		if (total_sectors == 0 || fat_size == 0) return FATType::Unknown;
		UINT64 overhead_sectors = b16->reserved_sectors
			+ static_cast<UINT64>(b16->fat_count) * fat_size
			+ (static_cast<UINT64>(b16->root_entry_count) * sizeof(FATDirectoryEntry)
				+ b16->bytes_per_sector - 1) / b16->bytes_per_sector;
		if (overhead_sectors >= total_sectors) return FATType::Unknown;
		UINT32 total_clusters = static_cast<UINT32>((total_sectors - overhead_sectors) / b16->sectors_per_cluster);
		if (total_clusters < 4085) return FATType::FAT12;
		if (total_clusters < 65525) return FATType::FAT16;
		return FATType::FAT32;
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