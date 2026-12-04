#include "BlockCacheDevice.h"

namespace Kernel::IO
{
	BlockIoStatus BlockCacheDevice::Initialize(const BlockDevice& parent, void* cacheMemory, UINTN cacheMemorySize)
	{
		if (m_parent != nullptr || parent.Operations == nullptr || parent.Operations->Read == nullptr ||
			parent.BlockSize == 0 || parent.BlockSize > 4096 || cacheMemory == nullptr ||
			cacheMemorySize < parent.BlockSize)
			return BlockIoStatus::InvalidParameters;

		const UINTN capacity = cacheMemorySize / parent.BlockSize;
		if (capacity == 0)
			return BlockIoStatus::InvalidParameters;

		static const BlockDeviceOperations operations = { Read, Write, Flush };
		m_parent = &parent;
		m_cacheMemory = static_cast<UINT8*>(cacheMemory);
		m_capacity = capacity < MaximumCachedBlocks ? capacity : MaximumCachedBlocks;
		m_device.Context = this;
		m_device.Operations = &operations;
		m_device.BlockCount = parent.BlockCount;
		m_device.BlockSize = parent.BlockSize;
		m_device.IsReadOnly = parent.IsReadOnly || parent.Operations->Write == nullptr;
		return BlockIoStatus::Success;
	}

	BlockIoStatus BlockCacheDevice::Read(void* context, UINT64 firstBlock, UINTN blockCount, void* buffer)
	{
		auto* cache = static_cast<BlockCacheDevice*>(context);
		if (cache == nullptr || cache->m_parent == nullptr || cache->m_capacity == 0)
			return BlockIoStatus::NotReady;
		if (buffer == nullptr || blockCount == 0)
			return BlockIoStatus::InvalidParameters;
		if (firstBlock >= cache->m_device.BlockCount || blockCount > cache->m_device.BlockCount - firstBlock ||
			blockCount > MAX_UINTN / cache->m_device.BlockSize)
			return BlockIoStatus::OutOfRange;

		Kernel::System::Synchronization::ScopedLock lock(cache->m_lock);
		if (blockCount > cache->m_capacity)
			return cache->m_parent->ReadBlocks(firstBlock, blockCount, buffer);

		auto* output = static_cast<UINT8*>(buffer);
		for (UINTN blockIndex = 0; blockIndex < blockCount; ++blockIndex)
		{
			const UINT64 blockNumber = firstBlock + blockIndex;
			UINTN cacheIndex = cache->m_capacity;
			for (UINTN index = 0; index < cache->m_capacity; ++index)
				if (cache->m_entries[index].IsValid && cache->m_entries[index].BlockNumber == blockNumber)
				{
					cacheIndex = index;
					break;
				}

			if (cacheIndex == cache->m_capacity)
			{
				for (UINTN index = 0; index < cache->m_capacity; ++index)
					if (!cache->m_entries[index].IsValid)
					{
						cacheIndex = index;
						break;
					}
				if (cacheIndex == cache->m_capacity)
				{
					cacheIndex = cache->m_nextReplacement;
					cache->m_nextReplacement = (cache->m_nextReplacement + 1) % cache->m_capacity;
				}

				UINT8* cacheBlock = cache->m_cacheMemory + cacheIndex * cache->m_device.BlockSize;
				const BlockIoStatus status = cache->m_parent->ReadBlocks(blockNumber, 1, cacheBlock);
				if (status != BlockIoStatus::Success)
				{
					cache->m_entries[cacheIndex].IsValid = FALSE;
					return status;
				}
				cache->m_entries[cacheIndex].BlockNumber = blockNumber;
				cache->m_entries[cacheIndex].IsValid = TRUE;
			}

			const UINT8* cacheBlock = cache->m_cacheMemory + cacheIndex * cache->m_device.BlockSize;
			UINT8* destination = output + blockIndex * cache->m_device.BlockSize;
			for (UINTN byteIndex = 0; byteIndex < cache->m_device.BlockSize; ++byteIndex)
				destination[byteIndex] = cacheBlock[byteIndex];
		}
		return BlockIoStatus::Success;
	}

	BlockIoStatus BlockCacheDevice::Write(void* context, UINT64 firstBlock, UINTN blockCount, const void* buffer)
	{
		auto* cache = static_cast<BlockCacheDevice*>(context);
		if (cache == nullptr || cache->m_parent == nullptr)
			return BlockIoStatus::NotReady;
		if (buffer == nullptr || blockCount == 0)
			return BlockIoStatus::InvalidParameters;
		if (firstBlock >= cache->m_device.BlockCount || blockCount > cache->m_device.BlockCount - firstBlock ||
			blockCount > MAX_UINTN / cache->m_device.BlockSize)
			return BlockIoStatus::OutOfRange;

		Kernel::System::Synchronization::ScopedLock lock(cache->m_lock);
		for (UINTN index = 0; index < cache->m_capacity; ++index)
		{
			const UINT64 cachedBlock = cache->m_entries[index].BlockNumber;
			if (cache->m_entries[index].IsValid && cachedBlock >= firstBlock && cachedBlock - firstBlock < blockCount)
				cache->m_entries[index].IsValid = FALSE;
		}
		return cache->m_parent->WriteBlocks(firstBlock, blockCount, buffer);
	}

	BlockIoStatus BlockCacheDevice::Flush(void* context)
	{
		auto* cache = static_cast<BlockCacheDevice*>(context);
		if (cache == nullptr || cache->m_parent == nullptr)
			return BlockIoStatus::NotReady;
		Kernel::System::Synchronization::ScopedLock lock(cache->m_lock);
		return cache->m_parent->Flush();
	}
}
