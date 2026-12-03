#include "Entry.h"
#include <ResetType.h>
#include <Protocols/IO/Console/ConsoleColor.h>
#include <Graphics/Colour.h>
#include <System/Environment/Unicode.h>
#include <FileSystem/ESP/ESP_FS_Context.h>
#include <System/MemoryManagement/Allocator.h>
#include <System/MemoryManagement/AllocatorStatus.h>
#include <FileTypes/PE/PE32.h>
#include <Graphics/RenderContext.h>
#include <EFIConsole.h>
#include <Debugging/Debugger.h>
#include <CRT/CRT_Stubs.h>
#include <System/Environment/KernelErrors.h>
#include <Protocols/IO/Serial/SerialIOProtocol.h>
#include "BootServicesHandoff.h"

namespace Bootloader
{
    using namespace Boot::FileSystem;
    using namespace Boot::System::Environment;
    using namespace Boot::Graphics;
    using namespace Boot::FileTypes::PE;
    using namespace Efi;

    typedef void(CDECL*KrnlMain)(const Boot::BootInformation* bootInformation);

    Status ConnectDeviceControllers(SystemTable* systemTable, Handle imageHandle)
    {
        if (systemTable == nullptr || systemTable->BootServices == nullptr || imageHandle == nullptr)
            return Status::InvalidParameter;

        Handle* handles = nullptr;
        UINTN handleCount = 0;
        Status status = systemTable->BootServices->LocateHandleBuffer(
            LocateSearchType::AllHandles, nullptr, nullptr, &handleCount, &handles);
        if (status != Status::Success)
            return status;

        Status firstConnectionError = Status::Success;
        for (UINTN index = 0; index < handleCount; ++index)
        {
            status = systemTable->BootServices->ConnectController(handles[index], nullptr, nullptr, TRUE);
            if (status == Status::Success || status == Status::AlreadyStarted || status == Status::NotFound || status == Status::Unsupported)
                continue;

            if (firstConnectionError == Status::Success)
                firstConnectionError = status;
        }

        if (handles != nullptr)
            systemTable->BootServices->FreePool(handles);
        return firstConnectionError;
    }
    

    extern "C" Status EFIAPI EfiMain(Handle imgHndl, SystemTable* sysTbl)
    {
        // Attempt to write an early diagnostic to any Serial IO protocol (COM) so -serial stdio can capture it
       /* Efi::SerialIOProtocol* serial = nullptr;
        Status serStat = sysTbl->BootServices->LocateProtocol((Efi::Guid*)&Efi::SerialIOProtocolGuid, nullptr, (void**)&serial);
        Status writeStat = Efi::Status::Success;
        if (serStat == Efi::Status::Success && serial != nullptr)
        {
            const CHAR8 testMsg[] = u8"*** EfiMain reached (serial test) ***\r\n";
            UINTN writeSize = sizeof(testMsg) - 1;
            writeStat = serial->Write(serial, &writeSize, (VOID*)testMsg);
        }*/
        Boot::System::MemoryManagement::AllocatorStatus allocatorStatus = Boot::System::MemoryManagement::Allocator::SetEfiAllocator(sysTbl);
        auto* alloc = Boot::System::MemoryManagement::Allocator::GetInstance();
        if (allocatorStatus != Boot::System::MemoryManagement::AllocatorStatus::Success || alloc == nullptr || !alloc->IsInitalized())
        {
            sysTbl->ConOut->OutputString(sysTbl->ConOut, u"Could Not Set EFI Allocator\r\n");
            if (allocatorStatus != Boot::System::MemoryManagement::AllocatorStatus::Success)
            {
                return Boot::System::MemoryManagement::ToEfiStatus(allocatorStatus);
            }
            return Efi::Status::OutOfResources;
        }

        if (CRT_Initialize() != 0)
        {
            PrintLine(sysTbl, u"CRT initialization failed");
           /* if (serial != nullptr)
            {
                const CHAR8 errorMsg[] = u8"*** CRT initialization failed ***\r\n";
                UINTN writeSize = sizeof(errorMsg) - 1;
                serial->Write(serial, &writeSize, (VOID*)errorMsg);
            }*/
            return Efi::Status::LoadError;
        }

       /* if (serStat != Efi::Status::Success)
        {
            PrintWarningLine(sysTbl, u"Serial IO protocol unavailable: ", serStat);
        }
        else if (writeStat != Efi::Status::Success)
        {
            PrintWarningLine(sysTbl, u"Serial Write returned error: ", writeStat);
        }*/

        PrintLine(sysTbl, u"*** EfiMain reached Print***");
        PrintLine(sysTbl, u"***CRT Initialized***");
        UTF<CHAR>();
        UTF<CHAR8>();
        UTF<CHAR16>();

        PrintLine(sysTbl, u"***Allocator Initialized***");

        UINT32 mm = sysTbl->ConOut->Mode->MaxMode;
        UINTN Columns = 0;
        UINTN Rows = 0;
        UINTN bestMode = 0;
        UINT64 bestArea = 0;

        for (UINTN m = 0; m < mm; m++)
        {
            UINTN CurrentC = 0;
            UINTN CurrentR = 0;

            Status queryStat = sysTbl->ConOut->QueryMode(sysTbl->ConOut, m, &CurrentC, &CurrentR);

            if (queryStat == Status::Success)
            {
                // Protect against weird zero values
                if (CurrentC == 0 || CurrentR == 0)
                {
                    continue;
                }

                UINT64 area = (UINT64)CurrentC * (UINT64)CurrentR;
                if (area > bestArea)
                {
                    bestArea = area;
                    Columns = CurrentC;
                    Rows = CurrentR;
                    bestMode = m;
                }
                continue;
            }

            PrintWarningLine(sysTbl, u"Query Mode returned an error: ", queryStat);
        }

        Status conStat = sysTbl->ConOut->SetMode(sysTbl->ConOut, bestMode);

        if (conStat != Status::Success)
		{
            if (conStat != Status::Unsupported)
            {
                ThrowException(sysTbl, imgHndl, u"Could Not Set Console Mode", conStat);
            }
            else
            {
                PrintWarningLine(sysTbl, u"Does not support setting console mode", conStat);
            }
		}
        ClearConIn(sysTbl);
		ClearConOut(sysTbl);


        RenderContext* render = RenderContext::Initialize(sysTbl, imgHndl);
        if (render == nullptr)
        {
            ThrowException(sysTbl, imgHndl, u"Unable to initialize render context", Efi::Status::DeviceError);
        }
        MonitorContext* monitor = render->GetMonitorContext();
        PrintInfoLine(sysTbl, u"Renderer Initalized");

        /*
        * Select highest resolution
        */

        MonitorMode* info = nullptr;

        UINT32 modes = monitor->GetMaxMode();
        UINT32 highestResMode = 0;
        UINT64 maxArea = 0;

        // Define your target aspect ratio (e.g., 16:9)
        const UINT64 targetNum = 16;
        const UINT64 targetDen = 9;

        bool foundExactAspectRatio = false;

        // Pass 1: Look for the highest resolution matching the target aspect ratio
        for (UINT32 i = 0; i < modes; i++)
        {
            info = monitor->GetMode(i);
            if (info == nullptr || info->VerticalResolution == 0) continue;

            UINT64 w = info->HorizontalResolution;
            UINT64 h = info->VerticalResolution;

            // Check aspect ratio using cross-multiplication (w * targetDen == h * targetNum)
            if (w * targetDen == h * targetNum)
            {
                UINT64 area = w * h;
                if (area > maxArea)
                {
                    maxArea = area;
                    highestResMode = i;
                    foundExactAspectRatio = true;
                }
            }
        }

        // Pass 2 (Fallback): If no mode matches the exact aspect ratio, 
        // fall back to finding the absolute highest resolution available.
        if (!foundExactAspectRatio)
        {
            maxArea = 0;
            for (UINT32 i = 0; i < modes; i++)
            {
                info = monitor->GetMode(i);
                if (info == nullptr || info->VerticalResolution == 0) continue;

                UINT64 area = (UINT64)info->HorizontalResolution * (UINT64)info->VerticalResolution;
                if (area > maxArea)
                {
                    maxArea = area;
                    highestResMode = i;
                }
            }
        }

        // Optional: Retrieve final dimensions if needed after the loop
        // info = monitor->GetMode(highestResMode);
        // UINT64 maxH = info->HorizontalResolution;
        // UINT64 maxV = info->VerticalResolution;

        if (!monitor->SetMode(highestResMode))
        {
			ThrowException(sysTbl, imgHndl, u"Could Not Set Highest Resolution Mode", Efi::Status::DeviceError);
        }/*

        PrintInfoLine(sysTbl, u"Highest Resolution Mode Set");
        PrintLine(sysTbl, u"Press any key to continue...");
        WaitForAnyKey(sysTbl);*/
		ClearConOut(sysTbl);

        sysTbl->ConOut->SetCursorPosition(sysTbl->ConOut, 0, 0);

        Boot::Debugging::Debugger debug = Boot::Debugging::Debugger(sysTbl);
        if (debug.GetSerialStatus() == Status::Success)
        {
            debug.PrintInfoLine(u"Serial I/O protocol located");
            if (debug.GetSerialStatus() != Status::Success)
            {
                PrintWarningLine(sysTbl, u"Serial I/O write failed", debug.GetSerialStatus());
            }
        }
        else
        {
            debug.PrintWarningLine(u"Serial I/O protocol unavailable");
        }
        Boot::FileSystem::SetFileSystemDebugger(&debug);
        Boot::FileSystem::ESP::SetESPDebugger(&debug);

        Status connectionStatus = ConnectDeviceControllers(sysTbl, imgHndl);
        if (connectionStatus != Status::Success)
        {
            debug.PrintWarningLine(u"Some device controllers could not be connected");
            debug.PrintInfoLine(UTF<CHAR16>::ToString(static_cast<UINTN>(connectionStatus)));
        }

        UINTN fsCount = ESP::ESP_FS_Context::QueryFSCount(sysTbl, imgHndl);

        if (fsCount == 0)
        {
			ThrowException(sysTbl, imgHndl, u"No File Systems Found", Status::NotFound);
        }

        // Use EFIConsole helpers to print info
        Bootloader::Print(sysTbl, u"Found File Systems: ");
        Bootloader::PrintLine(sysTbl, UTF<CHAR16>::ToString(fsCount));

        Status fsStatus = Status::Success;
        ESP::ESP_FS_Context sysFs = ESP::ESP_FS_Context::GetFileSystem(sysTbl, imgHndl, u"SYS", &fsStatus);

        if (sysFs == ESP::ESP_FS_Context::EmptyFS)
        {
            ThrowException(sysTbl, imgHndl, u"Could Not Locate File System with Label: \"SYS\"", fsStatus);
        }

		PrintInfoLine(sysTbl, u"Got SYS File System");

        debug.PrintInfoLine(u"Opening SYS volume");
        if (!sysFs.OpenVolume())
        {
            debug.PrintErrorLine(u"Could not open SYS volume");
            debug.PrintInfoLine(UTF<CHAR16>::ToString(static_cast<UINTN>(sysFs.LastStatus)));
            ThrowException(sysTbl, imgHndl, u"Could Not Open SYS File System", sysFs.LastStatus);
            return sysFs.LastStatus;
        }

        PrintInfoLine(sysTbl,u"Finding Kernel...");
        debug.PrintInfoLine(u"Locating Kernel.bin on SYS volume");

        Boot::FileSystem::FileInfo kernel = sysFs.GetFileInfo(u"Kernel.bin");

        if (sysFs.LastStatus != Efi::Status::Success)
        {
            debug.PrintErrorLine(u"Could not query Kernel.bin on SYS volume");
            debug.PrintInfoLine(UTF<CHAR16>::ToString(static_cast<UINTN>(sysFs.LastStatus)));
            ThrowException(sysTbl, imgHndl, u"Could Not Locate Kernel ", sysFs.LastStatus);
        }

        debug.PrintInfoLine(u"Kernel.bin metadata loaded");

        if (kernel == Empty_FileInfo)
        {
			ThrowException(sysTbl, imgHndl, u"Kernel Not Found", Efi::Status::NotFound);
        }

        Boot::FileSystem::FileHandle kernelHandle = sysFs.OpenFile(&kernel, Boot::FileSystem::FileMode::Read, kernel.Attribute);

        if (sysFs.LastStatus != Efi::Status::Success)
        {
            ThrowException(sysTbl, imgHndl, u"Could Not Open Kernel", sysFs.LastStatus);
        }

        PE32 krnlPE = PE32(&kernelHandle);

        kernelHandle.Close();

        if (!krnlPE.IsDosHdrValid())
        {
            ThrowException(sysTbl, imgHndl, u"Invalid DOS Header", Efi::Status::InvalidParameter);
        }

        if (!krnlPE.IsPEHdrValid())
        {
            ThrowException(sysTbl, imgHndl, u"Invalid PE Header", Efi::Status::InvalidParameter);
        }

        if (!krnlPE.IsOptHdrValid())
        {
            ThrowException(sysTbl, imgHndl, u"Invalid PE32 Optional Header", Efi::Status::InvalidParameter);
        }

        if (!krnlPE.IsSectionHdrValid())
        {
            PrintErrorLine(sysTbl, u"Invalid PE32 Section Header", Efi::Status::InvalidParameter);
            Print(sysTbl, UTF<CHAR16>::ToString(alloc->LastStatus()), Efi::ConsoleColor::_Error);
            WaitForAnyKey(sysTbl);
            Exit(sysTbl, imgHndl, Boot::System::MemoryManagement::ToEfiStatus(alloc->LastStatus()),0,nullptr);
            //ThrowException(sysTbl, imgHndl, u"Invalid PE32 Section Header", Efi::Status::InvalidParameter);
        }

        if (!krnlPE.IsDataBufferValid())
        {
            ThrowException(sysTbl, imgHndl, u"Could Not Map or Relocate Kernel Image", Efi::Status::LoadError);
        }

        UINTN imgBase;
        if (krnlPE.PE32hdr.Machine == MachineTypes::I386)
        {
            if (krnlPE.OptHdrCommon.Magic.Value == 0x010b)
            {
                imgBase = krnlPE.OptHdr.PE32->ImageBase;
            }
            else if (krnlPE.OptHdrCommon.Magic.Value == 0x020b)
            {
                imgBase = krnlPE.OptHdr.PE32PLUS->ImageBase;
            }
            else
            {
                ThrowException(sysTbl, imgHndl, u"Invalid Magic Value", Efi::Status::InvalidParameter);
            }
        }
        else if (krnlPE.PE32hdr.Machine == MachineTypes::Amd64)
        {
            if (krnlPE.OptHdrCommon.Magic.Value == 0x010b)
            {
                imgBase = krnlPE.OptHdr.PE32->ImageBase;
            }
            else if (krnlPE.OptHdrCommon.Magic.Value == 0x020b)
            {
                imgBase = krnlPE.OptHdr.PE32PLUS->ImageBase;
            }
            else
            {
                ThrowException(sysTbl, imgHndl, u"Invalid Magic Value", Efi::Status::InvalidParameter);
            }
        }
        else
        {
            ThrowException(sysTbl, imgHndl, u"Invalid Machine Type", Efi::Status::InvalidParameter);
        }

		if (!sysFs.IsRootDirectory())
		{
			PrintDebugLine(sysTbl, u"Returning to Root Directory");
			if(!sysFs.ReturnToRootDirectory())
            {
				ThrowException(sysTbl, imgHndl, u"Could Not Return to Root Directory", sysFs.LastStatus);
            }
		}

        ESP::ESP_FS_Context efiFs = ESP::ESP_FS_Context::GetFileSystem(sysTbl, imgHndl, u"EFI", &fsStatus);
        PrintLine(sysTbl, u"Got efiFS");
        if (efiFs == ESP::ESP_FS_Context::EmptyFS)
        {
            ThrowException(sysTbl, imgHndl, u"Could Not Locate File System with Label: \"EFI\"", fsStatus);
        }

		ESP::ESP_FS_Context libFs = ESP::ESP_FS_Context::GetFileSystem(sysTbl, imgHndl, u"LIBS", &fsStatus);
        PrintLine(sysTbl, u"Got libFS");
        if (libFs == ESP::ESP_FS_Context::EmptyFS)
        {
            ThrowException(sysTbl, imgHndl, u"Could Not Locate File System with Label: \"LIBS\"", fsStatus);
        }


		render->ClearScreen(TRUE);
        ClearConOut(sysTbl);
        sysTbl->ConOut->SetCursorPosition(sysTbl->ConOut, 0, 0);

        
        
		/*PrintLine(sysTbl, u"Press Enter to start Kernel...");
        WaitForKey(sysTbl, u'\r');*/

        // Diagnostic: dump first bytes at the computed entry point to help detect loader/mapping issues
        //{
        //    const void* entryPtrConst = krnlPE.GetEntryPoint();
        //    void* entryPtr = const_cast<void*>(entryPtrConst);
        //    UINT8* bytes = (UINT8*)entryPtr;
        //    Bootloader::Print(sysTbl, u"Kernel Entry Point: ");
        //    Bootloader::PrintLine(sysTbl, UTF<CHAR16>::ToHex((UINT64)(UINTN)entryPtr));

        //    const UINTN DUMP_BYTES = 64;
        //    UINTN zeroCount = 0;
        //    for (UINTN off = 0; off < DUMP_BYTES; off += 8)
        //    {
        //        // print address
        //        Print(sysTbl, UTF<CHAR16>::ToHex((UINT64)(UINTN)(bytes + off)));
        //        Print(sysTbl, u": ");

        //        UINT64 chunk = 0;
        //        for (UINTN b = 0; b < 8; ++b)
        //        {
        //            UINTN idx = off + b;
        //            UINT8 v = 0;
        //            // avoid reading past a bogus pointer - try/catch not available; assume readable
        //            v = bytes[idx];
        //            chunk |= ((UINT64)v) << (b * 8);
        //            if (v == 0) zeroCount++;
        //        }

        //        PrintLine(sysTbl, UTF<CHAR16>::ToHex(chunk));
        //    }

        //    if (zeroCount >= DUMP_BYTES)
        //    {
        //        // All zeros in the first region - likely mapped incorrectly
        //        PrintErrorLine(sysTbl, u"Kernel entry region appears to be all zeros; loader may have mapped data incorrectly.", Efi::Status::LoadError);
        //        PrintErrorLine(sysTbl, u"Aborting jump to kernel for safety.", Efi::Status::LoadError);
        //        WaitForAnyKey(sysTbl);
        //        Exit(sysTbl, imgHndl, Efi::Status::LoadError);
        //    }
        //}

        Status serialOnlyStatus = debug.SetSerialOnly();
        if (serialOnlyStatus != Status::Success)
        {
            PrintWarningLine(sysTbl, u"Could not enable serial-only debugger output", serialOnlyStatus);
        }

        if (!libFs.OpenVolume())
        {
            ThrowException(sysTbl, imgHndl, u"Could Not Open LIBS Volume", libFs.LastStatus);
            return libFs.LastStatus;
        }

        Boot::FileSystem::FileInfo fontInfo = libFs.GetFileInfo(u"\\Assets\\Fonts\\ZapV24\\ZapVGA09.psf");
        if (fontInfo == Boot::FileSystem::Empty_FileInfo || fontInfo.FileSize == 0 ||
            fontInfo.FileSize > static_cast<UINT64>(static_cast<UINTN>(-1)))
        {
            ThrowException(sysTbl, imgHndl, u"Could Not Locate Kernel Font", libFs.LastStatus);
            return libFs.LastStatus;
        }

        const UINTN fontSize = static_cast<UINTN>(fontInfo.FileSize);
        VOID_PTR fontData = alloc->Allocate(fontSize);
        if (fontData == nullptr)
        {
            ThrowException(sysTbl, imgHndl, u"Could Not Allocate Kernel Font Buffer", Status::OutOfResources);
            return Status::OutOfResources;
        }

        Boot::FileSystem::FileHandle fontHandle = libFs.OpenFile(u"\\Assets\\Fonts\\ZapV24\\ZapVGA09.psf", &fontInfo, Boot::FileSystem::FileMode::Read, Boot::FileSystem::FileAttribute::ReadOnly);
        if (libFs.LastStatus != Status::Success || !fontHandle.IsValid())
        {
            ThrowException(sysTbl, imgHndl, u"Could Not Open Kernel Font", libFs.LastStatus);
            return libFs.LastStatus;
        }

        UINTN fontBytesRead = fontSize;
        debug.PrintInfoLine(u"Reading kernel font data");
        Status fontReadStatus = fontHandle.Read(&fontBytesRead, fontData);
        fontHandle.Close();
        if (fontReadStatus != Status::Success || fontBytesRead != fontSize)
        {
            debug.PrintErrorLine(u"Could not read complete kernel font data");
            debug.PrintInfoLine(UTF<CHAR16>::ToString(static_cast<UINTN>(fontReadStatus)));
            ThrowException(sysTbl, imgHndl, u"Could Not Read Kernel Font", fontReadStatus);
            return fontReadStatus;
        }
        debug.PrintInfoLine(u"Kernel font data read");

        Boot::BootInformation bootInformation{};
        bootInformation.Version = Boot::BootInformationVersion;
        bootInformation.Size = sizeof(bootInformation);
        bootInformation.AcpiRootPointer = Handoff::GetAcpiRootPointer(sysTbl);
        bootInformation.DeviceTreeAddress = Handoff::GetDeviceTreeAddress(sysTbl);
        bootInformation.FontData = static_cast<const UINT8*>(fontData);
        bootInformation.FontSize = fontSize;
        bootInformation.Framebuffer.BaseAddress = reinterpret_cast<UINT64>(monitor->GetFrameBuffer());
        bootInformation.Framebuffer.Size = monitor->GetFrameBufferSize();
        bootInformation.Framebuffer.Width = monitor->GetHorizontalResolution();
        bootInformation.Framebuffer.Height = monitor->GetVerticalResolution();
        bootInformation.Framebuffer.PixelsPerScanLine = monitor->GetPixelsPerScanLine();
        bootInformation.Framebuffer.PixelFormat = static_cast<UINT32>(monitor->GetPixelFormat());
        const Boot::Graphics::PixelBitMask pixelBitMask = monitor->GetPixelBitMask();
        bootInformation.Framebuffer.RedMask = pixelBitMask.RedMask;
        bootInformation.Framebuffer.GreenMask = pixelBitMask.GreenMask;
        bootInformation.Framebuffer.BlueMask = pixelBitMask.BlueMask;
        bootInformation.Framebuffer.ReservedMask = pixelBitMask.AlphaMask;
        bootInformation.KernelImageBase = reinterpret_cast<UINT64>(krnlPE.DataBuffer);
        bootInformation.KernelImageSize = krnlPE.SizeOfDataBuffer;
        bootInformation.KernelEntryPoint = reinterpret_cast<UINT64>(krnlPE.GetEntryPoint());

        Boot::BootInformation* handoffInformation = nullptr;
        debug.PrintInfoLine(u"Kernel image base");
        debug.PrintInfoLine(UTF<CHAR16>::ToHex(bootInformation.KernelImageBase));
        debug.PrintInfoLine(u"Kernel entry point");
        debug.PrintInfoLine(UTF<CHAR16>::ToHex(bootInformation.KernelEntryPoint));
        debug.PrintInfoLine(u"Exiting UEFI boot services");
        Status handoffStatus = Handoff::ExitBootServices(imgHndl, sysTbl, bootInformation, &handoffInformation);
        if (handoffStatus != Status::Success || handoffInformation == nullptr)
        {
            if (handoffStatus == Status::Success)
                handoffStatus = Status::LoadError;
            ThrowException(sysTbl, imgHndl, u"Could Not Exit Boot Services", handoffStatus);
            return handoffStatus;
        }

        auto main = reinterpret_cast<KrnlMain>(handoffInformation->KernelEntryPoint);
        main(handoffInformation);
        for (;;)
        {
        }
    }
}

