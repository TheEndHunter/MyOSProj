#pragma once
#include <TypeDefs.h>
#include <System/IO/BlockDevice.h>

namespace Kernel::IO::Partitions
{
    enum class PartitionScheme : UINT8
    {
        Unknown,
        MBR,
        GPT
    };

    struct PartitionInfo
    {
        PartitionScheme Scheme;
        UINT64 StartingLba;
        UINT64 SectorCount;
        UINT8 MbrType;             // Valid if Scheme == PartitionScheme::MBR (e.g., 0x0C for FAT32, 0xEE for GPT protective)
        UINT8 TypeGuid[16];        // Valid if Scheme == PartitionScheme::GPT
        UINT8 UniqueGuid[16];      // Valid if Scheme == PartitionScheme::GPT
        CHAR16 Name[36];           // Valid if Scheme == PartitionScheme::GPT (UTF-16LE human-readable name)
    };

    class PartitionParser
    {
    public:
        // Queries the partition map of a block device, automatically detecting MBR or GPT.
        static BlockIoStatus QueryMap(
            const BlockDevice& device,
            PartitionInfo* outBuffer,
            UINTN maxEntries,
            UINTN* entriesFound
        );
    };
}