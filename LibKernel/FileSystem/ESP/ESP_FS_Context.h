#pragma once
#include <TypeDefs.h>
#include <FileSystem/DirectoryInfo.h>
#include <FileSystem/FileHandle.h>
#include <FileSystem/VolumeHandle.h>
#include <FileSystem/VirtualFileSystem.h>
#include <System/Environment/StringComparisonMode.h>

namespace Kernel::FileSystem::ESP
{
	class ESP_FS_Context
	{
	public:
		static constexpr CHAR16 DirectorySeparatorChar = u'\\';
		static const ESP_FS_Context EmptyFS;

		static ESP_FS_Context GetFileSystem(const VolumeHandle& volume, OUT FileStatus* status);
		static ESP_FS_Context GetFileSystem(Kernel::IO::BlockDevice* device, UINT64 firstBlock, UINT64 blockCount, OUT FileStatus* status);

		static CHAR16* GetParentDirectory(CHAR16* path);
		static CHAR16* GetFileName(CHAR16* path);

		BOOLEAN OpenVolume();
		void CloseVolume();
		BOOLEAN OpenDirectory(const CHAR16* path);
		void CloseDirectory();
		FileHandle OpenFile(FileInfo* fileInfo, FileMode mode, UINT64 attributes);
		FileHandle OpenFile(const CHAR16* path, FileInfo* fileInfo, FileMode mode, UINT64 attributes);
		FileHandle CreateFile(const CHAR16* name, UINT64 attributes);
		BOOLEAN DeleteFile(FileHandle* handle);
		void CloseFile(FileHandle& handle);
		BOOLEAN IsRootDirectory() const;
		BOOLEAN ReturnToRootDirectory();
		BOOLEAN CheckAttribute(const CHAR16* path, UINT64 attribute);
		BOOLEAN IsDirectory(const CHAR16* path);
		BOOLEAN IsFile(const CHAR16* path);
		CHAR16* GetFullPath(const CHAR16* path);
		CHAR16* GetRelativePath(const CHAR16* path);
		BOOLEAN DirectoryExists(const CHAR16* path);
		BOOLEAN FileExists(const CHAR16* path);
		VolumeInfo GetVolumeInfo() const;
		VolumeLabel GetVolumeLabel() const;
		DirectoryInfo GetDirectoryInfo() const;
		DirectoryInfo GetDirectoryInfo(const CHAR16* path);
		// Returns an allocator-owned array; length is the entry count and FileName pointers share the allocation.
		FileInfo* EnumerateFiles(OUT UINT64* length);
		FileInfo GetFileInfo(const CHAR16* path);

		FileStatus LastStatus = FileStatus::NotOpen;
		BOOLEAN operator==(const ESP_FS_Context& right) const;
		BOOLEAN operator!=(const ESP_FS_Context& right) const { return !(*this == right); }
		ESP_FS_Context(const ESP_FS_Context&) = delete;
		ESP_FS_Context& operator=(const ESP_FS_Context&) = delete;
		ESP_FS_Context(ESP_FS_Context&& other) noexcept;
		ESP_FS_Context& operator=(ESP_FS_Context&& other) = delete;
		~ESP_FS_Context();

	private:
		ESP_FS_Context() = default;
		VolumeHandle _volume{};
		MountedFileSystemContext _fileSystem{};
		BOOLEAN _isVolumeOpen = FALSE;
		CHAR16 _pathBuffer[256]{};
	};
}