// Kernel.cpp : This file contains the 'KrnlMain' function. Program execution begins and ends there.
//
#include "TypeDefs.h"
#include <System/Boot/BootInformation.h>
#include <System/Interrupts/InterruptDispatcher.h>
#include <System/Interrupts/InterruptArchitecture.h>
#include <Graphics/RenderContext.h>
#include <System/Console.h>
#include <System/MemoryManagement/Allocator.h>
#include <System/IO/PciEcam.h>
#include <System/IO/Drivers/Ahci.h>
#include <System/IO/Drivers/AtaPio.h>
#include <System/IO/FileSystems/FAT.h>

namespace
{
	Kernel::IO::Pci::PciEcamRegion g_ecamRegions[32]{};
	Kernel::IO::Pci::PciDeviceIdentity g_pciDevices[128]{};
	UINT8 g_sectorZero[4096]{};

	void WriteDecimal(Common::System::Console& console, UINTN value)
	{
		CHAR8 digits[20]{};
		UINTN length = 0;
		do
		{
			digits[length++] = static_cast<CHAR8>('0' + value % 10);
			value /= 10;
		} while (value != 0);
		while (length != 0)
			console.WriteUtf8(&digits[--length], 1);
	}
}

namespace kernel
{
	void CDECL KrnlMain(const Common::System::Boot::BootInformation* bootInformation)
	{
		if (bootInformation == nullptr ||
			bootInformation->Version != Common::System::Boot::BootInformationVersion ||
			bootInformation->Size < sizeof(Common::System::Boot::BootInformation))
			return;

		if (Common::System::MemoryManagement::Allocator::SetKernelAllocator(bootInformation) != Common::System::MemoryManagement::AllocatorStatus::Success)
			return;
		if (Kernel::System::Interrupts::InterruptDispatcher::Initialize() != Kernel::System::Interrupts::InterruptStatus::Success)
			return;
#if defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64)
		if (Kernel::System::Interrupts::InterruptArchitecture::Initialize() != Kernel::System::Interrupts::InterruptArchitectureStatus::Success)
			return;
#endif

		Common::Graphics::RenderContext* renderContext = Common::Graphics::RenderContext::Initialize(bootInformation);

		if (renderContext == nullptr || !renderContext->IsInitialized())
			return;
		renderContext->ClearScreen(Common::Graphics::Colour(16, 32, 48));
		renderContext->DrawFilledRectangle(200, 200, 200, 200, 10,
			Common::Graphics::Colours::White, Common::Graphics::Colours::Red);
		renderContext->DrawFilledCircle(renderContext->GetWidth() / 2, renderContext->GetHeight() / 2, 100, Common::Graphics::Colours::Magenta);



		Common::System::Console console;
		if (console.Initialize(renderContext, Common::System::ConsoleColour::Blue, Common::System::ConsoleColour::White) != Common::System::Console::Status::Success)
			return;

		constexpr CHAR8 startupMessage[] = u8"RenderContext, Common PSF1 font, and UTF-8 console ready.\r\n";
		console.WriteUtf8(startupMessage, sizeof(startupMessage) - 1);
		constexpr CHAR8 utf8Message[] = u8"UTF-8 text: caf\xC3\xA9, Greek \xCF\x80";
		console.WriteUtf8(utf8Message, sizeof(utf8Message) - 1);
		constexpr CHAR16 utf16Message[] = u"UTF-16 text: caf\u00E9 and \U0001F642\r\n";
		console.WriteUtf16(utf16Message, (sizeof(utf16Message) / sizeof(CHAR16)) - 1);
		constexpr UINT32 utf32Message[] = { 'U', 'T', 'F', '-', '3', '2', ':', ' ', 0x03C0, ' ', 0x1F642 };
		console.WriteUtf32(utf32Message, sizeof(utf32Message) / sizeof(UINT32));

		UINTN ecamRegionCount = 0;
		const Kernel::IO::Pci::PciEcamStatus pciStatus = Kernel::IO::Pci::PciEcam::DiscoverRegions(
			bootInformation, g_ecamRegions, sizeof(g_ecamRegions) / sizeof(g_ecamRegions[0]), &ecamRegionCount);
		if (pciStatus == Kernel::IO::Pci::PciEcamStatus::Success)
		{
			constexpr CHAR8 pciReadyMessage[] = "\r\nPCIe ECAM host bridges discovered: ";
			console.WriteUtf8(pciReadyMessage, sizeof(pciReadyMessage) - 1);
			WriteDecimal(console, ecamRegionCount);
			UINTN pciDeviceCount = 0;
			const Kernel::IO::Pci::PciEcamStatus enumerationStatus = Kernel::IO::Pci::PciEcam::EnumerateDevices(
				g_ecamRegions, ecamRegionCount, g_pciDevices, sizeof(g_pciDevices) / sizeof(g_pciDevices[0]), &pciDeviceCount);
			constexpr CHAR8 pciCountMessage[] = "; PCI functions: ";
			console.WriteUtf8(pciCountMessage, sizeof(pciCountMessage) - 1);
			WriteDecimal(console, pciDeviceCount);
			UINTN ahciFunctionCount = 0;
			if (enumerationStatus == Kernel::IO::Pci::PciEcamStatus::Success)
				for (UINTN index = 0; index < pciDeviceCount; ++index)
				{
					const auto& device = g_pciDevices[index];
					if (device.ClassCode == 0x01 && device.Subclass == 0x06 && device.ProgrammingInterface == 0x01)
						++ahciFunctionCount;
				}
			constexpr CHAR8 ahciCountMessage[] = "; AHCI functions: ";
			console.WriteUtf8(ahciCountMessage, sizeof(ahciCountMessage) - 1);
			WriteDecimal(console, ahciFunctionCount);
			console.WriteUtf8("\r\n", 2);
		}
		else if (pciStatus == Kernel::IO::Pci::PciEcamStatus::NoHostBridge)
		{
			constexpr CHAR8 noPciHostMessage[] = "\r\nNo PCIe ECAM host bridge described by ACPI or device tree.\r\n";
			console.WriteUtf8(noPciHostMessage, sizeof(noPciHostMessage) - 1);
		}
		else
		{
			constexpr CHAR8 pciDiscoveryFailedMessage[] = "\r\nPCIe ECAM host bridge discovery failed.\r\n";
			console.WriteUtf8(pciDiscoveryFailedMessage, sizeof(pciDiscoveryFailedMessage) - 1);
		}

		const Kernel::IO::BlockIoStatus ahciStatus = Kernel::IO::Drivers::AhciController::Initialize(bootInformation);
		const BOOLEAN useAhci = ahciStatus == Kernel::IO::BlockIoStatus::Success &&
			Kernel::IO::Drivers::AhciController::GetDeviceCount() != 0;
		if (useAhci)
		{
			Kernel::System::Interrupts::InterruptArchitecture::EnableInterrupts();
			if (Kernel::IO::Drivers::AhciController::UsesHardwareInterrupts())
			{
				constexpr CHAR8 ahciIrqMessage[] = "\r\nAHCI PCI MSI hardware interrupts enabled.\r\n";
				console.WriteUtf8(ahciIrqMessage, sizeof(ahciIrqMessage) - 1);
			}
			else
			{
				constexpr CHAR8 ahciPollingMessage[] = "\r\nAHCI MSI unavailable; using polled completion.\r\n";
				console.WriteUtf8(ahciPollingMessage, sizeof(ahciPollingMessage) - 1);
			}
		}
		else
		{
			const Kernel::IO::BlockIoStatus ataStatus = Kernel::IO::Drivers::AtaPioController::Initialize();
			if (ataStatus == Kernel::IO::BlockIoStatus::Unsupported)
			{
				constexpr CHAR8 unsupportedAtaMessage[] = "\r\nATA PIO is not supported on this architecture.\r\n";
				console.WriteUtf8(unsupportedAtaMessage, sizeof(unsupportedAtaMessage) - 1);
				return;
			}
		}
		const UINTN storageDeviceCount = useAhci
			? Kernel::IO::Drivers::AhciController::GetDeviceCount()
			: Kernel::IO::Drivers::AtaPioController::GetDeviceCount();
		if (storageDeviceCount == 0)
		{
			constexpr CHAR8 noDiskMessage[] = "\r\nNo AHCI or ATA PIO block devices found.\r\n";
			console.WriteUtf8(noDiskMessage, sizeof(noDiskMessage) - 1);
			return;
		}

		Kernel::IO::BlockDevice* bootDisk = useAhci
			? Kernel::IO::Drivers::AhciController::GetDevice(0)
			: Kernel::IO::Drivers::AtaPioController::GetDevice(0);
		if (bootDisk == nullptr) return;
		const Kernel::IO::BlockIoStatus readStatus = bootDisk->ReadBlocks(0, 1, g_sectorZero);
		if (readStatus == Kernel::IO::BlockIoStatus::Success)
		{
			if (useAhci)
			{
				constexpr CHAR8 diskReadyMessage[] = "\r\nAHCI DMA block read succeeded; sector 0 signature: ";
				console.WriteUtf8(diskReadyMessage, sizeof(diskReadyMessage) - 1);
			}
			else
			{
				constexpr CHAR8 diskReadyMessage[] = "\r\nATA PIO block read succeeded; sector 0 signature: ";
				console.WriteUtf8(diskReadyMessage, sizeof(diskReadyMessage) - 1);
			}
			if (g_sectorZero[510] == 0x55 && g_sectorZero[511] == 0xAA)
			{
				constexpr CHAR8 validSignatureMessage[] = "0xAA55\r\n";
				console.WriteUtf8(validSignatureMessage, sizeof(validSignatureMessage) - 1);
			}
			else
			{
				constexpr CHAR8 invalidSignatureMessage[] = "not an MBR/VBR signature\r\n";
				console.WriteUtf8(invalidSignatureMessage, sizeof(invalidSignatureMessage) - 1);
			}

			for (UINTN deviceIndex = 0; deviceIndex < storageDeviceCount; ++deviceIndex)
			{
				Kernel::IO::BlockDevice* device = useAhci
					? Kernel::IO::Drivers::AhciController::GetDevice(deviceIndex)
					: Kernel::IO::Drivers::AtaPioController::GetDevice(deviceIndex);
				if (device == nullptr)
					continue;
				Common::System::IO::FileSystems::FAT::FATVolume volume;
				if (Common::System::IO::FileSystems::FAT::FATVolume::MountFirstRecognizedVolume(*device, &volume) != Kernel::IO::BlockIoStatus::Success)
					continue;

				constexpr CHAR8 mountMessage[] = "Mounted read-only filesystem: ";
				console.WriteUtf8(mountMessage, sizeof(mountMessage) - 1);
				const auto fileSystemType = volume.GetType();
				if (fileSystemType == Common::System::IO::FileSystems::FAT::FATType::FAT16)
				{
					constexpr CHAR8 typeMessage[] = "FAT16\r\n";
					console.WriteUtf8(typeMessage, sizeof(typeMessage) - 1);
				}
				else if (fileSystemType == Common::System::IO::FileSystems::FAT::FATType::FAT32)
				{
					constexpr CHAR8 typeMessage[] = "FAT32\r\n";
					console.WriteUtf8(typeMessage, sizeof(typeMessage) - 1);
				}
				else if (fileSystemType == Common::System::IO::FileSystems::FAT::FATType::ExFAT)
				{
					constexpr CHAR8 typeMessage[] = "exFAT\r\n";
					console.WriteUtf8(typeMessage, sizeof(typeMessage) - 1);
				}
			}
		}
		else
		{
			if (useAhci)
			{
				constexpr CHAR8 diskReadFailedMessage[] = "\r\nAHCI DMA block read failed.\r\n";
				console.WriteUtf8(diskReadFailedMessage, sizeof(diskReadFailedMessage) - 1);
			}
			else
			{
				constexpr CHAR8 diskReadFailedMessage[] = "\r\nATA PIO block read failed.\r\n";
				console.WriteUtf8(diskReadFailedMessage, sizeof(diskReadFailedMessage) - 1);
			}
		}
		
	}
}

