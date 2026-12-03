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
        // On BufferTooSmall, entriesFound reports the required capacity and outBuffer is unchanged.
        static BlockIoStatus QueryMap(
            const BlockDevice& device,
            PartitionInfo* outBuffer,
            UINTN maxEntries,
            UINTN* entriesFound
        );
    };

    struct PartitionBlockDevice
    {
        BlockDevice Device{};
        const BlockDevice* Parent = nullptr;
        UINT64 FirstBlock = 0;
        UINT64 BlockCount = 0;

        PartitionBlockDevice() = default;
        PartitionBlockDevice(const PartitionBlockDevice&) = delete;
        PartitionBlockDevice& operator=(const PartitionBlockDevice&) = delete;

        // The result and parent device must outlive all use of Device.
        static BlockIoStatus Create(const BlockDevice& parent, const PartitionInfo& partition, PartitionBlockDevice* result);

    private:
        static BlockIoStatus Read(void* context, UINT64 firstBlock, UINTN blockCount, void* buffer);
        static BlockIoStatus Write(void* context, UINT64 firstBlock, UINTN blockCount, const void* buffer);
        static BlockIoStatus Flush(void* context);
    };
}