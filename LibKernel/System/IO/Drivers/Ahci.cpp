#include <System/IO/Drivers/Ahci.h>
#include <System/IO/PciEcam.h>
#include <System/Memory/PageAllocator.h>
#include <System/Interrupts/InterruptArchitecture.h>
#include <System/Interrupts/InterruptDispatcher.h>

namespace
{
	using Kernel::IO::BlockDevice;
	using Kernel::IO::BlockIoStatus;
	using Kernel::IO::Drivers::AhciController;
	using Kernel::IO::Pci::PciDeviceIdentity;
	using Kernel::IO::Pci::PciEcam;
	using Kernel::IO::Pci::PciEcamRegion;

	constexpr UINTN MaximumControllers = 8;
	constexpr UINTN MaximumDevices = 128;
	constexpr UINTN MaximumDmaPages = 64;
	constexpr UINTN MaximumSectorsPerCommand = 64;
	constexpr UINT32 HbaGlobalInterruptStatus = 0x08;
	constexpr UINT32 HbaPortsImplemented = 0x0C;
	constexpr UINT32 HbaPortBase = 0x100;
	constexpr UINT32 HbaPortStride = 0x80;
	constexpr UINT32 PortInterruptStatus = 0x10;
	constexpr UINT32 PortInterruptEnable = 0x14;
	constexpr UINT32 PortCommandIssue = 0x38;
	constexpr UINT32 PortCommand = 0x18;
	constexpr UINT32 PortTaskFileData = 0x20;
	constexpr UINT32 PortSignature = 0x24;
	constexpr UINT32 PortSataStatus = 0x28;
	constexpr UINT32 HbaGlobalHostControl = 0x04;
	constexpr UINT32 HbaCapabilities = 0x00;
	constexpr UINT32 PortInterruptTaskFileError = 1U << 30;
	constexpr UINT32 PortTaskFileError = 1U;
	constexpr UINT32 PortTaskFileBusy = 1U << 7;
	constexpr UINT32 PortTaskFileDataRequest = 1U << 3;
	constexpr UINT32 PortCommandStart = 1U;
	constexpr UINT32 PortCommandFisReceiveEnable = 1U << 4;
	constexpr UINT32 PortCommandFisReceiveRunning = 1U << 14;
	constexpr UINT32 PortCommandListRunning = 1U << 15;
	constexpr UINT32 HbaControlInterruptEnable = 1U << 1;
	constexpr UINT32 HbaControlAhciEnable = 1U << 31;
	constexpr UINT32 HbaCapability64Bit = 1U << 31;
	constexpr UINT8 FisRegisterHostToDevice = 0x27;
	constexpr UINT8 AtaIdentify = 0xEC;
	constexpr UINT8 AtaReadDmaExt = 0x25;
	constexpr UINT8 AtaWriteDmaExt = 0x35;
	constexpr UINT8 AtaFlushCacheExt = 0xEA;
	constexpr UINT64 WaitLimit = 0x2000000;

	struct CommandHeader
	{
		UINT16 Flags;
		UINT16 PrdtLength;
		UINT32 PrdByteCount;
		UINT32 CommandTableBase;
		UINT32 CommandTableBaseUpper;
		UINT32 Reserved[4];
	};

	struct PrdtEntry
	{
		UINT32 DataBase;
		UINT32 DataBaseUpper;
		UINT32 Reserved;
		UINT32 ByteCountAndInterrupt;
	};

	struct CommandTable
	{
		UINT8 CommandFis[64];
		UINT8 AtapiCommand[16];
		UINT8 Reserved[48];
		PrdtEntry Prdt[1];
	};

	struct RegisterFis
	{
		UINT8 Type;
		UINT8 PortAndFlags;
		UINT8 Command;
		UINT8 FeatureLow;
		UINT8 Lba0;
		UINT8 Lba1;
		UINT8 Lba2;
		UINT8 Device;
		UINT8 Lba3;
		UINT8 Lba4;
		UINT8 Lba5;
		UINT8 FeatureHigh;
		UINT8 CountLow;
		UINT8 CountHigh;
		UINT8 IsochronousCommand;
		UINT8 Control;
		UINT8 Reserved[4];
	};

	static_assert(sizeof(CommandHeader) == 32);
	static_assert(sizeof(PrdtEntry) == 16);
	static_assert(sizeof(RegisterFis) == 20);

	struct Controller;
	struct Port
	{
		Controller* Owner = nullptr;
		volatile UINT32* Registers = nullptr;
		CommandHeader* CommandList = nullptr;
		VOID_PTR ReceivedFis = nullptr;
		CommandTable* Table = nullptr;
		Kernel::Memory::DmaBuffer CommandListAllocation;
		Kernel::Memory::DmaBuffer ReceivedFisAllocation;
		Kernel::Memory::DmaBuffer TableAllocation;
		UINT64 BlockCount = 0;
		UINT32 BlockSize = 512;
		BOOLEAN Present = FALSE;
		volatile UINT32 LastInterruptStatus = 0;
		BlockDevice Device{};
	};

	struct Controller
	{
		volatile UINT32* Registers = nullptr;
		VOID_PTR TransferBuffer = nullptr;
		Kernel::Memory::DmaBuffer TransferBufferAllocation;
		UINTN TransferPages = 0;
		BOOLEAN Supports64BitDma = FALSE;
		BOOLEAN MsiEnabled = FALSE;
		UINT8 InterruptVector = 0;
		UINT32 PortsImplemented = 0;
		Port Ports[32]{};
	};

	constexpr UINT64 Dma32AddressLimitExclusive = 0x100000000ULL;

	BOOLEAN AllocateDmaBuffer(const Controller& controller, UINTN pageCount,
		Kernel::Memory::DmaBuffer& allocation, VOID_PTR* address)
	{
		if (address == nullptr)
			return FALSE;
		const UINT64 addressLimit = controller.Supports64BitDma ? 0 : Dma32AddressLimitExclusive;
		if (Kernel::Memory::DmaBuffer::Allocate(allocation, pageCount, addressLimit) !=
			Kernel::Memory::Status::Success)
			return FALSE;
		*address = allocation.GetVirtualAddress();
		return *address != nullptr;
	}

	Controller Controllers[MaximumControllers]{};
	UINTN ControllerCount = 0;
	UINTN DeviceCount = 0;
	UINTN InterruptDrivenControllerCount = 0;
	volatile UINT64 InterruptHandlerInvocationCount = 0;
	BOOLEAN InitializationAttempted = FALSE;
	BOOLEAN TransferInProgress = FALSE;

	UINT32 ReadRegister(volatile UINT32* base, UINT32 offset)
	{
		return base[offset / sizeof(UINT32)];
	}

	void WriteRegister(volatile UINT32* base, UINT32 offset, UINT32 value)
	{
		base[offset / sizeof(UINT32)] = value;
	}

	void AhciInterruptHandler(UINTN, VOID_PTR, VOID_PTR)
	{
		InterruptHandlerInvocationCount = InterruptHandlerInvocationCount + 1;
		for (UINTN controllerIndex = 0; controllerIndex < ControllerCount; ++controllerIndex)
			for (UINTN portIndex = 0; portIndex < 32; ++portIndex)
			{
				auto& current = Controllers[controllerIndex];
				if ((current.PortsImplemented & (1U << portIndex)) == 0) continue;
				const UINT32 portStatus = ReadRegister(current.Ports[portIndex].Registers, PortInterruptStatus);
				if (portStatus != 0)
				{
					current.Ports[portIndex].LastInterruptStatus |= portStatus;
					WriteRegister(current.Ports[portIndex].Registers, PortInterruptStatus, portStatus);
				}
			}
		for (UINTN controllerIndex = 0; controllerIndex < ControllerCount; ++controllerIndex)
		{
			auto& current = Controllers[controllerIndex];
			const UINT32 status = ReadRegister(current.Registers, HbaGlobalInterruptStatus);
			if (status != 0) WriteRegister(current.Registers, HbaGlobalInterruptStatus, status);
		}
	}

	BOOLEAN WaitForMask(volatile UINT32* base, UINT32 offset, UINT32 mask, BOOLEAN set,
		UINT64 attemptLimit = WaitLimit)
	{
		for (UINT64 attempt = 0; attempt < attemptLimit; ++attempt)
		{
			const BOOLEAN isSet = (ReadRegister(base, offset) & mask) != 0;
			if (isSet == set) return TRUE;
		}
		return FALSE;
	}

	BOOLEAN ConfigureMsi(const PciEcamRegion& region, const PciDeviceIdentity& device, UINT64 messageAddress, UINT32 messageData)
	{
		UINT32 commandStatus = 0;
		if (PciEcam::ReadConfig32(region, device.Bus, device.Device, device.Function, 0x04, &commandStatus) != Kernel::IO::Pci::PciEcamStatus::Success)
			return FALSE;
		const UINT16 status = static_cast<UINT16>(commandStatus >> 16);
		if ((status & (1U << 4)) == 0) return FALSE;

		UINT32 capabilities = 0;
		if (PciEcam::ReadConfig32(region, device.Bus, device.Device, device.Function, 0x34, &capabilities) != Kernel::IO::Pci::PciEcamStatus::Success)
			return FALSE;
		UINT8 capability = static_cast<UINT8>(capabilities & 0xFC);
		for (UINTN visited = 0; capability >= 0x40 && capability <= 0xFC && visited < 48; ++visited)
		{
			UINT32 header = 0;
			if (PciEcam::ReadConfig32(region, device.Bus, device.Device, device.Function, capability, &header) != Kernel::IO::Pci::PciEcamStatus::Success)
				return FALSE;
			if (static_cast<UINT8>(header) == 0x05)
			{
				UINT16 control = static_cast<UINT16>(header >> 16);
				const BOOLEAN address64Bit = (control & (1U << 7)) != 0;
				const UINT16 dataOffset = static_cast<UINT16>(capability + (address64Bit ? 12 : 8));
				if (PciEcam::WriteConfig32(region, device.Bus, device.Device, device.Function, capability + 4, static_cast<UINT32>(messageAddress)) != Kernel::IO::Pci::PciEcamStatus::Success)
					return FALSE;
				if (address64Bit && PciEcam::WriteConfig32(region, device.Bus, device.Device, device.Function, capability + 8, static_cast<UINT32>(messageAddress >> 32)) != Kernel::IO::Pci::PciEcamStatus::Success)
					return FALSE;
				UINT32 dataWord = 0;
				const UINT16 alignedDataOffset = static_cast<UINT16>(dataOffset & ~3U);
				if (PciEcam::ReadConfig32(region, device.Bus, device.Device, device.Function, alignedDataOffset, &dataWord) != Kernel::IO::Pci::PciEcamStatus::Success)
					return FALSE;
				const UINTN dataShift = (dataOffset & 2U) * 8;
				dataWord = (dataWord & ~(0xFFFFU << dataShift)) | ((messageData & 0xFFFFU) << dataShift);
				if (PciEcam::WriteConfig32(region, device.Bus, device.Device, device.Function, alignedDataOffset, dataWord) != Kernel::IO::Pci::PciEcamStatus::Success)
					return FALSE;

				if ((control & (1U << 8)) != 0)
				{
					const UINT16 maskOffset = static_cast<UINT16>(capability + (address64Bit ? 16 : 12));
					UINT32 mask = 0;
					if (PciEcam::ReadConfig32(region, device.Bus, device.Device, device.Function, maskOffset, &mask) != Kernel::IO::Pci::PciEcamStatus::Success ||
						PciEcam::WriteConfig32(region, device.Bus, device.Device, device.Function, maskOffset, mask & ~1U) != Kernel::IO::Pci::PciEcamStatus::Success)
						return FALSE;
				}
				control = static_cast<UINT16>((control & ~(7U << 4)) | 1U);
				header = (header & 0x0000FFFFU) | (static_cast<UINT32>(control) << 16);
				if (PciEcam::WriteConfig32(region, device.Bus, device.Device, device.Function, capability, header) != Kernel::IO::Pci::PciEcamStatus::Success)
					return FALSE;

				const UINT16 updatedCommand = static_cast<UINT16>(commandStatus) | (1U << 1) | (1U << 2) | (1U << 10);
				return PciEcam::WriteConfig32(region, device.Bus, device.Device, device.Function, 0x04, updatedCommand) == Kernel::IO::Pci::PciEcamStatus::Success;
			}
			capability = static_cast<UINT8>((header >> 8) & 0xFC);
		}
		return FALSE;
	}

	BOOLEAN StopPort(Port& port)
	{
		UINT32 command = ReadRegister(port.Registers, PortCommand);
		command &= ~PortCommandStart;
		WriteRegister(port.Registers, PortCommand, command);
		if (!WaitForMask(port.Registers, PortCommand, PortCommandListRunning, FALSE)) return FALSE;
		command = ReadRegister(port.Registers, PortCommand) & ~PortCommandFisReceiveEnable;
		WriteRegister(port.Registers, PortCommand, command);
		return WaitForMask(port.Registers, PortCommand, PortCommandFisReceiveRunning, FALSE);
	}

	void StartPort(Port& port)
	{
		UINT32 command = ReadRegister(port.Registers, PortCommand);
		WriteRegister(port.Registers, PortCommand, command | PortCommandFisReceiveEnable);
		WriteRegister(port.Registers, PortCommand, command | PortCommandFisReceiveEnable | PortCommandStart);
	}

	BOOLEAN RunCommand(Port& port, UINT8 command, UINT64 lba, UINT16 sectorCount, BOOLEAN write,
		VOID_PTR buffer, UINTN byteCount, UINT64 attemptLimit = WaitLimit)
	{
		if (port.Owner->TransferBuffer == nullptr || byteCount > MaximumDmaPages * 4096 || (byteCount != 0 && buffer == nullptr))
			return FALSE;
		if (!WaitForMask(port.Registers, PortTaskFileData,
			PortTaskFileBusy | PortTaskFileDataRequest, FALSE, attemptLimit))
			return FALSE;

		port.LastInterruptStatus = 0;
		port.CommandList[0] = {};
		port.Table[0] = {};
		port.CommandList[0].Flags = static_cast<UINT16>(5 | (write ? 1U << 6 : 0));
		port.CommandList[0].PrdtLength = byteCount == 0 ? 0 : 1;
		const UINT64 tablePhysicalAddress = port.TableAllocation.GetPhysicalAddress();
		port.CommandList[0].CommandTableBase = static_cast<UINT32>(tablePhysicalAddress);
		port.CommandList[0].CommandTableBaseUpper = static_cast<UINT32>(tablePhysicalAddress >> 32);

		auto* fis = reinterpret_cast<RegisterFis*>(port.Table->CommandFis);
		fis->Type = FisRegisterHostToDevice;
		fis->PortAndFlags = 1U << 7;
		fis->Command = command;
		fis->Device = command == AtaIdentify ? 0 : 1U << 6;
		fis->Lba0 = static_cast<UINT8>(lba);
		fis->Lba1 = static_cast<UINT8>(lba >> 8);
		fis->Lba2 = static_cast<UINT8>(lba >> 16);
		fis->Lba3 = static_cast<UINT8>(lba >> 24);
		fis->Lba4 = static_cast<UINT8>(lba >> 32);
		fis->Lba5 = static_cast<UINT8>(lba >> 40);
		fis->CountLow = static_cast<UINT8>(sectorCount);
		fis->CountHigh = static_cast<UINT8>(sectorCount >> 8);

		if (byteCount != 0)
		{
			if (write)
			{
				const auto* source = static_cast<const UINT8*>(buffer);
				auto* destination = static_cast<UINT8*>(port.Owner->TransferBuffer);
				for (UINTN index = 0; index < byteCount; ++index) destination[index] = source[index];
			}
			const UINTN dmaAddress = static_cast<UINTN>(port.Owner->TransferBufferAllocation.GetPhysicalAddress());
			port.Table->Prdt[0] = {
				static_cast<UINT32>(dmaAddress),
				static_cast<UINT32>(static_cast<UINT64>(dmaAddress) >> 32),
				0,
				static_cast<UINT32>((byteCount - 1) | (1U << 31))
			};
		}

		using Kernel::Memory::DmaDirection;
		if (port.CommandListAllocation.PrepareForDevice(DmaDirection::Bidirectional) != Kernel::Memory::Status::Success)
			return FALSE;
		if (port.ReceivedFisAllocation.PrepareForDevice(DmaDirection::FromDevice) != Kernel::Memory::Status::Success)
		{
			port.CommandListAllocation.CompleteDeviceAccess();
			return FALSE;
		}
		if (port.TableAllocation.PrepareForDevice(DmaDirection::ToDevice) != Kernel::Memory::Status::Success)
		{
			port.ReceivedFisAllocation.CompleteDeviceAccess();
			port.CommandListAllocation.CompleteDeviceAccess();
			return FALSE;
		}
		if (byteCount != 0 && port.Owner->TransferBufferAllocation.PrepareForDevice(
			write ? DmaDirection::ToDevice : DmaDirection::FromDevice) != Kernel::Memory::Status::Success)
		{
			port.TableAllocation.CompleteDeviceAccess();
			port.ReceivedFisAllocation.CompleteDeviceAccess();
			port.CommandListAllocation.CompleteDeviceAccess();
			return FALSE;
		}

		WriteRegister(port.Registers, PortInterruptStatus, 0xFFFFFFFFU);
		const UINT32 pendingGlobalInterrupts = ReadRegister(port.Owner->Registers, HbaGlobalInterruptStatus);
		if (pendingGlobalInterrupts != 0)
			WriteRegister(port.Owner->Registers, HbaGlobalInterruptStatus, pendingGlobalInterrupts);
		if (Kernel::Memory::CacheMaintenance::DataMemoryBarrier() !=
			Kernel::Memory::CacheMaintenanceStatus::Success)
			return FALSE;
		WriteRegister(port.Registers, PortCommandIssue, 1);
		BOOLEAN completed = FALSE;
		for (UINT64 attempt = 0; attempt < WaitLimit; ++attempt)
		{
			if ((ReadRegister(port.Registers, PortCommandIssue) & 1U) == 0 &&
				(!port.Owner->MsiEnabled || port.LastInterruptStatus != 0))
			{
				completed = TRUE;
				break;
			}
			if (attempt + 1 == WaitLimit) return FALSE;
		}
		if (!completed) return FALSE;

		BOOLEAN synchronizationSucceeded = TRUE;
		if (byteCount != 0 && port.Owner->TransferBufferAllocation.CompleteDeviceAccess() != Kernel::Memory::Status::Success)
			synchronizationSucceeded = FALSE;
		if (port.TableAllocation.CompleteDeviceAccess() != Kernel::Memory::Status::Success)
			synchronizationSucceeded = FALSE;
		if (port.ReceivedFisAllocation.CompleteDeviceAccess() != Kernel::Memory::Status::Success)
			synchronizationSucceeded = FALSE;
		if (port.CommandListAllocation.CompleteDeviceAccess() != Kernel::Memory::Status::Success)
			synchronizationSucceeded = FALSE;
		if (!synchronizationSucceeded)
			return FALSE;
		if (Kernel::Memory::CacheMaintenance::DataMemoryBarrier() !=
			Kernel::Memory::CacheMaintenanceStatus::Success)
			return FALSE;

		const UINT32 interruptStatus = ReadRegister(port.Registers, PortInterruptStatus);
		if (((interruptStatus | port.LastInterruptStatus) & PortInterruptTaskFileError) != 0 ||
			(ReadRegister(port.Registers, PortTaskFileData) & PortTaskFileError) != 0)
			return FALSE;

		if (byteCount != 0 && !write)
		{
			const auto* source = static_cast<const UINT8*>(port.Owner->TransferBuffer);
			auto* destination = static_cast<UINT8*>(buffer);
			for (UINTN index = 0; index < byteCount; ++index) destination[index] = source[index];
		}
		return TRUE;
	}

	BlockIoStatus ReadPort(void* context, UINT64 firstBlock, UINTN blockCount, void* buffer)
	{
		auto& port = *static_cast<Port*>(context);
		if (TransferInProgress) return BlockIoStatus::NotReady;
		TransferInProgress = TRUE;
		BlockIoStatus result = BlockIoStatus::Success;
		auto* destination = static_cast<UINT8*>(buffer);
		while (blockCount != 0)
		{
			const UINT16 count = static_cast<UINT16>(blockCount > MaximumSectorsPerCommand ? MaximumSectorsPerCommand : blockCount);
			const UINTN bytes = static_cast<UINTN>(count) * port.BlockSize;
			if (!RunCommand(port, AtaReadDmaExt, firstBlock, count, FALSE, destination, bytes))
			{
				result = BlockIoStatus::IoError;
				break;
			}
			firstBlock += count;
			blockCount -= count;
			destination += bytes;
		}
		TransferInProgress = FALSE;
		return result;
	}

	BlockIoStatus WritePort(void* context, UINT64 firstBlock, UINTN blockCount, const void* buffer)
	{
		auto& port = *static_cast<Port*>(context);
		if (TransferInProgress) return BlockIoStatus::NotReady;
		TransferInProgress = TRUE;
		BlockIoStatus result = BlockIoStatus::Success;
		const auto* source = static_cast<const UINT8*>(buffer);
		while (blockCount != 0)
		{
			const UINT16 count = static_cast<UINT16>(blockCount > MaximumSectorsPerCommand ? MaximumSectorsPerCommand : blockCount);
			const UINTN bytes = static_cast<UINTN>(count) * port.BlockSize;
			if (!RunCommand(port, AtaWriteDmaExt, firstBlock, count, TRUE, const_cast<UINT8*>(source), bytes))
			{
				result = BlockIoStatus::IoError;
				break;
			}
			firstBlock += count;
			blockCount -= count;
			source += bytes;
		}
		TransferInProgress = FALSE;
		return result;
	}

	BlockIoStatus FlushPort(void* context)
	{
		auto& port = *static_cast<Port*>(context);
		return RunCommand(port, AtaFlushCacheExt, 0, 0, FALSE, nullptr, 0) ? BlockIoStatus::Success : BlockIoStatus::IoError;
	}

	const Kernel::IO::BlockDeviceOperations DeviceOperations = { ReadPort, WritePort, FlushPort };

	BOOLEAN InitializePort(Controller& controller, UINTN index)
	{
		auto& port = controller.Ports[index];
		port.Owner = &controller;
		port.Registers = reinterpret_cast<volatile UINT32*>(reinterpret_cast<UINT8*>(const_cast<UINT32*>(controller.Registers)) + HbaPortBase + index * HbaPortStride);
		const UINT32 sataStatus = ReadRegister(port.Registers, PortSataStatus);
		if ((sataStatus & 0x0F) != 3 || ((sataStatus >> 8) & 0x0F) != 1 || ReadRegister(port.Registers, PortSignature) != 0x00000101)
			return FALSE;
		if (!StopPort(port)) return FALSE;

		VOID_PTR commandListBufferAddress = nullptr;
		VOID_PTR receivedFisBufferAddress = nullptr;
		VOID_PTR tableBufferAddress = nullptr;
		if (!AllocateDmaBuffer(controller, 1, port.CommandListAllocation, &commandListBufferAddress) ||
			!AllocateDmaBuffer(controller, 1, port.ReceivedFisAllocation, &receivedFisBufferAddress) ||
			!AllocateDmaBuffer(controller, 1, port.TableAllocation, &tableBufferAddress))
		{
			if (port.TableAllocation.IsValid()) port.TableAllocation.Release();
			if (port.ReceivedFisAllocation.IsValid()) port.ReceivedFisAllocation.Release();
			if (port.CommandListAllocation.IsValid()) port.CommandListAllocation.Release();
			return FALSE;
		}
		port.CommandList = static_cast<CommandHeader*>(commandListBufferAddress);
		port.ReceivedFis = receivedFisBufferAddress;
		port.Table = static_cast<CommandTable*>(tableBufferAddress);
		if (port.CommandList == nullptr || port.ReceivedFis == nullptr || port.Table == nullptr)
			return FALSE;

		const UINTN commandListAddress = static_cast<UINTN>(port.CommandListAllocation.GetPhysicalAddress());
		const UINTN fisAddress = static_cast<UINTN>(port.ReceivedFisAllocation.GetPhysicalAddress());
		WriteRegister(port.Registers, 0x00, static_cast<UINT32>(commandListAddress));
		WriteRegister(port.Registers, 0x04, static_cast<UINT32>(static_cast<UINT64>(commandListAddress) >> 32));
		WriteRegister(port.Registers, 0x08, static_cast<UINT32>(fisAddress));
		WriteRegister(port.Registers, 0x0C, static_cast<UINT32>(static_cast<UINT64>(fisAddress) >> 32));
		const UINT64 tableAddress = port.TableAllocation.GetPhysicalAddress();
		port.CommandList[0].CommandTableBase = static_cast<UINT32>(tableAddress);
		port.CommandList[0].CommandTableBaseUpper = static_cast<UINT32>(tableAddress >> 32);
		StartPort(port);

		UINT16* identify = static_cast<UINT16*>(controller.TransferBuffer);
		if (!RunCommand(port, AtaIdentify, 0, 1, FALSE, identify, 512)) return FALSE;
		if ((identify[83] & (1U << 10)) == 0) return FALSE;
		port.BlockCount = static_cast<UINT64>(identify[100]) |
			(static_cast<UINT64>(identify[101]) << 16) |
			(static_cast<UINT64>(identify[102]) << 32) |
			(static_cast<UINT64>(identify[103]) << 48);
		if (port.BlockCount == 0) return FALSE;

		if ((identify[106] & 0xC000) == 0x4000 && (identify[106] & (1U << 12)) != 0)
		{
			const UINT32 logicalSectorWords = static_cast<UINT32>(identify[117]) | (static_cast<UINT32>(identify[118]) << 16);
			if (logicalSectorWords < 256 || logicalSectorWords > 2048) return FALSE;
			port.BlockSize = logicalSectorWords * 2;
		}
		port.Present = TRUE;
		port.Device = { &port, &DeviceOperations, port.BlockCount, port.BlockSize, FALSE };
		return TRUE;
	}

	BOOLEAN InitializeController(
		Controller& controller,
		const PciEcamRegion& region,
		const PciDeviceIdentity& device)
	{
		UINT32 commandStatus = 0;
		if (PciEcam::ReadConfig32(region, device.Bus, device.Device, device.Function, 0x04, &commandStatus) != Kernel::IO::Pci::PciEcamStatus::Success)
			return FALSE;
		const UINT16 pciCommand = static_cast<UINT16>(commandStatus) | (1U << 1) | (1U << 2);
		if (PciEcam::WriteConfig32(region, device.Bus, device.Device, device.Function, 0x04, pciCommand) != Kernel::IO::Pci::PciEcamStatus::Success)
			return FALSE;

		UINT32 bar = 0;
		if (PciEcam::ReadConfig32(region, device.Bus, device.Device, device.Function, 0x24, &bar) != Kernel::IO::Pci::PciEcamStatus::Success ||
			(bar & 1) != 0 || (bar & 0x6) != 0 || (bar & 0xFFFFFFF0U) == 0)
			return FALSE;
		const UINT64 barAddress = bar & 0xFFFFFFF0U;
		if (barAddress > static_cast<UINT64>(static_cast<UINTN>(-1))) return FALSE;

		controller.Registers = reinterpret_cast<volatile UINT32*>(static_cast<UINTN>(barAddress));
		controller.Supports64BitDma = (ReadRegister(controller.Registers, HbaCapabilities) & HbaCapability64Bit) != 0;
		controller.PortsImplemented = ReadRegister(controller.Registers, HbaPortsImplemented);
		if (controller.PortsImplemented == 0) return FALSE;

		UINT32 control = ReadRegister(controller.Registers, HbaGlobalHostControl);
		control &= ~HbaControlInterruptEnable;
		WriteRegister(controller.Registers, HbaGlobalHostControl, control);
		for (UINTN portIndex = 0; portIndex < 32; ++portIndex)
			if ((controller.PortsImplemented & (1U << portIndex)) != 0)
			{
				auto& port = controller.Ports[portIndex];
				port.Owner = &controller;
				port.Registers = reinterpret_cast<volatile UINT32*>(reinterpret_cast<UINT8*>(const_cast<UINT32*>(controller.Registers)) + HbaPortBase + portIndex * HbaPortStride);
				if (!StopPort(port)) return FALSE;
			}
		WriteRegister(controller.Registers, HbaGlobalHostControl, control | HbaControlAhciEnable);

		controller.TransferPages = MaximumDmaPages;
		if (!AllocateDmaBuffer(controller, controller.TransferPages,
			controller.TransferBufferAllocation, &controller.TransferBuffer))
			return FALSE;

		const UINTN devicesBefore = DeviceCount;
		for (UINTN portIndex = 0; portIndex < 32; ++portIndex)
			if ((controller.PortsImplemented & (1U << portIndex)) != 0 && InitializePort(controller, portIndex))
				++DeviceCount;

		if (DeviceCount == devicesBefore) return FALSE;

		Kernel::System::Interrupts::InterruptSourceDescriptor interruptSource{};
		interruptSource.Controller = Kernel::System::Interrupts::InterruptArchitecture::GetControllerType();
		interruptSource.HardwareId = (static_cast<UINT32>(device.Bus) << 16) |
			(static_cast<UINT32>(device.Device) << 11) |
			(static_cast<UINT32>(device.Function) << 8) | 0x05;
		interruptSource.Trigger = Kernel::System::Interrupts::InterruptTriggerMode::Edge;
		interruptSource.Polarity = Kernel::System::Interrupts::InterruptPolarity::ActiveHigh;
		interruptSource.Maskable = TRUE;
		interruptSource.AffinityMask = 1;
		interruptSource.DeviceOwner = interruptSource.HardwareId;
		interruptSource.Delivery = Kernel::System::Interrupts::InterruptDeliveryType::Msi;
		const auto registrationStatus = Kernel::System::Interrupts::InterruptDispatcher::RegisterSourceHandler(
			&interruptSource, &AhciInterruptHandler, nullptr);
		if (registrationStatus == Kernel::System::Interrupts::InterruptStatus::Success)
		{
			controller.InterruptVector = interruptSource.Vector;
			UINT64 messageAddress = 0;
			UINT32 messageData = 0;
			if (Kernel::System::Interrupts::InterruptArchitecture::GetPciMsiMessage(
				interruptSource.Vector, &messageAddress, &messageData) !=
				Kernel::System::Interrupts::InterruptArchitectureStatus::Success)
			{
				if (Kernel::System::Interrupts::InterruptDispatcher::UnregisterHandler(
					interruptSource.Vector) != Kernel::System::Interrupts::InterruptStatus::Success)
					return FALSE;
				controller.InterruptVector = 0;
			}
			else if (ConfigureMsi(region, device, messageAddress, messageData))
			{
				controller.MsiEnabled = TRUE;
				++InterruptDrivenControllerCount;
				for (UINTN portIndex = 0; portIndex < 32; ++portIndex)
					if ((controller.PortsImplemented & (1U << portIndex)) != 0)
						WriteRegister(controller.Ports[portIndex].Registers, PortInterruptEnable,
							PortInterruptTaskFileError | 1U);
				WriteRegister(controller.Registers, HbaGlobalHostControl,
					HbaControlAhciEnable | HbaControlInterruptEnable);
			}
			else
			{
				if (Kernel::System::Interrupts::InterruptDispatcher::UnregisterHandler(
					interruptSource.Vector) != Kernel::System::Interrupts::InterruptStatus::Success)
					return FALSE;
				controller.InterruptVector = 0;
			}
		}
		return TRUE;
	}
}

namespace Kernel::IO::Drivers
{
	BlockIoStatus AhciController::Initialize(const Kernel::System::Boot::BootInformation* bootInformation)
	{
		if (InitializationAttempted) return DeviceCount == 0 ? BlockIoStatus::NotFound : BlockIoStatus::Success;
		InitializationAttempted = TRUE;
#if !defined(KERNEL_ARCH_X86) && !defined(KERNEL_ARCH_X64)
		(void)bootInformation;
		return BlockIoStatus::Unsupported;
#else
		PciEcamRegion regions[32]{};
		UINTN regionCount = 0;
		if (PciEcam::DiscoverRegions(bootInformation, regions, 32, &regionCount) != Kernel::IO::Pci::PciEcamStatus::Success)
			return BlockIoStatus::NotFound;
		PciDeviceIdentity devices[MaximumDevices]{};
		UINTN pciDeviceCount = 0;
		if (PciEcam::EnumerateDevices(regions, regionCount, devices, MaximumDevices, &pciDeviceCount) != Kernel::IO::Pci::PciEcamStatus::Success)
			return BlockIoStatus::NotFound;

		for (UINTN deviceIndex = 0; deviceIndex < pciDeviceCount && ControllerCount < MaximumControllers; ++deviceIndex)
		{
			const auto& device = devices[deviceIndex];
			if (device.ClassCode != 0x01 || device.Subclass != 0x06 || device.ProgrammingInterface != 0x01) continue;
			for (UINTN regionIndex = 0; regionIndex < regionCount; ++regionIndex)
			{
				const auto& region = regions[regionIndex];
				if (region.Segment != device.Segment || device.Bus < region.StartBus || device.Bus > region.EndBus) continue;
				auto& controller = Controllers[ControllerCount];
				if (InitializeController(controller, region, device)) ++ControllerCount;
				break;
			}
		}
		return DeviceCount == 0 ? BlockIoStatus::NotFound : BlockIoStatus::Success;
#endif
	}

	UINTN AhciController::GetDeviceCount()
	{
		return DeviceCount;
	}

	BlockDevice* AhciController::GetDevice(UINTN index)
	{
		if (index >= DeviceCount) return nullptr;
		for (UINTN controllerIndex = 0; controllerIndex < ControllerCount; ++controllerIndex)
			for (UINTN portIndex = 0; portIndex < 32; ++portIndex)
				if (Controllers[controllerIndex].Ports[portIndex].Present && index-- == 0)
					return &Controllers[controllerIndex].Ports[portIndex].Device;
		return nullptr;
	}

	BOOLEAN AhciController::UsesHardwareInterrupts()
	{
		return InterruptDrivenControllerCount != 0;
	}

	UINT64 AhciController::GetInterruptHandlerInvocationCount()
	{
		return InterruptHandlerInvocationCount;
	}

#if defined(_DEBUG) && defined(KERNEL_ARCH_X64)
	BOOLEAN AhciController::VerifyDma32AddressCeilingForTesting()
	{
		Controller controller{};
		controller.Supports64BitDma = FALSE;
		Kernel::Memory::DmaBuffer allocation;
		VOID_PTR address = nullptr;
		if (!AllocateDmaBuffer(controller, 1, allocation, &address))
			return FALSE;

		const UINT64 physicalAddress = allocation.GetPhysicalAddress();
		const BOOLEAN addressWithinLimit = address == allocation.GetVirtualAddress() &&
			physicalAddress < Dma32AddressLimitExclusive &&
			allocation.GetSize() <= Dma32AddressLimitExclusive - physicalAddress;
		const BOOLEAN releaseSucceeded = allocation.Release() == Kernel::Memory::Status::Success;
		return addressWithinLimit && releaseSucceeded;
	}

	BOOLEAN AhciController::VerifyCommandTimeoutForTesting()
	{
		Controller controller{};
		UINT8 transferBuffer = 0;
		controller.TransferBuffer = &transferBuffer;
		Port port{};
		port.Owner = &controller;
		volatile UINT32 registers[16]{};
		registers[PortTaskFileData / sizeof(UINT32)] = PortTaskFileBusy;
		port.Registers = registers;
		return !RunCommand(port, AtaFlushCacheExt, 0, 0, FALSE, nullptr, 0, 8);
	}
#endif
}
