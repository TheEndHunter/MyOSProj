#include "ELF32.h"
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

	ELF32::ELF32(Kernel::FileSystem::FileHandle* handle)
	{
        if (!ReadELFAt(handle, 0, &EntryHeader, sizeof(EntryHeader)))
        {
            return;
        }

        if (EntryHeader.Common.Identity.Class != ELFClass::ELF32 ||
            EntryHeader.Common.Identity.DataType != ELFDataType::LSB ||
            EntryHeader.Version != 1 ||
            EntryHeader.HdrSize != sizeof(ElfHeader32) ||
            (EntryHeader.ProgramHdrEntries != 0 && EntryHeader.ProgramHdrSize != sizeof(ElfProgramHeader32)) ||
            (EntryHeader.SectionHdrEntries != 0 && EntryHeader.SectionHdrSize != sizeof(ElfSectionHeader32)))
        {
            return;
        }

        // Validate ELF identity and supported features
        if (!ValidateMagic(EntryHeader.Common.Identity) ||
            !ValidateClass(EntryHeader.Common.Identity) ||
            !ValidateDataType(EntryHeader.Common.Identity) ||
            !ValidateVersion(EntryHeader.Common.Identity))
        {
            // Invalid ELF header
            Valid = false;
            return;
        }

        // Optional: enforce known OS ABI if desired
        if (!IsSupportedOSABI(EntryHeader.Common.Identity.OSABI))
        {
            Valid = false;
            return;
        }

        if (EntryHeader.ProgramHdrEntries > MAX_UINTN / sizeof(ElfProgramHeader32))
        {
            return;
        }
        ProgHeader = new ElfProgramHeader32[EntryHeader.ProgramHdrEntries];
        if (ProgHeader == nullptr)
        {
            Valid = false;
            return;
        }
        if (!ReadELFAt(handle, EntryHeader.ProgramHdrOffset, ProgHeader, sizeof(ElfProgramHeader32) * EntryHeader.ProgramHdrEntries))
        {
            delete[] ProgHeader;
            ProgHeader = nullptr;
            return;
        }

        if (EntryHeader.SectionHdrEntries > MAX_UINTN / sizeof(ElfSectionHeader32))
        {
            delete[] ProgHeader;
            ProgHeader = nullptr;
            return;
        }
        SectHeader = new ElfSectionHeader32[EntryHeader.SectionHdrEntries];
        if (SectHeader == nullptr)
        {
            delete[] ProgHeader;
            ProgHeader = nullptr;
            Valid = false;
            return;
        }
        if (!ReadELFAt(handle, EntryHeader.SectionHdrOffset, SectHeader, sizeof(ElfSectionHeader32) * EntryHeader.SectionHdrEntries))
        {
            delete[] ProgHeader;
            delete[] SectHeader;
            ProgHeader = nullptr;
            SectHeader = nullptr;
            return;
        }

        Valid = true;
	}

    ELF32::~ELF32()
    {
        delete[] ProgHeader;
        delete[] SectHeader;
        ProgHeader = nullptr;
        SectHeader = nullptr;
    }
}
