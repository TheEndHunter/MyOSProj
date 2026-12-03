#include <System/IO/Partitions/Partitioning.h>
#include <System/IO/Partitions/MBR.h>
#include <System/IO/Partitions/GPT.h>

namespace Kernel::IO::Partitions
{
    BlockIoStatus PartitionParser::QueryMap(
        const BlockDevice& device,
        PartitionInfo* outBuffer,
        UINTN maxEntries,
        UINTN* entriesFound)
    {
        if (entriesFound == nullptr || outBuffer == nullptr || maxEntries == 0 || device.BlockSize < 512 || device.BlockSize > 4096)
            return BlockIoStatus::InvalidParameters;

        *entriesFound = 0;

        // Allocate a temporary sector buffer dynamically or statically (max block size is 4096 bytes)
        UINT8 sectorBuffer[4096];
        if (device.BlockSize > sizeof(sectorBuffer))
            return BlockIoStatus::InvalidParameters;

        // 1. Read Sector 0 (MBR / Protective MBR)
        BlockIoStatus status = device.ReadBlocks(0, 1, sectorBuffer);
        if (status != BlockIoStatus::Success)
            return status;

        const auto* mbr = reinterpret_cast<const MBRData*>(sectorBuffer);
        if (mbr->Signature != 0xAA55)
            return BlockIoStatus::Unsupported;

        BOOLEAN hasProtectivePartition = FALSE;
        for (const auto& partition : mbr->Partitions)
        {
            if (partition.PartitionType == 0xEE)
            {
                hasProtectivePartition = TRUE;
                break;
            }
        }

        // 2. If GPT Protective MBR is present, parse the GPT Partition Table
        if (hasProtectivePartition && device.BlockCount > 1)
        {
            status = device.ReadBlocks(1, 1, sectorBuffer);
            if (status != BlockIoStatus::Success)
                return status;

            const auto* gpt = reinterpret_cast<const GPTHeader*>(sectorBuffer);
            constexpr UINT64 GptSignature = 0x5452415020494645; // "EFI PART"[cite: 9]

            if (gpt->signature == GptSignature && gpt->header_size >= sizeof(GPTHeader) &&
                gpt->header_size <= device.BlockSize && gpt->partition_entry_lba < device.BlockCount)
            {
                const UINT64 entriesPerSector = device.BlockSize / sizeof(GPTPartitionEntry);
                UINTN found = 0;

                for (UINT32 firstEntry = 0; firstEntry < gpt->num_partition_entries && found < maxEntries;)
                {
                    const UINT64 tableSector = gpt->partition_entry_lba + firstEntry / entriesPerSector;
                    if (tableSector >= device.BlockCount)
                        break;

                    status = device.ReadBlocks(tableSector, 1, sectorBuffer);
                    if (status != BlockIoStatus::Success)
                        return status;

                    const UINT32 entriesThisSector = static_cast<UINT32>(
                        ((gpt->num_partition_entries - firstEntry) < entriesPerSector)
                        ? (gpt->num_partition_entries - firstEntry)
                        : entriesPerSector);

                    for (UINT32 localIndex = 0; localIndex < entriesThisSector && found < maxEntries; ++localIndex)
                    {
                        const auto* entry = reinterpret_cast<const GPTPartitionEntry*>(sectorBuffer + localIndex * sizeof(GPTPartitionEntry));

                        // Check if entry is unused (Null GUID)
                        BOOLEAN isUnused = TRUE;
                        for (int i = 0; i < 16; ++i)
                        {
                            if (entry->partition_type_guid[i] != 0)
                            {
                                isUnused = FALSE;
                                break;
                            }
                        }

                        if (isUnused || entry->start_lba == 0 || entry->end_lba < entry->start_lba || entry->end_lba >= device.BlockCount)
                            continue;

                        PartitionInfo& info = outBuffer[found++];
                        info.Scheme = PartitionScheme::GPT;
                        info.StartingLba = entry->start_lba;
                        info.SectorCount = entry->end_lba - entry->start_lba + 1;
                        info.MbrType = 0;

                        for (int i = 0; i < 16; ++i)
                        {
                            info.TypeGuid[i] = entry->partition_type_guid[i];
                            info.UniqueGuid[i] = entry->unique_partition_guid[i];
                        }

                        for (int i = 0; i < 36; ++i)
                        {
                            info.Name[i] = entry->partition_name[i];
                        }
                    }
                    firstEntry += entriesThisSector;
                }

                *entriesFound = found;
                return BlockIoStatus::Success;
            }
        }

        // 3. Otherwise, parse standard MBR partitions
        UINTN found = 0;
        for (const auto& partition : mbr->Partitions)
        {
            if (partition.PartitionType == 0 || partition.SizeInLBA == 0 || found >= maxEntries)
                continue;

            PartitionInfo& info = outBuffer[found++];
            info.Scheme = PartitionScheme::MBR;
            info.StartingLba = partition.StartingLBA;
            info.SectorCount = partition.SizeInLBA;
            info.MbrType = partition.PartitionType;

            for (int i = 0; i < 16; ++i)
            {
                info.TypeGuid[i] = 0;
                info.UniqueGuid[i] = 0;
            }
            info.Name[0] = 0;
        }

        *entriesFound = found;
        return BlockIoStatus::Success;
    }
}