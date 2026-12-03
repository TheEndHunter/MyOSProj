#pragma once
#include <TypeDefs.h>

namespace Kernel::System::IO::FileSystems::FAT
{
	struct FATDirectoryEntry;
}

namespace Kernel::FileSystem
{
    inline BOOLEAN EqualFileName(const CHAR16* left, const CHAR16* right);

    struct FileTimestamp
    {
        UINT16 Year = 0;
        UINT8 Month = 0;
        UINT8 Day = 0;
        UINT8 Hour = 0;
        UINT8 Minute = 0;
        UINT8 Second = 0;
        UINT32 Nanosecond = 0;

        BOOLEAN operator==(const FileTimestamp& other) const
        {
            return Year == other.Year && Month == other.Month && Day == other.Day && Hour == other.Hour && Minute == other.Minute && Second == other.Second && Nanosecond == other.Nanosecond;
        }
    };

    struct FileInfo
    {
        UINT64 Size = 0;
        UINT64 FileSize = 0;
        UINT64 PhysicalSize = 0;
        FileTimestamp CreateTime{};
        FileTimestamp LastAccessTime{};
        FileTimestamp ModificationTime{};
        UINT64 Attribute = 0;
        const CHAR16* FileName = nullptr;

        static FileInfo Create(const Kernel::System::IO::FileSystems::FAT::FATDirectoryEntry& entry, const CHAR16* fileName);

        BOOLEAN operator==(const FileInfo& file) const
        {
            const BOOLEAN namesEqual = FileName == nullptr
                ? file.FileName == nullptr
                : file.FileName != nullptr && EqualFileName(FileName, file.FileName);
            return namesEqual && Size == file.Size && FileSize == file.FileSize && PhysicalSize == file.PhysicalSize
                && CreateTime == file.CreateTime && LastAccessTime == file.LastAccessTime
                && ModificationTime == file.ModificationTime && Attribute == file.Attribute;
        }

        BOOLEAN operator!=(const FileInfo& file) const
        {
            return !(*this == file);
        }
    };

    inline constinit const FileInfo Empty_FileInfo{};

    inline BOOLEAN EqualFileName(const CHAR16* left, const CHAR16* right)
    {
        if (left == right)
        {
            return TRUE;
        }
        if (left == nullptr || right == nullptr)
        {
            return FALSE;
        }
        for (; *left != 0 && *right != 0; ++left, ++right)
        {
            if (*left != *right)
            {
                return FALSE;
            }
        }
        return *left == *right;
    }
}
