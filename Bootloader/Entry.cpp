#include "Entry.h"
#include <ResetType.h>
#include <Protocols/IO/Console/ConsoleColor.h>
#include <Protocols/Graphics/GraphicsOutputProtocol.h>
#include <Protocols/Graphics/GraphicsPixelFormat.h>
#include <Protocols/IO/DevicePathProtocol.h>
#include <System/Environment/Unicode.h>
#include <FileSystem/ESP/ESP_FS_Context.h>
#include <System/MemoryManagement/Allocator.h>
#include <System/MemoryManagement/AllocatorStatus.h>
#include <FileTypes/PE/PE32.h>
#include <EFIConsole.h>
#include <Debugging/Debugger.h>
#include <CRT/CRT_Stubs.h>
#include <System/Environment/KernelErrors.h>
#include <Protocols/IO/Serial/SerialIOProtocol.h>
#if defined(_M_IX86) || defined(_M_X64)
extern "C" unsigned __int64 __readcr3(void);
#pragma intrinsic(__readcr3)
#endif
#include "BootServicesHandoff.h"

namespace Bootloader
{
    namespace
    {
        UINT64 ReadUInt64LittleEndian(const UINT8* bytes)
        {
            UINT64 value = 0;
            for (UINTN index = 0; index < sizeof(value); ++index)
                value |= static_cast<UINT64>(bytes[index]) << (index * 8);
            return value;
        }

        UINT32 ReadUInt32LittleEndian(const UINT8* bytes)
        {
            UINT32 value = 0;
            for (UINTN index = 0; index < sizeof(value); ++index)
                value |= static_cast<UINT32>(bytes[index]) << (index * 8);
            return value;
        }

        Boot::BootDeviceInformation GetBootDeviceInformation(Efi::SystemTable* systemTable,
            Efi::Handle imageHandle, Efi::Handle deviceHandle, Boot::Debugging::Debugger& debug)
        {
            Boot::BootDeviceInformation result{};
            if (systemTable == nullptr || systemTable->BootServices == nullptr || imageHandle == nullptr || deviceHandle == nullptr ||
                systemTable->BootServices->OpenProtocol == nullptr || systemTable->BootServices->CloseProtocol == nullptr)
                return result;

            Efi::DevicePathProtocol* devicePath = nullptr;
            const Efi::Status openStatus = systemTable->BootServices->OpenProtocol(deviceHandle,
                &Efi::DevicePathProtocol_GUID, reinterpret_cast<VOID_PTR_PTR>(&devicePath), imageHandle, nullptr,
                Efi::Services::OpenProtocolGetProtocol);
            if (openStatus != Efi::Status::Success || devicePath == nullptr)
            {
                if (openStatus == Efi::Status::Success)
                    systemTable->BootServices->CloseProtocol(deviceHandle, &Efi::DevicePathProtocol_GUID, imageHandle, nullptr);
                debug.PrintWarningLine(u"SYS device path unavailable; boot-device identity omitted");
                return result;
            }

            constexpr UINT8 mediaDevicePathType = 4;
            constexpr UINT8 hardDriveDevicePathSubType = 1;
            constexpr UINT8 endDevicePathType = 0x7F;
            constexpr UINT8 endEntireDevicePathSubType = 0xFF;
            constexpr UINT8 hardDriveNodeSize = 42;
            constexpr UINT8 mbrSignatureType = 1;
            constexpr UINT8 guidSignatureType = 2;
            BOOLEAN foundEnd = FALSE;
            BOOLEAN malformedPath = FALSE;
            auto* node = devicePath;
            for (UINTN nodeIndex = 0; node != nullptr && nodeIndex < 128; ++nodeIndex)
            {
                const UINT8* nodeBytes = reinterpret_cast<const UINT8*>(node);
                const UINTN nodeAddress = reinterpret_cast<UINTN>(node);
                const UINTN nodeLength = static_cast<UINTN>(nodeBytes[2]) | (static_cast<UINTN>(nodeBytes[3]) << 8);
                if (nodeLength < sizeof(Efi::DevicePathProtocol) || nodeLength > static_cast<UINTN>(-1) - nodeAddress)
                {
                    malformedPath = TRUE;
                    break;
                }

                if (nodeBytes[0] == mediaDevicePathType && nodeBytes[1] == hardDriveDevicePathSubType)
                {
                    if (nodeLength < hardDriveNodeSize)
                    {
                        malformedPath = TRUE;
                        break;
                    }

                    result.PartitionStartLba = ReadUInt64LittleEndian(nodeBytes + 8);
                    result.PartitionSizeLba = ReadUInt64LittleEndian(nodeBytes + 16);
                    if (result.PartitionSizeLba == 0)
                    {
                        malformedPath = TRUE;
                        break;
                    }
                    result.Flags |= static_cast<UINT32>(Boot::BootDeviceFlags::HasPartitionBounds);

                    const UINT8 mbrType = nodeBytes[40];
                    const UINT8 signatureType = nodeBytes[41];
                    if (signatureType == guidSignatureType && mbrType == 2)
                    {
                        const UINT8* signature = nodeBytes + 24;
                        BOOLEAN hasUniqueGuid = FALSE;
                        for (UINTN index = 0; index < 16; ++index)
                            hasUniqueGuid = hasUniqueGuid || signature[index] != 0;
                        result.PartitionUniqueGuid.Data1 = ReadUInt32LittleEndian(signature);
                        result.PartitionUniqueGuid.Data2 = static_cast<UINT16>(signature[4]) |
                            (static_cast<UINT16>(signature[5]) << 8);
                        result.PartitionUniqueGuid.Data3 = static_cast<UINT16>(signature[6]) |
                            (static_cast<UINT16>(signature[7]) << 8);
                        for (UINTN index = 0; index < sizeof(result.PartitionUniqueGuid.Data4); ++index)
                            result.PartitionUniqueGuid.Data4[index] = signature[8 + index];
                        if (hasUniqueGuid)
                            result.Flags |= static_cast<UINT32>(Boot::BootDeviceFlags::HasPartitionUniqueGuid);
                    }
                    else if (signatureType == mbrSignatureType && mbrType == 1)
                    {
                        result.DeviceIdentifier = ReadUInt32LittleEndian(nodeBytes + 24);
                        result.Flags |= static_cast<UINT32>(Boot::BootDeviceFlags::HasDeviceIdentifier);
                    }
                }

                if (nodeBytes[0] == endDevicePathType && nodeBytes[1] == endEntireDevicePathSubType)
                {
                    foundEnd = TRUE;
                    break;
                }
                node = reinterpret_cast<Efi::DevicePathProtocol*>(nodeAddress + nodeLength);
            }

            const Efi::Status closeStatus = systemTable->BootServices->CloseProtocol(deviceHandle,
                &Efi::DevicePathProtocol_GUID, imageHandle, nullptr);
            if (malformedPath || !foundEnd)
            {
                debug.PrintWarningLine(u"SYS device path is malformed; boot-device identity omitted");
                return {};
            }
            if (closeStatus != Efi::Status::Success)
                debug.PrintWarningLine(u"Could not close SYS device-path protocol");
            return result;
        }

        Efi::Status InitializeFramebuffer(Efi::SystemTable* systemTable, Boot::FramebufferInformation* framebuffer)
        {
            if (systemTable == nullptr || systemTable->BootServices == nullptr || framebuffer == nullptr)
                return Efi::Status::InvalidParameter;

            *framebuffer = {};
            auto* services = systemTable->BootServices;
            if (services->LocateProtocol == nullptr || services->FreePool == nullptr)
                return Efi::Status::Unsupported;

            Efi::GraphicsOutputProtocol* graphics = nullptr;
            Efi::Status status = services->LocateProtocol(&Efi::GraphicsOutputProtocol_GUID, nullptr, reinterpret_cast<VOID_PTR_PTR>(&graphics));
            if (status != Efi::Status::Success)
                return status;
            if (graphics == nullptr || graphics->Mode == nullptr || graphics->QueryMode == nullptr || graphics->SetMode == nullptr || graphics->Mode->MaxMode == 0)
                return Efi::Status::Unsupported;

            UINT32 selectedMode = graphics->Mode->MaxMode;
            UINT64 bestArea = 0;
            UINT64 bestWideArea = 0;
            BOOLEAN foundWideMode = FALSE;
            for (UINT32 mode = 0; mode < graphics->Mode->MaxMode; ++mode)
            {
                UINTN informationSize = 0;
                Efi::GraphicsOutputModeInformation* information = nullptr;
                const Efi::Status queryStatus = graphics->QueryMode(graphics, mode, &informationSize, &information);
                if (queryStatus == Efi::Status::Success && information != nullptr && informationSize >= sizeof(*information) &&
                    information->HorizontalResolution != 0 && information->VerticalResolution != 0 &&
                    information->PixelsPerScanLine >= information->HorizontalResolution &&
                    information->PixelFormat <= Efi::PixelBitMask &&
                    (information->PixelFormat != Efi::PixelBitMask ||
                        (information->PixelInformation.RedMask != 0 && information->PixelInformation.GreenMask != 0 &&
                            information->PixelInformation.BlueMask != 0 &&
                            (information->PixelInformation.RedMask & information->PixelInformation.GreenMask) == 0 &&
                            (information->PixelInformation.RedMask & information->PixelInformation.BlueMask) == 0 &&
                            (information->PixelInformation.GreenMask & information->PixelInformation.BlueMask) == 0 &&
                            (information->PixelInformation.ReservedMask & (information->PixelInformation.RedMask |
                                information->PixelInformation.GreenMask | information->PixelInformation.BlueMask)) == 0)))
                {
                    const UINT64 area = static_cast<UINT64>(information->HorizontalResolution) * information->VerticalResolution;
                    const BOOLEAN isWide = static_cast<UINT64>(information->HorizontalResolution) * 9 ==
                        static_cast<UINT64>(information->VerticalResolution) * 16;
                    if (isWide && (!foundWideMode || area > bestWideArea))
                    {
                        selectedMode = mode;
                        bestWideArea = area;
                        foundWideMode = TRUE;
                    }
                    else if (!foundWideMode && area > bestArea)
                    {
                        selectedMode = mode;
                        bestArea = area;
                    }
                }

                if (information != nullptr)
                {
                    status = services->FreePool(information);
                    if (status != Efi::Status::Success)
                        return status;
                }
            }

            if (selectedMode == graphics->Mode->MaxMode)
                return Efi::Status::Unsupported;

            status = graphics->SetMode(graphics, selectedMode);
            if (status != Efi::Status::Success)
                return status;

            const Efi::GraphicsOutputProtocolMode* currentMode = graphics->Mode;
            if (currentMode == nullptr || currentMode->Info == nullptr || currentMode->FrameBufferBase == nullptr ||
                currentMode->FrameBufferSize == 0 || currentMode->Info->HorizontalResolution == 0 ||
                currentMode->Info->VerticalResolution == 0 ||
                currentMode->Info->PixelsPerScanLine < currentMode->Info->HorizontalResolution ||
                currentMode->Info->PixelFormat > Efi::PixelBitMask ||
                (currentMode->Info->PixelFormat == Efi::PixelBitMask &&
                    (currentMode->Info->PixelInformation.RedMask == 0 || currentMode->Info->PixelInformation.GreenMask == 0 ||
                        currentMode->Info->PixelInformation.BlueMask == 0 ||
                        (currentMode->Info->PixelInformation.RedMask & currentMode->Info->PixelInformation.GreenMask) != 0 ||
                        (currentMode->Info->PixelInformation.RedMask & currentMode->Info->PixelInformation.BlueMask) != 0 ||
                        (currentMode->Info->PixelInformation.GreenMask & currentMode->Info->PixelInformation.BlueMask) != 0 ||
                        (currentMode->Info->PixelInformation.ReservedMask & (currentMode->Info->PixelInformation.RedMask |
                            currentMode->Info->PixelInformation.GreenMask | currentMode->Info->PixelInformation.BlueMask)) != 0)))
                return Efi::Status::CompromisedData;

            const UINT64 maximumValue = static_cast<UINT64>(-1);
            const UINT64 pixelsPerScanLine = currentMode->Info->PixelsPerScanLine;
            const UINT64 height = currentMode->Info->VerticalResolution;
            if (height > maximumValue / pixelsPerScanLine ||
                pixelsPerScanLine * height > maximumValue / sizeof(UINT32) ||
                pixelsPerScanLine * height * sizeof(UINT32) > currentMode->FrameBufferSize)
                return Efi::Status::CompromisedData;

            framebuffer->BaseAddress = reinterpret_cast<UINT64>(currentMode->FrameBufferBase);
            framebuffer->Size = currentMode->FrameBufferSize;
            framebuffer->Width = currentMode->Info->HorizontalResolution;
            framebuffer->Height = currentMode->Info->VerticalResolution;
            framebuffer->PixelsPerScanLine = currentMode->Info->PixelsPerScanLine;
            framebuffer->PixelFormat = static_cast<UINT32>(currentMode->Info->PixelFormat);
            if (currentMode->Info->PixelFormat == Efi::PixelBitMask)
            {
                framebuffer->RedMask = currentMode->Info->PixelInformation.RedMask;
                framebuffer->GreenMask = currentMode->Info->PixelInformation.GreenMask;
                framebuffer->BlueMask = currentMode->Info->PixelInformation.BlueMask;
                framebuffer->ReservedMask = currentMode->Info->PixelInformation.ReservedMask;
            }
            return Efi::Status::Success;
        }
    }

    using namespace Boot::FileSystem;
    using namespace Boot::System::Environment;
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



        Boot::FramebufferInformation framebuffer{};
        const Status framebufferStatus = InitializeFramebuffer(sysTbl, &framebuffer);
        if (framebufferStatus == Status::Success)
            PrintInfoLine(sysTbl, u"GOP framebuffer selected");
        else
            PrintWarningLine(sysTbl, u"No usable GOP framebuffer; continuing without graphics: ", framebufferStatus);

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

#if defined(ARM64)
        constexpr MachineTypes expectedMachine = MachineTypes::Arm64;
        constexpr UINT16 expectedOptionalHeaderMagic = 0x020b;
#elif defined(x64)
        constexpr MachineTypes expectedMachine = MachineTypes::Amd64;
        constexpr UINT16 expectedOptionalHeaderMagic = 0x020b;
#elif defined(x86)
        constexpr MachineTypes expectedMachine = MachineTypes::I386;
        constexpr UINT16 expectedOptionalHeaderMagic = 0x010b;
#else
#error "Unsupported bootloader architecture"
#endif
        if (krnlPE.PE32hdr.Machine != expectedMachine || krnlPE.OptHdrCommon.Magic.Value != expectedOptionalHeaderMagic)
            ThrowException(sysTbl, imgHndl, u"Kernel PE architecture does not match the bootloader", Efi::Status::InvalidParameter);

        if (!krnlPE.IsDataBufferValid())
            ThrowException(sysTbl, imgHndl, u"Could Not Map or Relocate Kernel Image", Efi::Status::LoadError);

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

        Status libsStatus = Status::Success;
        ESP::ESP_FS_Context libsFs = ESP::ESP_FS_Context::GetFileSystem(sysTbl, imgHndl, u"LIBS", &libsStatus);
        BOOLEAN libsVolumeOpen = FALSE;
        Boot::FileSystem::FileInfo fontInfo = Boot::FileSystem::Empty_FileInfo;
        if (libsFs == ESP::ESP_FS_Context::EmptyFS)
        {
            if (libsStatus == Status::NotFound)
                debug.PrintWarningLine(u"Optional LIBS volume not present; continuing with SYS-only boot");
            else
            {
                debug.PrintWarningLine(u"Optional LIBS volume lookup failed; continuing without LIBS assets");
                debug.PrintInfoLine(UTF<CHAR16>::ToString(static_cast<UINTN>(libsStatus)));
            }
        }
        else if (!libsFs.OpenVolume())
        {
            debug.PrintWarningLine(u"Could not open optional LIBS volume; continuing without its assets");
            debug.PrintInfoLine(UTF<CHAR16>::ToString(static_cast<UINTN>(libsFs.LastStatus)));
        }
        else
        {
            libsVolumeOpen = TRUE;
            debug.PrintInfoLine(u"Optional LIBS volume detected; looking for boot assets");
            fontInfo = libsFs.GetFileInfo(u"\\Fonts\\ZapV24\\ZapVGA09.psf");
        }

        const auto closeOptionalLibs = [&]()
        {
            if (libsFs != ESP::ESP_FS_Context::EmptyFS)
            {
                libsFs.CloseVolume();
                if (libsFs.LastStatus != Status::Success)
                    debug.PrintWarningLine(u"Could not close optional LIBS volume protocol");
            }
            libsVolumeOpen = FALSE;
        };

        const BOOLEAN fontAvailable = fontInfo != Boot::FileSystem::Empty_FileInfo;
        if (libsVolumeOpen && !fontAvailable && libsFs.LastStatus != Status::NotFound)
        {
            const Status fontStatus = libsFs.LastStatus;
            closeOptionalLibs();
            ThrowException(sysTbl, imgHndl, u"Could Not Locate Kernel Font", fontStatus);
            return fontStatus;
        }

        VOID_PTR fontData = nullptr;
        Boot::BootModule* bootModules = nullptr;
        UINT64 bootModuleCount = 0;
        if (!fontAvailable)
            debug.PrintWarningLine(u"Optional kernel font missing; continuing without graphical text output");
        else if (fontInfo.FileSize == 0 || fontInfo.FileSize > static_cast<UINT64>(static_cast<UINTN>(-1)))
        {
            closeOptionalLibs();
            ThrowException(sysTbl, imgHndl, u"Kernel Font Metadata Is Invalid", Status::CompromisedData);
            return Status::CompromisedData;
        }
        else
        {
            const UINTN fontSize = static_cast<UINTN>(fontInfo.FileSize);
            fontData = alloc->Allocate(fontSize);
            if (fontData == nullptr)
            {
                closeOptionalLibs();
                ThrowException(sysTbl, imgHndl, u"Could Not Allocate Kernel Font Buffer", Status::OutOfResources);
                return Status::OutOfResources;
            }

            Boot::FileSystem::FileHandle fontHandle = libsFs.OpenFile(u"\\Fonts\\ZapV24\\ZapVGA09.psf", &fontInfo, Boot::FileSystem::FileMode::Read, Boot::FileSystem::FileAttribute::ReadOnly);
            if (libsFs.LastStatus != Status::Success || !fontHandle.IsValid())
            {
                const Status fontStatus = libsFs.LastStatus;
                closeOptionalLibs();
                ThrowException(sysTbl, imgHndl, u"Could Not Open Kernel Font", fontStatus);
                return fontStatus;
            }

            UINTN fontBytesRead = fontSize;
            debug.PrintInfoLine(u"Reading kernel font data");
            Status fontReadStatus = fontHandle.Read(&fontBytesRead, fontData);
            fontHandle.Close();
            if (fontReadStatus != Status::Success || fontBytesRead != fontSize)
            {
                debug.PrintErrorLine(u"Could not read complete kernel font data");
                debug.PrintInfoLine(UTF<CHAR16>::ToString(static_cast<UINTN>(fontReadStatus)));
                if (fontReadStatus == Status::Success)
                    fontReadStatus = Status::BadBufferSize;
                closeOptionalLibs();
                ThrowException(sysTbl, imgHndl, u"Could Not Read Kernel Font", fontReadStatus);
                return fontReadStatus;
            }
            debug.PrintInfoLine(u"Kernel font data read");

            bootModules = static_cast<Boot::BootModule*>(alloc->AllocateZeroed(sizeof(Boot::BootModule)));
            if (bootModules == nullptr)
            {
                closeOptionalLibs();
                ThrowException(sysTbl, imgHndl, u"Could Not Allocate Boot Module Descriptor", Status::OutOfResources);
                return Status::OutOfResources;
            }
            bootModules[0].PhysicalAddress = reinterpret_cast<UINT64>(fontData);
            bootModules[0].FileSize = fontSize;
            bootModules[0].AllocationSize = fontSize;
            bootModules[0].Type = Boot::BootModuleType::Font;
            bootModules[0].Flags = Boot::BootModuleFlags::Optional;
            const char fontModuleName[] = "ZapVGA09.psf";
            for (UINTN index = 0; index < sizeof(fontModuleName); ++index)
                bootModules[0].Name[index] = fontModuleName[index];
            bootModuleCount = 1;
        }

        closeOptionalLibs();

        Boot::BootInformation bootInformation{};

        Boot::ReservedRange reservedRanges[1]{};
        reservedRanges[0] = { reinterpret_cast<UINT64>(krnlPE.DataBuffer), krnlPE.SizeOfDataBuffer,
            Boot::ReservedRangeType::KernelImage, Boot::ReservedRangeFlags::PreserveUntilKernelOwns };

        bootInformation.Version = Boot::BootInformationVersion;
        bootInformation.StructureSize = sizeof(bootInformation);
        bootInformation.AcpiRootPointer = Handoff::GetAcpiRootPointer(sysTbl);
        bootInformation.DeviceTreeAddress = Handoff::GetDeviceTreeAddress(sysTbl);
        bootInformation.BootModulesAddress = reinterpret_cast<UINT64>(bootModules);
        bootInformation.BootModuleCount = bootModuleCount;
        bootInformation.ReservedRangesAddress = reinterpret_cast<UINT64>(reservedRanges);
        bootInformation.ReservedRangeCount = sizeof(reservedRanges) / sizeof(reservedRanges[0]);
        bootInformation.Framebuffer = framebuffer;
        bootInformation.BootDevice = GetBootDeviceInformation(sysTbl, imgHndl, sysFs.GetDeviceHandle(), debug);
        bootInformation.KernelImageBase = reinterpret_cast<UINT64>(krnlPE.DataBuffer);
        bootInformation.KernelImageSize = krnlPE.SizeOfDataBuffer;
        bootInformation.KernelEntryPoint = reinterpret_cast<UINT64>(krnlPE.GetEntryPoint());
#if defined(ARM64)
        bootInformation.CpuArchitecture = Boot::Architecture::Arm64;
#elif defined(x64)
        bootInformation.CpuArchitecture = Boot::Architecture::X64;
#elif defined(x86)
        bootInformation.CpuArchitecture = Boot::Architecture::X86;
#endif
        UINT8 stackMarker = 0;
        bootInformation.CurrentStackPointer = reinterpret_cast<UINT64>(&stackMarker);
        bootInformation.Flags = Boot::BootInformationFlags::HasCurrentStackPointer;
#if defined(_M_IX86) || defined(_M_X64)
        bootInformation.PageTableRoot = static_cast<UINT64>(__readcr3()) & ~static_cast<UINT64>(0xFFF);
        if (bootInformation.PageTableRoot != 0)
            bootInformation.Flags = bootInformation.Flags | Boot::BootInformationFlags::HasPageTableRoot;
#endif

        Boot::BootInformation* handoffInformation = nullptr;
        debug.PrintInfoLine(u"Kernel image base");
        debug.PrintInfoLine(UTF<CHAR16>::ToHex(bootInformation.KernelImageBase));
        debug.PrintInfoLine(u"Kernel entry point");
        debug.PrintInfoLine(UTF<CHAR16>::ToHex(bootInformation.KernelEntryPoint));
        debug.PrintInfoLine(u"Exiting UEFI boot services");
        BOOLEAN bootServicesUnavailable = FALSE;
        Status handoffStatus = Handoff::ExitBootServices(imgHndl, sysTbl, bootInformation,
            &bootServicesUnavailable, &handoffInformation);
        if (handoffStatus != Status::Success || handoffInformation == nullptr)
        {
            if (bootServicesUnavailable)
            {
                for (;;)
                {
                }
            }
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

