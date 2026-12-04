#pragma once
#include <TypeDefs.h>
#include <System/IO/BlockDevice.h>

#pragma pack(push, 1)

namespace Kernel::System::IO::FileSystems::FAT
{
    struct FAT16BootSector
    {
        UINT8  jmp_code[3];          // Usually 0xEB 0x3C 0x90 or 0xE9
        CHAR   oem_name[8];          // e.g., "MSWIN4.1"
        UINT16 bytes_per_sector;     // Usually 512
        UINT8  sectors_per_cluster;  // Must be a power of 2 (1, 2, 4, 8, ..., 128)
        UINT16 reserved_sectors;     // Number of sectors before the first FAT (usually 1)
        UINT8  fat_count;            // Almost always 2
        UINT16 root_entry_count;     // Number of 32-byte entries in root dir (typically 512)
        UINT16 total_sectors_16;     // If 0, use total_sectors_32 instead
        UINT8  media_type;           // 0xF8 for fixed hard disks
        UINT16 sectors_per_fat;      // Size of a single FAT structure in sectors
        UINT16 sectors_per_track;
        UINT16 head_count;
        UINT32 hidden_sectors;       // Count of hidden sectors preceding partition
        UINT32 total_sectors_32;     // Used if total_sectors_16 == 0
        UINT8  drive_number;         // 0x00 for floppy, 0x80 for hard drive
        UINT8  reserved1;            // Used by Windows NT (flags)
        UINT8  boot_signature;       // Must be 0x29 to indicate next 3 fields exist
        UINT32 volume_serial;
        CHAR   volume_label[11];     // Matches root directory entry string if present
        CHAR   fs_type_string[8];    // System type text string, padding filled: "FAT16   "
        UINT8  boot_code[448];       // Executable bootloader code bootstrap code
        UINT16 boot_signature_word;  // Validation constant: 0xAA55
    };

    struct FAT32BootSector {
        UINT8  jmp_code[3];          // Usually 0xEB 0x58 0x90 or 0xE9
        CHAR     oem_name[8];
        UINT16 bytes_per_sector;
        UINT8  sectors_per_cluster;
        UINT16 reserved_sectors;     // Typically 32 for FAT32 filesystems
        UINT8  fat_count;            // Almost always 2
        UINT16 root_entry_count;     // Crucial: Must be 0 on FAT32 volumes
        UINT16 total_sectors_16;     // Crucial: Must be 0 on FAT32 volumes
        UINT8  media_type;           // 0xF8 for fixed disks
        UINT16 sectors_per_fat_16;   // Crucial: Must be 0 on FAT32 volumes
        UINT16 sectors_per_track;
        UINT16 head_count;
        UINT32 hidden_sectors;
        UINT32 total_sectors_32;     // Total sector count of volume
        UINT32 sectors_per_fat_32;   // Size of a single FAT structure in sectors
        UINT16 mirror_flags;         // Bits 0-3: Active FAT index, Bit 7: Mirroring enabled
        UINT16 fs_version;           // High byte major, low byte minor (usually 0x0000)
        UINT32 root_cluster;         // First cluster of root directory (usually 2)
        UINT16 fs_info_sector;       // Sector location of FSINFO structure (usually 1)
        UINT16 backup_boot_sector;   // Sector location of boot record backup (usually 6)
        UINT8  reserved[12];         // Reserved for future extensions
        UINT8  drive_number;
        UINT8  reserved1;
        UINT8  boot_signature;       // Must be 0x29
        UINT32 volume_serial;
        CHAR     volume_label[11];
        CHAR     fs_type_string[8];    // System type text string, padding filled: "FAT32   "
        UINT8  boot_code[420];       // Executable bootloader bootstrap code
        UINT16 boot_signature_word;  // Validation constant: 0xAA55
    };

    struct ExFATBootSector {
        UINT8  jmp_code[3];          // Usually 0xEB 0x76 0x90
        CHAR     fs_name[8];           // Validation string: "EXFAT   "
        UINT8  must_be_zero[53];     // Zero filled padding region
        UINT64 partition_offset;     // Starting LBA offset of partition on physical drive
        UINT64 volume_length;        // Entire volume length boundary in sectors
        UINT32 fat_offset;           // Sector address location of the allocation table
        UINT32 fat_length;           // Total table allocation length in sectors
        UINT32 cluster_heap_offset;  // Sector address location of data storage clusters
        UINT32 cluster_count;        // Max data storage index limit
        UINT32 root_dir_cluster;     // First cluster of root directory
        UINT32 volume_serial;
        UINT16 fs_revision;          // Revision tracking numbers
        UINT16 volume_flags;         // Status indications (Active FAT index, Dirty flags)
        UINT8  bytes_per_sector_shift;   // Value `N` where sector size = 2^N (e.g. 9 = 512 bytes)
        UINT8  sectors_per_cluster_shift;// Value `N` where cluster size = 2^N (e.g. 3 = 8 sectors)
        UINT8  number_of_fats;           // Always 1 unless TexFAT is active
        UINT8  drive_select;          // Int 13h drive assignment indicator
        UINT8  percent_in_use;        // Diagnostic block allocation visualizer hint
        UINT8  reserved[7];           // Pad bytes for future allocation adjustments
        UINT8  boot_code[390];       // Executable bootloader bootstrap code
        UINT16 boot_signature_word;  // Validation constant: 0xAA55
    };

    struct FATDirectoryEntry
    {
        CHAR     filename[8];      // Space-padded. 1st byte: 0x00 = End of dir, 0xE5 = Deleted
        CHAR     extension[3];     // Space-padded extension
        UINT8    attributes;       // Attributes
        UINT8    reserved_nt;      // Case information flags used by Windows NT
        UINT8    create_time_ms;   // Millisecond creation timestamp component
        UINT16   create_time;      // Standard MS-DOS Time format
        UINT16   create_date;      // Standard MS-DOS Date format
        UINT16   last_access_date; // Standard MS-DOS Date format
        UINT16   cluster_high;     // Top 16 bits of cluster index (Always 0 on FAT12/16)
        UINT16   last_mod_time;    // Standard MS-DOS Time format
        UINT16   last_mod_date;    // Standard MS-DOS Date format
        UINT16   cluster_low;      // Lower 16 bits of cluster index
        UINT32   file_size;        // Size of file in bytes (0 for subdirectories)

        inline UINT32 GetFirstCluster() const {
            return (static_cast<UINT32>(cluster_high) << 16) | cluster_low;
        }
    };

    struct FATLongNameEntry
    {
        UINT8    sequence_number;  // Or-ed with 0x40 (Bit 6) if it's the final LFN piece
        CHAR16   name_characters_1[5]; // First 5 UTF-16LE characters
        UINT8    attributes;       // MUST be exactly 0x0F (FAT_ATTR_LONG_NAME)
        UINT8    reserved1;        // Always 0x00
        UINT8    checksum;         // Checksum generated from the paired SFN filename
        CHAR16   name_characters_2[6]; // Next 6 UTF-16LE characters
        UINT16   reserved2;        // Always 0x0000
        CHAR16   name_characters_3[2]; // Final 2 UTF-16LE characters
    };

    struct ExFATGenericEntry {
        UINT8 entry_type;          // Type identifier code (Bit 7 = InUse flag)
        UINT8 custom_data[31];
    };

    struct ExFATFileEntry
    {
        UINT8    entry_type;             // Must be 0x85 (InUse=1, Type=5)
        UINT8    secondary_count;        // Minimum 2 (Stream Extension + Name Entry)
        UINT16   set_checksum;           // Checksum verifying all components in this set
        UINT16   file_attributes;        // Standard directory/file system attribute flags
        UINT16   reserved1;
        UINT32   create_timestamp;       // 32-bit double-word representation
        UINT32   last_mod_timestamp;
        UINT32   last_access_timestamp;
        UINT8    create_10ms_increment;  // High precision adjustment components
        UINT8    last_mod_10ms_increment;
        UINT8    create_utc_offset;
        UINT8    last_mod_utc_offset;
        UINT8    last_access_utc_offset;
        UINT8    reserved2[7];
    };

    struct ExFATStreamExtensionEntry
    {
        UINT8    entry_type;             // Must be 0xC0 (InUse=1, Secondary=1, Type=0)
        UINT8    general_flags;          // Bit 1: NoFatChain
        UINT8    reserved1;
        UINT8    name_length;            // Full string character count size length 
        UINT16   name_hash;              // Quick lookup tracking hash value 
        UINT16   reserved2;
        UINT64   valid_data_length;      // Actual written file capacity size boundary
        UINT32   reserved3;
        UINT32   first_cluster;          // Allocation map target data cluster pointer
        UINT64   file_length;            // Max data threshold footprint size boundary
    };

    struct ExFATFileNameEntry
    {
        UINT8    entry_type;             // Must be 0xC1 (InUse=1, Secondary=1, Type=1)
        UINT8    general_flags;
        CHAR16   file_name[15];          // Holds exactly 15 UTF-16LE characters
    };

    struct ExFATUpcaseTableEntry
    {
        UINT8 entry_type;
        UINT8 reserved1[3];
        UINT32 checksum;
        UINT8 reserved2[12];
        UINT32 first_cluster;
        UINT64 data_length;
    };

#pragma pack(pop)

    enum FATAttributes : UINT8 {
        FAT_ATTR_READ_ONLY = 0x01,
        FAT_ATTR_HIDDEN = 0x02,
        FAT_ATTR_SYSTEM = 0x04,
        FAT_ATTR_VOLUME_ID = 0x08,
        FAT_ATTR_DIRECTORY = 0x10,
        FAT_ATTR_ARCHIVE = 0x20,
        FAT_ATTR_LONG_NAME = 0x0F
    };

    static_assert(sizeof(FATDirectoryEntry) == 32, "FATDirectoryEntry layout error!");
    static_assert(sizeof(FATLongNameEntry) == 32, "FATLongNameEntry layout error!");
    static_assert(sizeof(FAT16BootSector) == 512, "FAT16BootSector size mismatch!");
    static_assert(sizeof(FAT32BootSector) == 512, "FAT32BootSector size mismatch!");
    static_assert(sizeof(ExFATBootSector) == 512, "ExFATBootSector size mismatch!");
    static_assert(sizeof(ExFATGenericEntry) == 32, "exFAT structure framing layout alignment exception!");
    static_assert(sizeof(ExFATFileEntry) == 32, "exFAT structure framing layout alignment exception!");
    static_assert(sizeof(ExFATStreamExtensionEntry) == 32, "exFAT structure framing layout alignment exception!");
    static_assert(sizeof(ExFATFileNameEntry) == 32, "exFAT structure framing layout alignment exception!");
    static_assert(sizeof(ExFATUpcaseTableEntry) == 32, "exFAT upcase table entry layout mismatch!");

    // Pass MBRPartitionEntry::StartingLBA or GPTPartitionEntry::start_lba as the partition start.
    namespace FAT12Helpers
    {
        UINT64 CalculateSectorAddress(UINT32 cluster_number, const FAT16BootSector& boot_sector, UINT64 partition_start_lba);
        UINT64 GetRootDirectorySector(const FAT16BootSector& boot_sector, UINT64 partition_start_lba);
        UINT64 GetFATEntrySector(UINT32 cluster_number, const FAT16BootSector& boot_sector, UINT64 partition_start_lba);
        UINT32 GetFATEntryOffset(UINT32 cluster_number, const FAT16BootSector& boot_sector);
        bool IsValid(const FAT16BootSector& boot_sector);
        bool IsEndOfChain(UINT16 fat_entry_value);
        bool IsBadCluster(UINT16 fat_entry_value);
        bool IsFreeCluster(UINT16 fat_entry_value);
        Kernel::IO::BlockIoStatus GetNextCluster(const Kernel::IO::BlockDevice& device, UINT32 current_cluster, const FAT16BootSector& boot_sector, UINT64 partition_start_lba, UINT8* sector_scratch_pad, UINTN scratch_pad_size, UINT32* next_cluster);
    }
    namespace FAT16Helpers
    {
        UINT64 CalculateSectorAddress(UINT32 cluster_number, const FAT16BootSector& boot_sector, UINT64 partition_start_lba);
        UINT64 GetRootDirectorySector(const FAT16BootSector& boot_sector, UINT64 partition_start_lba);
        UINT64 GetDataRegionSector(const FAT16BootSector& boot_sector, UINT64 partition_start_lba);
        UINT64 GetFATEntrySector(UINT32 cluster_number, const FAT16BootSector& boot_sector, UINT64 partition_start_lba);
        UINT32 GetFATEntryOffset(UINT32 cluster_number, const FAT16BootSector& boot_sector);
        bool IsValid(const FAT16BootSector& boot_sector);
        bool IsEndOfChain(UINT16 fat_entry_value);
        bool IsBadCluster(UINT16 fat_entry_value);
        bool IsFreeCluster(UINT16 fat_entry_value);
        Kernel::IO::BlockIoStatus GetNextCluster(const Kernel::IO::BlockDevice& device, UINT32 current_cluster, const FAT16BootSector& boot_sector, UINT64 partition_start_lba, UINT8* sector_scratch_pad, UINTN scratch_pad_size, UINT32* next_cluster);
    }
    namespace FAT32Helpers
    {
        UINT64 CalculateSectorAddress(UINT32 cluster_number, const FAT32BootSector& boot_sector, UINT64 partition_start_lba);
        UINT64 GetFATEntrySector(UINT32 cluster_number, const FAT32BootSector& boot_sector, UINT64 partition_start_lba);
        UINT32 GetFATEntryOffset(UINT32 cluster_number, const FAT32BootSector& boot_sector);
        bool IsValid(const FAT32BootSector& boot_sector);
        bool IsEndOfChain(UINT32 fat_entry_value);
        bool IsBadCluster(UINT32 fat_entry_value);
        bool IsFreeCluster(UINT32 fat_entry_value);
        Kernel::IO::BlockIoStatus GetNextCluster(const Kernel::IO::BlockDevice& device, UINT32 current_cluster, const FAT32BootSector& boot_sector, UINT64 partition_start_lba, UINT8* sector_scratch_pad, UINTN scratch_pad_size, UINT32* next_cluster);
    }
    namespace ExFATHelpers
    {
        UINT64 CalculateSectorAddress(UINT32 cluster_number, const ExFATBootSector& boot_sector, UINT64 partition_start_lba);
        UINT32 GetBytesPerSector(const ExFATBootSector& boot_sector);
        UINT32 GetSectorsPerCluster(const ExFATBootSector& boot_sector);
        UINT64 GetBytesPerCluster(const ExFATBootSector& boot_sector);
        UINT64 GetExFATEntrySector(UINT32 cluster_number, const ExFATBootSector& boot_sector, UINT64 partition_start_lba);
        UINT32 GetExFATEntryOffset(UINT32 cluster_number, const ExFATBootSector& boot_sector);
        bool IsClusterAllocated(UINT32 cluster_number, const UINT8* bitmap_buffer);
        bool IsValid(const ExFATBootSector& boot_sector);
        bool IsEndOfChain(UINT32 fat_entry_value);
        bool IsBadCluster(UINT32 fat_entry_value);
        bool IsFreeCluster(UINT32 fat_entry_value);
        Kernel::IO::BlockIoStatus GetNextCluster(const Kernel::IO::BlockDevice& device, UINT32 current_cluster, const ExFATBootSector& boot_sector, UINT64 partition_start_lba, bool is_contiguous, UINT8* sector_scratch_pad, UINTN scratch_pad_size, UINT32* next_cluster);
        // Bitwise flags for exFAT Stream Extension Entries
        enum ExFATStreamFlags : UINT8 {
        EXFAT_FLAG_ALLOCATION_POSSIBLE = 0x01,
        EXFAT_FLAG_NO_FAT_CHAIN = 0x02  // CRITICAL: File is 100% contiguous on disk
        };

        // A runtime composition class used by your kernel to aggregate a unified view of an exFAT file record
        struct AssembledExFATRecord
        {
            UINT16   attributes;
            UINT32   first_cluster;
            UINT64   file_length;
            UINT64   valid_data_length;
            bool     is_contiguous;
            bool     is_directory;
            UINT8    name_length;
            CHAR16   file_name[256]; // Decoded UTF-16 representation up to max exFAT limits

            void Clear()
            {
                attributes = 0;
                first_cluster = 0;
                file_length = 0;
                valid_data_length = 0;
                is_contiguous = false;
                is_directory = false;
                name_length = 0;
                for (int k = 0; k < 256; ++k) file_name[k] = 0;
            }
        };

        // Parses a contiguous block of exFAT entries into a unified, usable record
        // Returns true if a complete record was safely constructed
        bool AssembleEntrySet(const UINT8* entry_stream_buffer, UINT32 entries_available, AssembledExFATRecord& out_record, UINT32& out_entries_consumed);;
    }
    enum class FATType {
        Unknown,
        FAT12,
        FAT16,
        FAT32,
        ExFAT
    };

    struct FATFileReference
    {
        FATType Type = FATType::Unknown;
        FATDirectoryEntry FatEntry{};
        ExFATHelpers::AssembledExFATRecord ExFatEntry{};
    };

    struct FATDirectoryEntryInfo
    {
        CHAR16 Name[256]{};
        UINT64 FileSize = 0;
        UINT8 Attributes = 0;
    };

    FATType DetectFileSystem(const void* boot_sector_buffer);

    class FATVolume
    {
    private:
        const Kernel::IO::BlockDevice* m_device = nullptr;
        UINT64 m_partitionStartLba = 0;
        UINT64 m_partitionBlockCount = 0;
        FATType m_type = FATType::Unknown;
        FAT16BootSector m_fat16{};
        FAT32BootSector m_fat32{};
        ExFATBootSector m_exfat{};
        const UINT16* m_exfatUpcaseTable = nullptr;

        Kernel::IO::BlockIoStatus ReadFileData(UINT32 firstCluster, UINT64 fileSize, bool isContiguous, UINTN bufferSize, void* buffer, UINTN* bytesRead) const;
        Kernel::IO::BlockIoStatus ReadFileDataAt(UINT32 firstCluster, UINT64 fileSize, bool isContiguous, UINT64 offset, UINTN requested, void* buffer, UINTN* bytesRead) const;
        CHAR16 FoldExFATCase(CHAR16 character) const;
        Kernel::IO::BlockIoStatus ResolveFATFilePath(const CHAR16* path, FATFileReference* file) const;
        Kernel::IO::BlockIoStatus ResolveExFATFilePath(const CHAR16* path, FATFileReference* file) const;
        Kernel::IO::BlockIoStatus ReadRootFileInternal(const CHAR16* fileName, UINT64 offset, UINTN requested, void* buffer, UINTN* bytesRead, BOOLEAN requireComplete, FATFileReference* cachedFile) const;

    public:
        static Kernel::IO::BlockIoStatus Mount(const Kernel::IO::BlockDevice& device, UINT64 partitionStartLba, UINT64 partitionBlockCount, FATVolume* volume);
        static Kernel::IO::BlockIoStatus MountFirstRecognizedVolume(const Kernel::IO::BlockDevice& device, FATVolume* volume);
        Kernel::IO::BlockIoStatus InitializeExFATUpcaseTable(UINT16* table, UINTN entryCount);
        bool IsMounted() const { return m_device != nullptr && m_type != FATType::Unknown; }
        FATType GetType() const { return m_type; }
        UINT64 GetPartitionStartLba() const { return m_partitionStartLba; }
        UINT64 GetPartitionBlockCount() const { return m_partitionBlockCount; }
        Kernel::IO::BlockIoStatus LookupPath(const CHAR16* path, FATFileReference* file) const;
        Kernel::IO::BlockIoStatus ReadRootFile(const CHAR16* fileName, UINTN bufferSize, void* buffer, UINTN* bytesRead) const;
        Kernel::IO::BlockIoStatus ReadRootFileAt(const CHAR16* fileName, UINT64 offset, UINTN requested, void* buffer, UINTN* bytesRead, FATFileReference* cachedFile = nullptr) const;
        Kernel::IO::BlockIoStatus EnumerateDirectory(const CHAR16* path, FATDirectoryEntryInfo* entries,
            UINTN capacity, UINTN* count) const;
        Kernel::IO::BlockIoStatus ReadFile(const FATDirectoryEntry& entry, UINTN bufferSize, void* buffer, UINTN* bytesRead) const;
        Kernel::IO::BlockIoStatus ReadFileAt(const FATDirectoryEntry& entry, UINT64 offset, UINTN requested, void* buffer, UINTN* bytesRead) const;
        Kernel::IO::BlockIoStatus ReadFile(const ExFATHelpers::AssembledExFATRecord& entry, UINTN bufferSize, void* buffer, UINTN* bytesRead) const;
        Kernel::IO::BlockIoStatus ReadFileAt(const ExFATHelpers::AssembledExFATRecord& entry, UINT64 offset, UINTN requested, void* buffer, UINTN* bytesRead) const;
    };

    namespace DirectoryHelpers
    {
        // Generates the standard 8-bit checksum mandatory for verifying LFN allocation matches its SFN
        UINT8 CalculateSFNChecksum(const FATDirectoryEntry& entry);
        // Strips spaces out of 8.3 entry filenames and extensions, appending dot formatting where relevant
        void UnpackSFN(const FATDirectoryEntry& entry, char* outBuffer, UINTN maxLen);
        // Safely extracts up to 13 UTF-16 characters out of a standalone LFN slot entry
        void ExtractLFNChars(const FATLongNameEntry& lfnEntry, CHAR16* outBuffer13);
    }
};