#pragma once
#include <TypeDefs.h>

#pragma pack(push, 1)
struct GPTHeader {
    UINT64 signature;             // Must match "EFI PART" (0x5452415020494645)
    UINT32 revision;              // e.g., 0x00010000 for version 1.0
    UINT32 header_size;           // Typically 92 bytes
    UINT32 header_crc32;          // CRC32 checksum of this header (with this field zeroed)
    UINT32 reserved0;             // Must be 0
    UINT64 my_lba;                // LBA location of this header (usually 1)
    UINT64 alternate_lba;         // LBA location of the backup GPT header
    UINT64 first_usable_lba;      // First block allocatable for partitions
    UINT64 last_usable_lba;       // Last block allocatable for partitions
    UINT128 disk_guid;             // Unique identifier for the entire disk
    UINT64 partition_entry_lba;   // Starting LBA of partition entries (usually 2)
    UINT32 num_partition_entries; // Number of entries in table (usually 128)
    UINT32 size_partition_entry;  // Size of each entry (typically 128 bytes)
    UINT32 partition_entry_array_crc32; // CRC32 checksum of the entire entry array

    // The remaining bytes of the sector block (up to 512+ bytes) are reserved by UEFI
};

// Individual Partition Record - Found in the array starting at header.partition_entry_lba
struct GPTPartitionEntry {
    UINT128  partition_type_guid;   // Matches content types (e.g., Basic Data or ESP)
    UINT128  unique_partition_guid;  // Unique ID unique to this specific instance
    UINT64 start_lba;             // First block of this partition (inclusive)
    UINT64 end_lba;               // Last block of this partition (inclusive)
    UINT64 attributes;            // Flags (e.g., bit 60 = read-only, bit 62 = hidden)
    char16_t partition_name[36];    // 36-character human-readable name in UTF-16LE
};

#pragma pack(pop)