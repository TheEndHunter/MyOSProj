// Kernel.cpp : This file contains the 'KrnlMain' function. Program execution begins and ends there.
//
#include "TypeDefs.h"
#include <System/Boot/BootInformation.h>
#include <Graphics/RenderContext.h>
#include <System/Console.h>
#include <System/MemoryManagement/Allocator.h>
#include <System/IO/Drivers/AtaPio.h>
#include <System/IO/FileSystems/FAT.h>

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

		Kernel::IO::Drivers::AtaPioController::Initialize();
		if (Kernel::IO::Drivers::AtaPioController::GetDeviceCount() == 0)
		{
			constexpr CHAR8 noDiskMessage[] = "\r\nNo ATA PIO block devices found.\r\n";
			console.WriteUtf8(noDiskMessage, sizeof(noDiskMessage) - 1);
			return;
		}

		Kernel::IO::BlockDevice* bootDisk = Kernel::IO::Drivers::AtaPioController::GetDevice(0);
		UINT8 sectorZero[512];
		const Kernel::IO::BlockIoStatus readStatus = bootDisk->ReadBlocks(0, 1, sectorZero);
		if (readStatus == Kernel::IO::BlockIoStatus::Success)
		{
			constexpr CHAR8 diskReadyMessage[] = "\r\nATA PIO block read succeeded; sector 0 signature: ";
			console.WriteUtf8(diskReadyMessage, sizeof(diskReadyMessage) - 1);
			if (sectorZero[510] == 0x55 && sectorZero[511] == 0xAA)
			{
				constexpr CHAR8 validSignatureMessage[] = "0xAA55\r\n";
				console.WriteUtf8(validSignatureMessage, sizeof(validSignatureMessage) - 1);
			}
			else
			{
				constexpr CHAR8 invalidSignatureMessage[] = "not an MBR/VBR signature\r\n";
				console.WriteUtf8(invalidSignatureMessage, sizeof(invalidSignatureMessage) - 1);
			}

			for (UINTN deviceIndex = 0; deviceIndex < Kernel::IO::Drivers::AtaPioController::GetDeviceCount(); ++deviceIndex)
			{
				Kernel::IO::BlockDevice* device = Kernel::IO::Drivers::AtaPioController::GetDevice(deviceIndex);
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
			constexpr CHAR8 diskReadFailedMessage[] = "\r\nATA PIO block read failed.\r\n";
			console.WriteUtf8(diskReadFailedMessage, sizeof(diskReadFailedMessage) - 1);
		}
		
	}
}

