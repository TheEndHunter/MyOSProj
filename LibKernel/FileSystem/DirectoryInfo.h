#pragma once
#include <TypeDefs.h>
#include <FileSystem/FileInfo.h>

namespace Common::FileSystem
{
    struct DirectoryInfo
    {
        UINT64 Size = 0;
        UINT64 FileSize = 0;
        UINT64 PhysicalSize = 0;
        FileTimestamp CreateTime{};
        FileTimestamp LastAccessTime{};
        FileTimestamp ModificationTime{};
        UINT64 Attribute = 0;
        const CHAR16* DirectoryName = nullptr;

        static DirectoryInfo Create(const FileInfo& info);

        BOOLEAN operator==(const DirectoryInfo& right) const
        {
            const BOOLEAN namesEqual = DirectoryName == nullptr
                ? right.DirectoryName == nullptr
                : right.DirectoryName != nullptr && Common::FileSystem::EqualFileName(DirectoryName, right.DirectoryName);
            return namesEqual && Size == right.Size && FileSize == right.FileSize && PhysicalSize == right.PhysicalSize
                && CreateTime == right.CreateTime && LastAccessTime == right.LastAccessTime
                && ModificationTime == right.ModificationTime && Attribute == right.Attribute;
        }

        BOOLEAN operator!=(const DirectoryInfo& right) const
        {
            return !(*this == right);
        }
    };

    inline constinit const DirectoryInfo Empty_DirectoryInfo{};
}
