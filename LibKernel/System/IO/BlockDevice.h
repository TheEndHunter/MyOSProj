#pragma once

#include <TypeDefs.h>

namespace Kernel::IO
{
	enum class BlockIoStatus : UINT8
	{
		Success,
		InvalidParameters,
		NotReady,
		OutOfRange,
		ReadOnly,
		Unsupported,
		IoError,
		NotFound,
		BufferTooSmall
	};

	struct BlockDeviceOperations
	{
		BlockIoStatus (*Read)(void* context, UINT64 firstBlock, UINTN blockCount, void* buffer);
		BlockIoStatus (*Write)(void* context, UINT64 firstBlock, UINTN blockCount, const void* buffer);
		BlockIoStatus (*Flush)(void* context);
	};

	struct BlockDevice
	{
		void* Context = nullptr;
		const BlockDeviceOperations* Operations = nullptr;
		UINT64 BlockCount = 0;
		UINT32 BlockSize = 0;
		BOOLEAN IsReadOnly = true;

		BlockIoStatus ReadBlocks(UINT64 firstBlock, UINTN blockCount, void* buffer) const
		{
			if (Operations == nullptr || Operations->Read == nullptr || BlockSize == 0)
				return BlockIoStatus::NotReady;
			if (blockCount == 0 || buffer == nullptr)
				return BlockIoStatus::InvalidParameters;
			if (firstBlock >= BlockCount || blockCount > BlockCount - firstBlock)
				return BlockIoStatus::OutOfRange;
			return Operations->Read(Context, firstBlock, blockCount, buffer);
		}

		BlockIoStatus WriteBlocks(UINT64 firstBlock, UINTN blockCount, const void* buffer) const
		{
			if (IsReadOnly)
				return BlockIoStatus::ReadOnly;
			if (Operations == nullptr || Operations->Write == nullptr || BlockSize == 0)
				return BlockIoStatus::NotReady;
			if (blockCount == 0 || buffer == nullptr)
				return BlockIoStatus::InvalidParameters;
			if (firstBlock >= BlockCount || blockCount > BlockCount - firstBlock)
				return BlockIoStatus::OutOfRange;
			return Operations->Write(Context, firstBlock, blockCount, buffer);
		}

		BlockIoStatus Flush() const
		{
			if (Operations == nullptr || Operations->Flush == nullptr)
				return BlockIoStatus::Unsupported;
			return Operations->Flush(Context);
		}
	};
}