#include "ELF64.h"
#include <LibCommon/BinaryReader.h>

namespace Kernel::FileTypes::ELF
{
    struct ELFReadContext
    {
        Kernel::FileSystem::FileHandle* Handle;
    };

    static bool ReadELFFileAt(void* context, MyOS::Common::UInt64 offset, void* destination, MyOS::Common::Size size)
    {
        auto* readContext = static_cast<ELFReadContext*>(context);
        if (readContext == nullptr || readContext->Handle == nullptr || !readContext->Handle->IsValid() || size > MAX_UINTN)
            return false;

        auto* handle = readContext->Handle;
        if (handle->SetPosition(offset) != FileSystem::FileStatus::Success)
            return false;
        UINTN bytesRead = static_cast<UINTN>(size);
        return handle->Read(&bytesRead, destination) == FileSystem::FileStatus::Success && bytesRead == size;
    }

    static bool ReadELFAt(Kernel::FileSystem::FileHandle* handle, UINT64 offset, void* destination, UINTN size)
    {
        if (handle == nullptr || !handle->IsValid())
            return false;
        ELFReadContext context{ handle };
        const MyOS::Common::BinaryReader reader(&context, ReadELFFileAt, handle->Size);
        return reader.ReadAt(offset, destination, size);
    }

	ELF64::ELF64(Kernel::FileSystem::FileHandle* handle)
	{
        if (!ReadELFAt(handle, 0, &EntryHeader, sizeof(EntryHeader)))
        {
            return;
        }

        if (EntryHeader.Common.Identity.Class != ELFClass::ELF64 ||
            EntryHeader.Common.Identity.DataType != ELFDataType::LSB ||
            EntryHeader.Version != 1 ||
            EntryHeader.HdrSize != sizeof(ElfHeader64) ||
            (EntryHeader.ProgramHdrEntries != 0 && EntryHeader.ProgramHdrSize != sizeof(ElfProgramHeader64)) ||
            (EntryHeader.SectionHdrEntries != 0 && EntryHeader.SectionHdrSize != sizeof(ElfSectionHeader64)))
        {
            return;
        }

        // Validate ELF identity and supported features
        if (!ValidateMagic(EntryHeader.Common.Identity) ||
            !ValidateClass(EntryHeader.Common.Identity) ||
            !ValidateDataType(EntryHeader.Common.Identity) ||
            !ValidateVersion(EntryHeader.Common.Identity))
        {
            Valid = false;
            return;
        }

        if (!IsSupportedOSABI(EntryHeader.Common.Identity.OSABI))
        {
            Valid = false;
            return;
        }

        if (EntryHeader.ProgramHdrEntries > MAX_UINTN / sizeof(ElfProgramHeader64))
        {
            return;
        }
        ProgHeader = reinterpret_cast<ElfProgramHeader64*>(new ElfProgramHeader64[EntryHeader.ProgramHdrEntries]);
        if (ProgHeader == nullptr)
        {
            Valid = false;
            return;
        }
        if (!ReadELFAt(handle, EntryHeader.ProgramHdrOffset, ProgHeader, sizeof(ElfProgramHeader64) * EntryHeader.ProgramHdrEntries))
        {
            delete[] ProgHeader;
            ProgHeader = nullptr;
            return;
        }

        if (EntryHeader.SectionHdrEntries > MAX_UINTN / sizeof(ElfSectionHeader64))
        {
            delete[] ProgHeader;
            ProgHeader = nullptr;
            return;
        }
        SectHeader = reinterpret_cast<ElfSectionHeader64*>(new ElfSectionHeader64[EntryHeader.SectionHdrEntries]);
        if (SectHeader == nullptr)
        {
            delete[] ProgHeader;
            ProgHeader = nullptr;
            Valid = false;
            return;
        }
        if (!ReadELFAt(handle, EntryHeader.SectionHdrOffset, SectHeader, sizeof(ElfSectionHeader64) * EntryHeader.SectionHdrEntries))
        {
            delete[] ProgHeader;
            delete[] SectHeader;
            ProgHeader = nullptr;
            SectHeader = nullptr;
            return;
        }

        Valid = true;
	}

    ELF64::~ELF64()
    {
        delete[] ProgHeader;
        delete[] SectHeader;
        ProgHeader = nullptr;
        SectHeader = nullptr;
    }
}
