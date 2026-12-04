#pragma once

#include <System/IO/BlockDevice.h>
#include <System/Synchronization/SpinLock.h>

namespace Kernel::IO
{
	class BlockCacheDevice
	{
	public:
		static constexpr UINTN MaximumCachedBlocks = 8;

		BlockCacheDevice() = default;
		BlockCacheDevice(const BlockCacheDevice&) = delete;
		BlockCacheDevice& operator=(const BlockCacheDevice&) = delete;

		BlockIoStatus Initialize(const BlockDevice& parent, void* cacheMemory, UINTN cacheMemorySize);
		BlockDevice* GetDevice() { return m_parent == nullptr ? nullptr : &m_device; }

	private:
		struct CacheEntry
		{
			UINT64 BlockNumber = 0;
			BOOLEAN IsValid = FALSE;
		};

		BlockDevice m_device{};
		const BlockDevice* m_parent = nullptr;
		UINT8* m_cacheMemory = nullptr;
		UINTN m_capacity = 0;
		UINTN m_nextReplacement = 0;
		CacheEntry m_entries[MaximumCachedBlocks]{};
		Kernel::System::Synchronization::SpinLock m_lock{};

		static BlockIoStatus Read(void* context, UINT64 firstBlock, UINTN blockCount, void* buffer);
		static BlockIoStatus Write(void* context, UINT64 firstBlock, UINTN blockCount, const void* buffer);
		static BlockIoStatus Flush(void* context);
	};
}
