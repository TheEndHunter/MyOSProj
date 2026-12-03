#pragma once

#include <System/IO/BlockDevice.h>

namespace Kernel::IO::Drivers
{
	class AtaPioDevice
	{
		friend class AtaPioController;

	private:
		UINT16 m_ioBase = 0;
		UINT16 m_controlBase = 0;
		UINT8 m_drive = 0;
		BOOLEAN m_supportsLba48 = false;
		BlockDevice m_blockDevice{};

		static const BlockDeviceOperations s_operations;
		static BlockIoStatus ReadOperation(void* context, UINT64 firstBlock, UINTN blockCount, void* buffer);
		static BlockIoStatus WriteOperation(void* context, UINT64 firstBlock, UINTN blockCount, const void* buffer);
		static BlockIoStatus FlushOperation(void* context);

		BOOLEAN Probe(UINT16 ioBase, UINT16 controlBase, UINT8 drive);
		BlockIoStatus Read(UINT64 firstBlock, UINTN blockCount, void* buffer);
		BlockIoStatus Write(UINT64 firstBlock, UINTN blockCount, const void* buffer);
		BlockIoStatus Flush();

	public:
		BOOLEAN IsPresent() const;
		BlockDevice* GetBlockDevice();
	};

	class AtaPioController
	{
	public:
		static constexpr UINTN MaxDevices = 4;

		static BlockIoStatus Initialize();
		static UINTN GetDeviceCount();
		static BlockDevice* GetDevice(UINTN index);
	};
}