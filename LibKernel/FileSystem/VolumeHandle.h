#pragma once
#include <TypeDefs.h>
#include <System/IO/BlockDevice.h>
#include <FileSystem/VolumeInfo.h>

namespace Common::System::IO::FileSystems::FAT
{
	class FATVolume;
}

namespace Common::FileSystem
{
    struct VolumeHandle
    {
        Kernel::IO::BlockDevice* Device = nullptr;
        UINT64 FirstBlock = 0;
        UINT64 BlockCount = 0;
        VolumeInfo Info{};

        static VolumeHandle Create(Kernel::IO::BlockDevice* device, UINT64 firstBlock, UINT64 blockCount);
        Kernel::IO::BlockIoStatus Mount(Common::System::IO::FileSystems::FAT::FATVolume* volume) const;

        BOOLEAN IsValid() const
        {
            return Device != nullptr && Device->Operations != nullptr && Device->BlockSize != 0
                && FirstBlock <= Device->BlockCount && BlockCount <= Device->BlockCount - FirstBlock;
        }

        Kernel::IO::BlockIoStatus ReadBlocks(UINT64 firstBlock, UINTN blockCount, void* buffer) const
        {
            if (!IsValid())
                return Kernel::IO::BlockIoStatus::NotReady;
            if (blockCount == 0 || buffer == nullptr)
                return Kernel::IO::BlockIoStatus::InvalidParameters;
            if (firstBlock >= BlockCount || blockCount > BlockCount - firstBlock)
                return Kernel::IO::BlockIoStatus::OutOfRange;
            return Device->ReadBlocks(FirstBlock + firstBlock, blockCount, buffer);
        }

        Kernel::IO::BlockIoStatus WriteBlocks(UINT64 firstBlock, UINTN blockCount, const void* buffer) const
        {
            if (!IsValid())
                return Kernel::IO::BlockIoStatus::NotReady;
            if (Info.ReadOnly)
                return Kernel::IO::BlockIoStatus::ReadOnly;
            if (blockCount == 0 || buffer == nullptr)
                return Kernel::IO::BlockIoStatus::InvalidParameters;
            if (firstBlock >= BlockCount || blockCount > BlockCount - firstBlock)
                return Kernel::IO::BlockIoStatus::OutOfRange;
            return Device->WriteBlocks(FirstBlock + firstBlock, blockCount, buffer);
        }

        Kernel::IO::BlockIoStatus Flush() const
        {
            return IsValid() ? Device->Flush() : Kernel::IO::BlockIoStatus::NotReady;
        }
    };
}
