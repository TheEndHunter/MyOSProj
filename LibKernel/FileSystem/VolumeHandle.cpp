#include "VolumeHandle.h"
#include <System/IO/FileSystems/FAT.h>

namespace Kernel::FileSystem
{
	VolumeHandle VolumeHandle::Create(Kernel::IO::BlockDevice* device, UINT64 firstBlock, UINT64 blockCount)
	{
		VolumeHandle volume{};
		volume.Device = device;
		volume.FirstBlock = firstBlock;
		volume.BlockCount = blockCount;
		if (device != nullptr)
		{
			volume.Info.Size = sizeof(VolumeInfo);
			volume.Info.ReadOnly = device->IsReadOnly;
			volume.Info.BlockSize = device->BlockSize;
			if (device->BlockSize != 0 && blockCount <= MAX_UINT64 / device->BlockSize)
				volume.Info.VolumeSize = blockCount * device->BlockSize;
		}
		return volume;
	}

	Kernel::IO::BlockIoStatus VolumeHandle::Mount(Kernel::System::IO::FileSystems::FAT::FATVolume* volume) const
	{
		if (!IsValid() || volume == nullptr)
			return Kernel::IO::BlockIoStatus::InvalidParameters;
		return Kernel::System::IO::FileSystems::FAT::FATVolume::Mount(*Device, FirstBlock, BlockCount, volume);
	}
}