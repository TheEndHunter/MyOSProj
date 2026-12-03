#include "AtaPio.h"

#if defined(_MSC_VER) && (defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64))
#include <intrin.h>
#endif

namespace Kernel::IO::Drivers
{
#if defined(_MSC_VER) && (defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64))
	namespace
	{
		AtaPioDevice s_devices[AtaPioController::MaxDevices];
		UINTN s_deviceCount = 0;

		constexpr UINT16 SectorSize = 512;
		constexpr UINT8 StatusError = 0x01;
		constexpr UINT8 StatusDeviceFault = 0x20;
		constexpr UINT8 StatusDataRequest = 0x08;
		constexpr UINT8 StatusBusy = 0x80;
		constexpr UINT32 PollLimit = 1000000;

		void Delay400ns(UINT16 controlBase)
		{
			(void)__inbyte(controlBase);
			(void)__inbyte(controlBase);
			(void)__inbyte(controlBase);
			(void)__inbyte(controlBase);
		}

		BOOLEAN WaitNotBusy(UINT16 ioBase)
		{
			for (UINT32 i = 0; i < PollLimit; ++i)
			{
				const UINT8 status = __inbyte(ioBase + 7);
				if (status == 0 || status == 0xFF)
					return FALSE;
				if ((status & StatusBusy) == 0)
					return TRUE;
			}
			return FALSE;
		}

		BlockIoStatus WaitForData(UINT16 ioBase)
		{
			for (UINT32 i = 0; i < PollLimit; ++i)
			{
				const UINT8 status = __inbyte(ioBase + 7);
				if (status == 0 || status == 0xFF)
					return BlockIoStatus::IoError;
				if ((status & StatusBusy) != 0)
					continue;
				if ((status & (StatusError | StatusDeviceFault)) != 0)
					return BlockIoStatus::IoError;
				if ((status & StatusDataRequest) != 0)
					return BlockIoStatus::Success;
			}
			return BlockIoStatus::IoError;
		}

		void ReadSectorData(UINT16 ioBase, UINT8* destination)
		{
			for (UINTN i = 0; i < SectorSize / sizeof(UINT16); ++i)
			{
				const UINT16 word = __inword(ioBase);
				destination[i * 2] = static_cast<UINT8>(word & 0xFF);
				destination[i * 2 + 1] = static_cast<UINT8>(word >> 8);
			}
		}

		void WriteSectorData(UINT16 ioBase, const UINT8* source)
		{
			for (UINTN i = 0; i < SectorSize / sizeof(UINT16); ++i)
			{
				const UINT16 word = static_cast<UINT16>(source[i * 2]) |
					(static_cast<UINT16>(source[i * 2 + 1]) << 8);
				__outword(ioBase, word);
			}
		}
	}

	const BlockDeviceOperations AtaPioDevice::s_operations =
	{
		&AtaPioDevice::ReadOperation,
		&AtaPioDevice::WriteOperation,
		&AtaPioDevice::FlushOperation
	};

	BOOLEAN AtaPioDevice::Probe(UINT16 ioBase, UINT16 controlBase, UINT8 drive)
	{
		m_ioBase = ioBase;
		m_controlBase = controlBase;
		m_drive = drive;
		m_supportsLba48 = FALSE;

		__outbyte(controlBase, 0x02);
		__outbyte(ioBase + 6, static_cast<UINT8>(0xA0 | (drive << 4)));
		Delay400ns(controlBase);
		__outbyte(ioBase + 2, 0);
		__outbyte(ioBase + 3, 0);
		__outbyte(ioBase + 4, 0);
		__outbyte(ioBase + 5, 0);
		__outbyte(ioBase + 7, 0xEC);

		UINT8 status = __inbyte(ioBase + 7);
		if (status == 0 || status == 0xFF || !WaitNotBusy(ioBase))
			return FALSE;

		if (__inbyte(ioBase + 4) != 0 || __inbyte(ioBase + 5) != 0)
			return FALSE;

		if (WaitForData(ioBase) != BlockIoStatus::Success)
			return FALSE;

		UINT16 identify[256]{};
		for (UINTN i = 0; i < 256; ++i)
			identify[i] = __inword(ioBase);

		const UINT64 lba28Sectors = static_cast<UINT64>(identify[60]) |
			(static_cast<UINT64>(identify[61]) << 16);
		const BOOLEAN lbaSupported = (identify[49] & (1U << 9)) != 0;
		if (!lbaSupported || lba28Sectors == 0)
			return FALSE;

		const BOOLEAN lba48Supported = (identify[83] & 0xC000) == 0x4000 && (identify[83] & (1U << 10)) != 0;
		const UINT64 lba48Sectors = static_cast<UINT64>(identify[100]) |
			(static_cast<UINT64>(identify[101]) << 16) |
			(static_cast<UINT64>(identify[102]) << 32) |
			(static_cast<UINT64>(identify[103]) << 48);
		m_supportsLba48 = lba48Supported && lba48Sectors != 0;

		m_blockDevice.Context = this;
		m_blockDevice.Operations = &s_operations;
		m_blockDevice.BlockCount = m_supportsLba48 ? lba48Sectors : lba28Sectors;
		m_blockDevice.BlockSize = SectorSize;
		m_blockDevice.IsReadOnly = FALSE;
		return TRUE;
	}

	BlockIoStatus AtaPioDevice::Read(UINT64 firstBlock, UINTN blockCount, void* buffer)
	{
		if (buffer == nullptr || blockCount == 0)
			return BlockIoStatus::InvalidParameters;

		UINT8* output = static_cast<UINT8*>(buffer);
		UINT64 currentBlock = firstBlock;
		UINTN remaining = blockCount;
		while (remaining != 0)
		{
			UINT16 chunk = static_cast<UINT16>(remaining > 255 ? 255 : remaining);
			if (!m_supportsLba48)
			{
				if (currentBlock > 0x0FFFFFFF)
					return BlockIoStatus::OutOfRange;
				const UINT64 blocksUntilLba28Limit = 0x10000000ULL - currentBlock;
				if (chunk > blocksUntilLba28Limit)
					chunk = static_cast<UINT16>(blocksUntilLba28Limit);
			}
			else if (currentBlock > 0xFFFFFFFFFFFFULL)
			{
				return BlockIoStatus::OutOfRange;
			}
			if (!WaitNotBusy(m_ioBase))
				return BlockIoStatus::IoError;

			if (m_supportsLba48)
			{
				__outbyte(m_ioBase + 6, static_cast<UINT8>(0x40 | (m_drive << 4)));
				Delay400ns(m_controlBase);
				__outbyte(m_ioBase + 2, 0);
				__outbyte(m_ioBase + 3, static_cast<UINT8>(currentBlock >> 24));
				__outbyte(m_ioBase + 4, static_cast<UINT8>(currentBlock >> 32));
				__outbyte(m_ioBase + 5, static_cast<UINT8>(currentBlock >> 40));
				__outbyte(m_ioBase + 2, static_cast<UINT8>(chunk));
				__outbyte(m_ioBase + 3, static_cast<UINT8>(currentBlock));
				__outbyte(m_ioBase + 4, static_cast<UINT8>(currentBlock >> 8));
				__outbyte(m_ioBase + 5, static_cast<UINT8>(currentBlock >> 16));
				__outbyte(m_ioBase + 7, 0x24);
			}
			else
			{
				if (currentBlock > 0x0FFFFFFF || chunk > 255)
					return BlockIoStatus::OutOfRange;
				__outbyte(m_ioBase + 6, static_cast<UINT8>(0xE0 | (m_drive << 4) | ((currentBlock >> 24) & 0x0F)));
				Delay400ns(m_controlBase);
				__outbyte(m_ioBase + 2, static_cast<UINT8>(chunk));
				__outbyte(m_ioBase + 3, static_cast<UINT8>(currentBlock));
				__outbyte(m_ioBase + 4, static_cast<UINT8>(currentBlock >> 8));
				__outbyte(m_ioBase + 5, static_cast<UINT8>(currentBlock >> 16));
				__outbyte(m_ioBase + 7, 0x20);
			}

			for (UINT16 sector = 0; sector < chunk; ++sector)
			{
				const BlockIoStatus waitStatus = WaitForData(m_ioBase);
				if (waitStatus != BlockIoStatus::Success)
					return waitStatus;
				ReadSectorData(m_ioBase, output);
				output += SectorSize;
				++currentBlock;
				--remaining;
			}
		}
		return BlockIoStatus::Success;
	}

	BlockIoStatus AtaPioDevice::Write(UINT64 firstBlock, UINTN blockCount, const void* buffer)
	{
		if (buffer == nullptr || blockCount == 0)
			return BlockIoStatus::InvalidParameters;

		const UINT8* input = static_cast<const UINT8*>(buffer);
		UINT64 currentBlock = firstBlock;
		UINTN remaining = blockCount;

		while (remaining != 0)
		{
			UINT16 chunk = static_cast<UINT16>(remaining > 255 ? 255 : remaining);
			if (!m_supportsLba48)
			{
				if (currentBlock > 0x0FFFFFFF)
					return BlockIoStatus::OutOfRange;
				const UINT64 blocksUntilLba28Limit = 0x10000000ULL - currentBlock;
				if (chunk > blocksUntilLba28Limit)
					chunk = static_cast<UINT16>(blocksUntilLba28Limit);
			}
			else if (currentBlock > 0xFFFFFFFFFFFFULL)
			{
				return BlockIoStatus::OutOfRange;
			}

			if (!WaitNotBusy(m_ioBase))
				return BlockIoStatus::IoError;

			if (m_supportsLba48)
			{
				__outbyte(m_ioBase + 6, static_cast<UINT8>(0x40 | (m_drive << 4)));
				Delay400ns(m_controlBase);
				__outbyte(m_ioBase + 2, 0);
				__outbyte(m_ioBase + 3, static_cast<UINT8>(currentBlock >> 24));
				__outbyte(m_ioBase + 4, static_cast<UINT8>(currentBlock >> 32));
				__outbyte(m_ioBase + 5, static_cast<UINT8>(currentBlock >> 40));
				__outbyte(m_ioBase + 2, static_cast<UINT8>(chunk));
				__outbyte(m_ioBase + 3, static_cast<UINT8>(currentBlock));
				__outbyte(m_ioBase + 4, static_cast<UINT8>(currentBlock >> 8));
				__outbyte(m_ioBase + 5, static_cast<UINT8>(currentBlock >> 16));
				__outbyte(m_ioBase + 7, 0x34); // WRITE SECTORS EXT
			}
			else
			{
				__outbyte(m_ioBase + 6, static_cast<UINT8>(0xE0 | (m_drive << 4) | ((currentBlock >> 24) & 0x0F)));
				Delay400ns(m_controlBase);
				__outbyte(m_ioBase + 2, static_cast<UINT8>(chunk));
				__outbyte(m_ioBase + 3, static_cast<UINT8>(currentBlock));
				__outbyte(m_ioBase + 4, static_cast<UINT8>(currentBlock >> 8));
				__outbyte(m_ioBase + 5, static_cast<UINT8>(currentBlock >> 16));
				__outbyte(m_ioBase + 7, 0x30); // WRITE SECTORS
			}

			for (UINT16 sector = 0; sector < chunk; ++sector)
			{
				const BlockIoStatus waitStatus = WaitForData(m_ioBase);
				if (waitStatus != BlockIoStatus::Success)
					return waitStatus;
				WriteSectorData(m_ioBase, input);
				input += SectorSize;
				++currentBlock;
				--remaining;
			}
		}

		return Flush();
	}

	BlockIoStatus AtaPioDevice::Flush()
	{
		if (!WaitNotBusy(m_ioBase))
			return BlockIoStatus::IoError;

		__outbyte(m_ioBase + 6, static_cast<UINT8>(0xE0 | (m_drive << 4)));
		Delay400ns(m_controlBase);
		__outbyte(m_ioBase + 7, m_supportsLba48 ? 0xEA : 0xE7); // FLUSH CACHE EXT / FLUSH CACHE

		if (!WaitNotBusy(m_ioBase))
			return BlockIoStatus::IoError;

		const UINT8 status = __inbyte(m_ioBase + 7);
		if ((status & (StatusError | StatusDeviceFault)) != 0)
			return BlockIoStatus::IoError;

		return BlockIoStatus::Success;
	}

	BlockIoStatus AtaPioDevice::ReadOperation(void* context, UINT64 firstBlock, UINTN blockCount, void* buffer)
	{
		if (context == nullptr)
			return BlockIoStatus::NotReady;
		return static_cast<AtaPioDevice*>(context)->Read(firstBlock, blockCount, buffer);
	}

	BlockIoStatus AtaPioDevice::WriteOperation(void* context, UINT64 firstBlock, UINTN blockCount, const void* buffer)
	{
		if (context == nullptr)
			return BlockIoStatus::NotReady;
		return static_cast<AtaPioDevice*>(context)->Write(firstBlock, blockCount, buffer);
	}

	BlockIoStatus AtaPioDevice::FlushOperation(void* context)
	{
		if (context == nullptr)
			return BlockIoStatus::NotReady;
		return static_cast<AtaPioDevice*>(context)->Flush();
	}

	BOOLEAN AtaPioDevice::IsPresent() const
	{
		return m_blockDevice.Operations != nullptr;
	}

	BlockDevice* AtaPioDevice::GetBlockDevice()
	{
		return IsPresent() ? &m_blockDevice : nullptr;
	}

	BlockIoStatus AtaPioController::Initialize()
	{
		static constexpr UINT16 ioBases[2] = { 0x1F0, 0x170 };
		static constexpr UINT16 controlBases[2] = { 0x3F6, 0x376 };
		s_deviceCount = 0;
		for (UINTN channel = 0; channel < 2; ++channel)
		{
			for (UINT8 drive = 0; drive < 2; ++drive)
			{
				if (s_devices[s_deviceCount].Probe(ioBases[channel], controlBases[channel], drive))
					++s_deviceCount;
			}
		}
		return BlockIoStatus::Success;
	}

	UINTN AtaPioController::GetDeviceCount()
	{
		return s_deviceCount;
	}

	BlockDevice* AtaPioController::GetDevice(UINTN index)
	{
		if (index >= s_deviceCount)
			return nullptr;
		return s_devices[index].GetBlockDevice();
	}
#else
	const BlockDeviceOperations AtaPioDevice::s_operations =
	{
		&AtaPioDevice::ReadOperation,
		&AtaPioDevice::WriteOperation,
		&AtaPioDevice::FlushOperation
	};

	BOOLEAN AtaPioDevice::Probe(UINT16, UINT16, UINT8)
	{
		return FALSE;
	}

	BlockIoStatus AtaPioDevice::Read(UINT64, UINTN, void*)
	{
		return BlockIoStatus::Unsupported;
	}

	BlockIoStatus AtaPioDevice::Write(UINT64, UINTN, const void*)
	{
		return BlockIoStatus::Unsupported;
	}

	BlockIoStatus AtaPioDevice::Flush()
	{
		return BlockIoStatus::Unsupported;
	}

	BlockIoStatus AtaPioDevice::ReadOperation(void*, UINT64, UINTN, void*)
	{
		return BlockIoStatus::Unsupported;
	}

	BlockIoStatus AtaPioDevice::WriteOperation(void*, UINT64, UINTN, const void*)
	{
		return BlockIoStatus::Unsupported;
	}

	BlockIoStatus AtaPioDevice::FlushOperation(void*)
	{
		return BlockIoStatus::Unsupported;
	}

	BOOLEAN AtaPioDevice::IsPresent() const
	{
		return FALSE;
	}

	BlockDevice* AtaPioDevice::GetBlockDevice()
	{
		return nullptr;
	}

	BlockIoStatus AtaPioController::Initialize()
	{
		return BlockIoStatus::Unsupported;
	}

	UINTN AtaPioController::GetDeviceCount()
	{
		return 0;
	}

	BlockDevice* AtaPioController::GetDevice(UINTN)
	{
		return nullptr;
	}
#endif
}