// Kernel.cpp : This file contains the 'KrnlMain' function. Program execution begins and ends there.

#include "TypeDefs.h"
#include<CRT/CRT_Stubs.h>
#include <System/Boot/BootInformation.h>
#include <System/Interrupts/InterruptDispatcher.h>
#include <System/Interrupts/InterruptArchitecture.h>
#include <Graphics/RenderContext.h>
#include <System/KernelConsole.h>
#include <System/MemoryManagement/Allocator.h>
#include <System/Memory/VirtualMemoryManager.h>
#include <System/Processes/ProcessManager.h>
#include <System/Architecture/CpuArchitecture.h>
#include <System/IO/PciEcam.h>
#include <System/IO/Drivers/Ahci.h>
#include <System/IO/Drivers/AtaPio.h>
#include <System/IO/Partitions/Partitioning.h>	
#include <FileSystem/VirtualFileSystem.h>

namespace
{
	Kernel::IO::Pci::PciEcamRegion g_ecamRegions[32]{};
	Kernel::IO::Pci::PciDeviceIdentity g_pciDevices[128]{};
	constexpr UINTN MaximumPartitionAdapters = 32;
	Kernel::IO::Partitions::PartitionBlockDevice g_partitionAdapters[MaximumPartitionAdapters]{};
	UINTN g_partitionAdapterCount = 0;
	UINT8 g_sectorZero[4096]{};
	UINTN g_nextMountIndex = 0;
	void WriteDecimal(Kernel::System::Console& console, UINTN value);

	BOOLEAN MountVolume(Kernel::System::Console& console, const Kernel::FileSystem::VolumeHandle& volume)
	{
		if (g_nextMountIndex >= 32)
		{
			constexpr CHAR8 capacityMessage[] = u8"\r\nVFS mount table capacity reached.\r\n";
			console.Write(capacityMessage, sizeof(capacityMessage) - 1);
			return FALSE;
		}
		CHAR16 mountPath[16] = { u'\\', u'v', u'o', u'l' };
		CHAR16 digits[10]{};
		UINTN digitCount = 0;
		UINTN value = g_nextMountIndex++;
		do
		{
			digits[digitCount++] = static_cast<CHAR16>(u'0' + value % 10);
			value /= 10;
		} while (value != 0);
		for (UINTN index = 0; index < digitCount; ++index)
			mountPath[4 + index] = digits[digitCount - index - 1];
		mountPath[4 + digitCount] = 0;

		const CHAR8* driverName = nullptr;
		const Kernel::FileSystem::FileStatus status = Kernel::FileSystem::VirtualFileSystem::MountVolume(
			volume, mountPath, &driverName);
		if (status != Kernel::FileSystem::FileStatus::Success)
		{
			constexpr CHAR8 mountFailure[] = u8"\r\nFilesystem mount failed for volume ";
			console.Write(mountFailure, sizeof(mountFailure) - 1);
			WriteDecimal(console, g_nextMountIndex - 1);
			constexpr CHAR8 statusLabel[] = u8" (status ";
			console.Write(statusLabel, sizeof(statusLabel) - 1);
			WriteDecimal(console, static_cast<UINTN>(status));
			console.Write(")\r\n", 3);
			return FALSE;
		}

		constexpr CHAR8 mountMessage[] = u8"\r\nMounted ";
		console.Write(mountMessage, sizeof(mountMessage) - 1);
		UINTN driverNameLength = 0;
		while (driverName != nullptr && driverName[driverNameLength] != 0)
			++driverNameLength;
		console.Write(driverName, driverNameLength);
		constexpr CHAR8 atMessage[] = u8" at volume ";
		console.Write(atMessage, sizeof(atMessage) - 1);
		WriteDecimal(console, g_nextMountIndex - 1);
		console.Write("\r\n", 2);
		return TRUE;
	}

	void WriteDecimal(Kernel::System::Console& console, UINTN value)
	{
		CHAR8 digits[20]{};
		UINTN length = 0;
		do
		{
			digits[length++] = static_cast<CHAR8>('0' + value % 10);
			value /= 10;
		} while (value != 0);
		while (length != 0)
			console.Write(&digits[--length], 1);
	}

	void WriteDecimal64(Kernel::System::Console& console, UINT64 value)
	{
		CHAR8 digits[20]{};
		UINTN length = 0;
		do
		{
			digits[length++] = static_cast<CHAR8>('0' + value % 10);
			value /= 10;
		} while (value != 0);
		while (length != 0)
			console.Write(&digits[--length], 1);
	}
}

namespace kernel
{
	void CDECL KrnlMain(const Kernel::System::Boot::BootInformation* bootInformation)
	{
		if (!MyOS::BootProtocol::IsValidHeader(bootInformation))
			return;

		if (Kernel::System::MemoryManagement::Allocator::SetKernelAllocator(bootInformation) != Kernel::System::MemoryManagement::AllocatorStatus::Success)
			return;
		
		CRT_Initialize();

		if (Kernel::System::Interrupts::InterruptDispatcher::Initialize() != Kernel::System::Interrupts::InterruptStatus::Success)
			return;


#if defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64)
		if (Kernel::System::Interrupts::InterruptArchitecture::Initialize() != Kernel::System::Interrupts::InterruptArchitectureStatus::Success)
			return;
#endif

		Kernel::Graphics::RenderContext* renderContext = Kernel::Graphics::RenderContext::Initialize(bootInformation);
		const BOOLEAN graphicsAvailable = renderContext != nullptr && renderContext->IsInitialized();
		if (graphicsAvailable)
		{
			renderContext->ClearScreen(Kernel::Graphics::Colour(16, 32, 48));
			renderContext->DrawFilledRectangle(200, 200, 200, 200, 10,
				Kernel::Graphics::Colours::White, Kernel::Graphics::Colours::Red);
			renderContext->DrawFilledCircle(renderContext->GetWidth() / 2, renderContext->GetHeight() / 2, 100, Kernel::Graphics::Colours::Magenta);
		}

		Kernel::System::Console console;
		if (graphicsAvailable && console.Initialize(renderContext, Kernel::System::ConsoleColour::Blue, Kernel::System::ConsoleColour::White) != Kernel::System::Console::Status::Success)
			return;

		constexpr CHAR startupMessage[] = "RenderContext, Kernel:: PSF1 font, and UTF-8 console ready.\r\n";
		console.Write(startupMessage, sizeof(startupMessage) - 1);

#if defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
		const Kernel::Memory::VirtualMemoryStatus virtualMemoryStatus =
			Kernel::Memory::VirtualMemoryManager::Initialize(bootInformation);
		if (virtualMemoryStatus != Kernel::Memory::VirtualMemoryStatus::Success)
		{
			constexpr CHAR8 virtualMemoryFailure[] = u8"\r\nVirtual memory initialization failed.\r\n";
			console.Write(virtualMemoryFailure, sizeof(virtualMemoryFailure) - 1);
#if defined(KERNEL_ARCH_X64)
			return;
#else
			constexpr CHAR8 retainedFirmwareMappings[] = u8"ARM64 boot will retain the firmware page tables.\r\n";
			console.Write(retainedFirmwareMappings, sizeof(retainedFirmwareMappings) - 1);
#endif
		}
#if defined(KERNEL_ARCH_X64)
		if (virtualMemoryStatus == Kernel::Memory::VirtualMemoryStatus::Success)
		{
			constexpr CHAR8 virtualMemoryReady[] = u8"\r\nx64 kernel page-table root active; user address spaces are available to kernel callers.\r\n";
			console.Write(virtualMemoryReady, sizeof(virtualMemoryReady) - 1);
		}
#else
		if (virtualMemoryStatus == Kernel::Memory::VirtualMemoryStatus::Success)
		{
			constexpr CHAR8 virtualMemoryReady[] = u8"\r\nARM64 kernel page-table root active; user address spaces are available to kernel callers.\r\n";
			console.Write(virtualMemoryReady, sizeof(virtualMemoryReady) - 1);
		}
#endif
		if (virtualMemoryStatus == Kernel::Memory::VirtualMemoryStatus::Success &&
			Kernel::System::Processes::ProcessManager::Initialize() !=
			Kernel::System::Processes::ProcessStatus::Success)
		{
			constexpr CHAR8 processManagerFailure[] = u8"\r\nProcess manager initialization failed.\r\n";
			console.Write(processManagerFailure, sizeof(processManagerFailure) - 1);
			return;
		}
#endif

		constexpr CHAR8 utf8Message[] = u8"UTF-8 text: caf\xC3\xA9, Greek \xCF\x80";
		console.Write(utf8Message, sizeof(utf8Message) - 1);

		constexpr CHAR16 utf16Message[] = u"UTF-16 text: caf\u00E9 and \U0001F642\r\n";
		console.Write(utf16Message, (sizeof(utf16Message) / sizeof(CHAR16)) - 1);

		constexpr CHAR32 utf32Message[] = { U'U', U'T', U'F', U'-', U'3', U'2', U':', U' ', 0x03C0, U' ', 0x1F642 };
		console.Write(utf32Message, sizeof(utf32Message) / sizeof(CHAR32));

		UINTN ecamRegionCount = 0;
		const Kernel::IO::Pci::PciEcamStatus pciStatus = Kernel::IO::Pci::PciEcam::DiscoverRegions(
			bootInformation, g_ecamRegions, sizeof(g_ecamRegions) / sizeof(g_ecamRegions[0]), &ecamRegionCount);
		if (pciStatus == Kernel::IO::Pci::PciEcamStatus::Success)
		{
			constexpr CHAR8 pciReadyMessage[] = u8"\r\nPCIe ECAM host bridges discovered: ";
			console.Write(pciReadyMessage, sizeof(pciReadyMessage) - 1);
			WriteDecimal(console, ecamRegionCount);
			UINTN pciDeviceCount = 0;
			const Kernel::IO::Pci::PciEcamStatus enumerationStatus = Kernel::IO::Pci::PciEcam::EnumerateDevices(
				g_ecamRegions, ecamRegionCount, g_pciDevices, sizeof(g_pciDevices) / sizeof(g_pciDevices[0]), &pciDeviceCount);
			constexpr CHAR8 pciCountMessage[] = u8"; PCI functions: ";
			console.Write(pciCountMessage, sizeof(pciCountMessage) - 1);
			WriteDecimal(console, pciDeviceCount);
			UINTN ahciFunctionCount = 0;
			if (enumerationStatus == Kernel::IO::Pci::PciEcamStatus::Success)
				for (UINTN index = 0; index < pciDeviceCount; ++index)
				{
					const auto& device = g_pciDevices[index];
					if (device.ClassCode == 0x01 && device.Subclass == 0x06 && device.ProgrammingInterface == 0x01)
						++ahciFunctionCount;
				}
			constexpr CHAR8 ahciCountMessage[] = u8"; AHCI functions: ";
			console.Write(ahciCountMessage, sizeof(ahciCountMessage) - 1);
			WriteDecimal(console, ahciFunctionCount);
			console.Write("\r\n", 2);
		}
		else if (pciStatus == Kernel::IO::Pci::PciEcamStatus::NoHostBridge)
		{
			constexpr CHAR8 noPciHostMessage[] = u8"\r\nNo PCIe ECAM host bridge described by ACPI or device tree.\r\n";
			console.Write(noPciHostMessage, sizeof(noPciHostMessage) - 1);
		}
		else
		{
			constexpr CHAR8 pciDiscoveryFailedMessage[] = u8"\r\nPCIe ECAM host bridge discovery failed.\r\n";
			console.Write(pciDiscoveryFailedMessage, sizeof(pciDiscoveryFailedMessage) - 1);
		}

		const Kernel::IO::BlockIoStatus ahciStatus = Kernel::IO::Drivers::AhciController::Initialize(bootInformation);
		const BOOLEAN useAhci = ahciStatus == Kernel::IO::BlockIoStatus::Success &&
			Kernel::IO::Drivers::AhciController::GetDeviceCount() != 0;
		if (useAhci)
		{
			Kernel::System::Interrupts::InterruptArchitecture::EnableInterrupts();
			if (Kernel::IO::Drivers::AhciController::UsesHardwareInterrupts())
			{
				constexpr CHAR8 ahciIrqMessage[] = u8"\r\nAHCI PCI MSI hardware interrupts enabled.\r\n";
				console.Write(ahciIrqMessage, sizeof(ahciIrqMessage) - 1);
			}
			else
			{
				constexpr CHAR8 ahciPollingMessage[] = u8"\r\nAHCI MSI unavailable; using polled completion.\r\n";
				console.Write(ahciPollingMessage, sizeof(ahciPollingMessage) - 1);
			}
		}
		else
		{
			const Kernel::IO::BlockIoStatus ataStatus = Kernel::IO::Drivers::AtaPioController::Initialize();
			if (ataStatus == Kernel::IO::BlockIoStatus::Unsupported)
			{
				constexpr CHAR8 unsupportedAtaMessage[] = u8"\r\nATA PIO is not supported on this architecture.\r\n";
				console.Write(unsupportedAtaMessage, sizeof(unsupportedAtaMessage) - 1);
				return;
			}
		}
		const UINTN storageDeviceCount = useAhci
			? Kernel::IO::Drivers::AhciController::GetDeviceCount()
			: Kernel::IO::Drivers::AtaPioController::GetDeviceCount();
		if (storageDeviceCount == 0)
		{
			constexpr CHAR8 noDiskMessage[] = u8"\r\nNo AHCI or ATA PIO block devices found.\r\n";
			console.Write(noDiskMessage, sizeof(noDiskMessage) - 1);
			return;
		}
		const Kernel::FileSystem::FileStatus registrationStatus = Kernel::FileSystem::RegisterBuiltInFileSystems();
		if (registrationStatus != Kernel::FileSystem::FileStatus::Success)
		{
			constexpr CHAR8 vfsRegistrationFailed[] = u8"\r\nBuilt-in filesystem registration failed.\r\n";
			console.Write(vfsRegistrationFailed, sizeof(vfsRegistrationFailed) - 1);
			return;
		}

		const Kernel::IO::BlockDevice* bootDisk = useAhci
			? Kernel::IO::Drivers::AhciController::GetDevice(0)
			: Kernel::IO::Drivers::AtaPioController::GetDevice(0);
		if (bootDisk == nullptr) return;
		const Kernel::IO::BlockIoStatus readStatus = bootDisk->ReadBlocks(0, 1, g_sectorZero);
		if (readStatus == Kernel::IO::BlockIoStatus::Success)
		{
			if (useAhci)
			{
				constexpr CHAR8 diskReadyMessage[] = u8"\r\nAHCI DMA block read succeeded; sector 0 signature: ";
				console.Write(diskReadyMessage, sizeof(diskReadyMessage) - 1);
			}
			else
			{
				constexpr CHAR8 diskReadyMessage[] = u8"\r\nATA PIO block read succeeded; sector 0 signature: ";
				console.Write(diskReadyMessage, sizeof(diskReadyMessage) - 1);
			}
			if (g_sectorZero[510] == 0x55 && g_sectorZero[511] == 0xAA)
			{
				constexpr CHAR8 validSignatureMessage[] = u8"0xAA55\r\n";
				console.Write(validSignatureMessage, sizeof(validSignatureMessage) - 1);
			}
			else
			{
				constexpr CHAR8 invalidSignatureMessage[] = u8"not an MBR/VBR signature\r\n";
				console.Write(invalidSignatureMessage, sizeof(invalidSignatureMessage) - 1);
			}

			for (UINTN deviceIndex = 0; deviceIndex < storageDeviceCount; ++deviceIndex)
			{
				const Kernel::IO::BlockDevice* device = useAhci
					? Kernel::IO::Drivers::AhciController::GetDevice(deviceIndex)
					: Kernel::IO::Drivers::AtaPioController::GetDevice(deviceIndex);
				if (device == nullptr)
					continue;

				// Query the partition map of the device
				Kernel::IO::Partitions::PartitionInfo partitions[32];
				UINTN partitionCount = 0;
				const auto queryStatus = Kernel::IO::Partitions::PartitionParser::QueryMap(*device, partitions, 32, &partitionCount);

				if (queryStatus == Kernel::IO::BlockIoStatus::Unsupported ||
					(queryStatus == Kernel::IO::BlockIoStatus::Success && partitionCount == 0))
				{
					MountVolume(console, Kernel::FileSystem::VolumeHandle::Create(
						const_cast<Kernel::IO::BlockDevice*>(device), 0, device->BlockCount));
					continue;
				}
				if (queryStatus != Kernel::IO::BlockIoStatus::Success)
				{
					constexpr CHAR8 partitionQueryFailed[] = u8"\r\nPartition map validation failed; raw-volume fallback skipped.\r\n";
					console.Write(partitionQueryFailed, sizeof(partitionQueryFailed) - 1);
					continue;
				}

				for (UINTN p = 0; p < partitionCount; ++p)
				{
					const auto& partition = partitions[p];
					if (g_partitionAdapterCount >= MaximumPartitionAdapters)
					{
						constexpr CHAR8 adapterCapacity[] = u8"\r\nPartition adapter capacity reached; remaining partitions skipped.\r\n";
						console.Write(adapterCapacity, sizeof(adapterCapacity) - 1);
						break;
					}
					auto& partitionAdapter = g_partitionAdapters[g_partitionAdapterCount];
					const auto adapterStatus = Kernel::IO::Partitions::PartitionBlockDevice::Create(
						*device, partition, &partitionAdapter);
					if (adapterStatus != Kernel::IO::BlockIoStatus::Success)
					{
						constexpr CHAR8 adapterFailure[] = u8"\r\nPartition block-device creation failed (status ";
						constexpr CHAR8 suffix[] = u8")";
						console.Write(adapterFailure, sizeof(adapterFailure) - 1);
						WriteDecimal(console, static_cast<UINTN>(adapterStatus));
						console.Write(suffix, sizeof(suffix) - 1);
						constexpr CHAR8 partitionDetails[] = u8" device=";
						constexpr CHAR8 schemeLabel[] = u8", scheme=";
						constexpr CHAR8 startLabel[] = u8", start=";
						constexpr CHAR8 countLabel[] = u8", sectors=";
						constexpr CHAR8 deviceCountLabel[] = u8", device-blocks=";
						console.Write(partitionDetails, sizeof(partitionDetails) - 1);
						WriteDecimal(console, deviceIndex);
						console.Write(schemeLabel, sizeof(schemeLabel) - 1);
						WriteDecimal(console, static_cast<UINTN>(partition.Scheme));
						console.Write(startLabel, sizeof(startLabel) - 1);
						WriteDecimal64(console, partition.StartingLba);
						console.Write(countLabel, sizeof(countLabel) - 1);
						WriteDecimal64(console, partition.SectorCount);
						console.Write(deviceCountLabel, sizeof(deviceCountLabel) - 1);
						WriteDecimal64(console, device->BlockCount);
						console.Write("\r\n", 2);
						continue;
					}
					++g_partitionAdapterCount;
					MountVolume(console, Kernel::FileSystem::VolumeHandle::Create(
						&partitionAdapter.Device, 0, partitionAdapter.BlockCount));
				}
			}
		}
		else
		{
			if (useAhci)
			{
				constexpr CHAR8 diskReadFailedMessage[] = u8"\r\nAHCI DMA block read failed.\r\n";
				console.Write(diskReadFailedMessage, sizeof(diskReadFailedMessage) - 1);
			}
			else
			{
				constexpr CHAR8 diskReadFailedMessage[] = u8"\r\nATA PIO block read failed.\r\n";
				console.Write(diskReadFailedMessage, sizeof(diskReadFailedMessage) - 1);
			}
		}
		CRT_Terminate();
		Kernel::System::Architecture::CpuArchitecture::Halt();
	}
}