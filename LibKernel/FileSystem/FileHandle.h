#pragma once
#include <TypeDefs.h>
#include <FileSystem/FileInfo.h>
#include <FileSystem/FileMode.h>
#include <FileSystem/FileAttribute.h>
#include <FileSystem/FileStatus.h>

namespace Kernel::FileSystem
{
    struct FileOperations
    {
        FileStatus (*ReadAt)(void* context, UINT64 offset, UINTN requestedByteCount, UINTN* bytesRead, void* buffer);
        FileStatus (*WriteAt)(void* context, UINT64 offset, UINTN requestedByteCount, UINTN* bytesWritten, const void* buffer);
        FileStatus (*Flush)(void* context);
        FileStatus (*Close)(void* context);
        FileStatus (*Delete)(void* context);
    };

    struct FileHandle
    {
        FileMode Mode = FileMode::Read;
        UINT64 Attributes = 0;
        FileInfo Info{};
        UINT64 Size = 0;
        UINT64 Position = 0;

        constexpr FileHandle() = default;

        static FileStatus Create(const FileOperations* operations, void* context, const FileInfo* info, FileMode mode, UINT64 attributes, FileHandle* result);
        BOOLEAN IsValid() const { return Operations != nullptr; }
        FileStatus Read(UINTN* byteCount, void* buffer);
        FileStatus Read(UINTN byteCount, void* buffer);
        FileStatus Write(UINTN* byteCount, const void* buffer);
        FileStatus Write(UINTN byteCount, const void* buffer);
        FileStatus GetPosition(UINT64* position) const;
        FileStatus SetPosition(UINT64 position);
        FileStatus Flush();
        FileStatus Close();
        FileStatus Delete();

        template<typename Type>
        FileStatus Read(Type* buffer)
        {
            return Read(static_cast<UINTN>(sizeof(Type)), buffer);
        }

        template<typename Type>
        FileStatus Write(const Type* buffer)
        {
            return Write(static_cast<UINTN>(sizeof(Type)), buffer);
        }

        template<typename Type>
        FileStatus Read(Type* buffer, UINTN count)
        {
            return count > MAX_UINTN / sizeof(Type)
                ? FileStatus::InvalidParameters
                : Read(static_cast<UINTN>(sizeof(Type) * count), buffer);
        }

        template<typename Type>
        FileStatus Write(const Type* buffer, UINTN count)
        {
            return count > MAX_UINTN / sizeof(Type)
                ? FileStatus::InvalidParameters
                : Write(static_cast<UINTN>(sizeof(Type) * count), buffer);
        }

        BOOLEAN operator==(const FileHandle& right) const;
        BOOLEAN operator!=(const FileHandle& right) const { return !(*this == right); }

    private:
        const FileOperations* Operations = nullptr;
        void* Context = nullptr;
    };

    inline constinit const FileHandle Empty_FileHandle{};
}