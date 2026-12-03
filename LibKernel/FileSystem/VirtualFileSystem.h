#pragma once

#include <TypeDefs.h>
#include <FileSystem/FileHandle.h>
#include <FileSystem/VolumeHandle.h>

namespace Kernel::FileSystem
{
	struct VfsDirectoryEntry
	{
		FileInfo Info{};
		CHAR16 Name[256]{};
	};

	struct FileSystemDriver
	{
		const CHAR8* Name = nullptr;
		Kernel::IO::BlockIoStatus (*Probe)(const VolumeHandle& volume) = nullptr;
		FileStatus (*Mount)(const VolumeHandle& volume, void** fileSystemContext) = nullptr;
		FileStatus (*Unmount)(void* fileSystemContext) = nullptr;
		FileStatus (*OpenFile)(void* fileSystemContext, const CHAR16* path, FileMode mode,
			FileInfo* information, void** fileContext) = nullptr;
		FileStatus (*ReadAt)(void* fileSystemContext, void* fileContext, UINT64 offset,
			UINTN requested, UINTN* bytesRead, void* buffer) = nullptr;
		FileStatus (*WriteAt)(void* fileSystemContext, void* fileContext, UINT64 offset,
			UINTN requested, UINTN* bytesWritten, const void* buffer) = nullptr;
		FileStatus (*FlushFile)(void* fileSystemContext, void* fileContext) = nullptr;
		FileStatus (*CloseFile)(void* fileSystemContext, void* fileContext) = nullptr;
		FileStatus (*DeleteFile)(void* fileSystemContext, const CHAR16* path) = nullptr;
		FileStatus (*GetFileInfo)(void* fileSystemContext, const CHAR16* path, FileInfo* information) = nullptr;
		FileStatus (*Enumerate)(void* fileSystemContext, const CHAR16* path,
			VfsDirectoryEntry* entries, UINTN capacity, UINTN* count) = nullptr;
		FileStatus (*CreateFile)(void* fileSystemContext, const CHAR16* path,
			UINT64 attributes, FileInfo* information, void** fileContext) = nullptr;
	};

	struct MountedFileSystemContext
	{
		const FileSystemDriver* Driver = nullptr;
		VolumeHandle Volume{};
		void* Context = nullptr;

		BOOLEAN IsMounted() const { return Driver != nullptr && Context != nullptr && Volume.IsValid(); }
	};

	class VirtualFileSystem
	{
	public:
		static FileStatus RegisterDriver(const FileSystemDriver* driver);
		static FileStatus MountVolumeContext(const VolumeHandle& volume, MountedFileSystemContext* context);
		static FileStatus UnmountVolumeContext(MountedFileSystemContext* context);
		static FileStatus MountVolume(const VolumeHandle& volume, const CHAR16* mountPath,
			const CHAR8** mountedDriverName = nullptr);
		static FileStatus UnmountVolume(const CHAR16* mountPath);
		static FileStatus OpenFile(const CHAR16* path, FileMode mode, UINT64 attributes, FileHandle* handle);
		static FileStatus CreateFile(const CHAR16* path, UINT64 attributes, FileHandle* handle);
		static FileStatus GetFileInfo(const CHAR16* path, FileInfo* information);
		static FileStatus Enumerate(const CHAR16* path, VfsDirectoryEntry* entries, UINTN capacity, UINTN* count);
		static FileStatus DeleteFile(const CHAR16* path);
	};

	FileStatus RegisterBuiltInFileSystems();
}
