#include "ESP_FS_Context.h"
#include <System/MemoryManagement/Allocator.h>

namespace Kernel::FileSystem::ESP
{
	namespace
	{
		constexpr UINTN MaxPathLength = 256;
		const CHAR16 RootPath[] = u"\\";

		struct FileReadContext
		{
			const FileSystemDriver* Driver = nullptr;
			void* FileSystemContext = nullptr;
			void* DriverFileContext = nullptr;
			Kernel::System::MemoryManagement::Allocator* Allocator;
			CHAR16 FileName[MaxPathLength]{};
		};

		FileStatus ReadAt(void* opaque, UINT64 offset, UINTN requested, UINTN* bytesRead, void* buffer)
		{
			auto* context = static_cast<FileReadContext*>(opaque);
			if (context == nullptr || context->Driver == nullptr || context->Driver->ReadAt == nullptr ||
				bytesRead == nullptr || (requested != 0 && buffer == nullptr))
				return FileStatus::InvalidParameters;
			*bytesRead = 0;
			return context->Driver->ReadAt(context->FileSystemContext, context->DriverFileContext,
				offset, requested, bytesRead, buffer);
		}

		FileStatus FlushFile(void* opaque)
		{
			auto* context = static_cast<FileReadContext*>(opaque);
			if (context == nullptr || context->Driver == nullptr)
				return FileStatus::InvalidParameters;
			return context->Driver->FlushFile == nullptr ? FileStatus::Unsupported
				: context->Driver->FlushFile(context->FileSystemContext, context->DriverFileContext);
		}

		FileStatus CloseFileContext(void* opaque)
		{
			auto* context = static_cast<FileReadContext*>(opaque);
			if (context == nullptr || context->Allocator == nullptr || context->Driver == nullptr)
				return FileStatus::InvalidParameters;
			const FileStatus status = context->Driver->CloseFile == nullptr ? FileStatus::Success
				: context->Driver->CloseFile(context->FileSystemContext, context->DriverFileContext);
			if (status != FileStatus::Success)
				return status;
			context->Allocator->Free(context);
			return status;
		}

		FileStatus DeleteFileContext(void* opaque)
		{
			auto* context = static_cast<FileReadContext*>(opaque);
			if (context == nullptr || context->Driver == nullptr)
				return FileStatus::InvalidParameters;
			return context->Driver->DeleteFile == nullptr ? FileStatus::Unsupported
				: context->Driver->DeleteFile(context->FileSystemContext, context->FileName);
		}

		const FileOperations ReadOnlyOperations = { ReadAt, nullptr, FlushFile, CloseFileContext, DeleteFileContext };

		BOOLEAN IsEmpty(const CHAR16* text)
		{
			if (text == nullptr)
				return TRUE;
			while (*text != 0)
			{
				if (*text != u' ' && *text != u'\t' && *text != u'\r' && *text != u'\n')
					return FALSE;
				++text;
			}
			return TRUE;
		}

	}

	const ESP_FS_Context ESP_FS_Context::EmptyFS{};

	ESP_FS_Context ESP_FS_Context::GetFileSystem(const VolumeHandle& volume, OUT FileStatus* status)
	{
		ESP_FS_Context result{};
		if (status == nullptr)
			return result;
		*status = RegisterBuiltInFileSystems();
		if (*status != FileStatus::Success)
			return result;
		*status = VirtualFileSystem::MountVolumeContext(volume, &result._fileSystem);
		if (*status != FileStatus::Success)
			return result;
		result._volume = volume;
		return result;
	}

	ESP_FS_Context::ESP_FS_Context(ESP_FS_Context&& other) noexcept
		: LastStatus(other.LastStatus), _volume(other._volume), _fileSystem(other._fileSystem),
		  _isVolumeOpen(other._isVolumeOpen)
	{
		for (UINTN index = 0; index < MaxPathLength; ++index)
			_pathBuffer[index] = other._pathBuffer[index];
		other._fileSystem = MountedFileSystemContext{};
		other._volume = VolumeHandle{};
		other._isVolumeOpen = FALSE;
		other.LastStatus = FileStatus::NotOpen;
	}

	ESP_FS_Context::~ESP_FS_Context()
	{
		if (_fileSystem.IsMounted())
			LastStatus = VirtualFileSystem::UnmountVolumeContext(&_fileSystem);
	}

	ESP_FS_Context ESP_FS_Context::GetFileSystem(Kernel::IO::BlockDevice* device, UINT64 firstBlock, UINT64 blockCount, OUT FileStatus* status)
	{
		return GetFileSystem(VolumeHandle::Create(device, firstBlock, blockCount), status);
	}

	CHAR16* ESP_FS_Context::GetParentDirectory(CHAR16* path)
	{
		if (path == nullptr || path[0] == 0)
			return nullptr;
		CHAR16* lastSeparator = nullptr;
		for (CHAR16* cursor = path; *cursor != 0; ++cursor)
			if (*cursor == DirectorySeparatorChar)
				lastSeparator = cursor;
		if (lastSeparator == nullptr)
			return nullptr;
		if (lastSeparator == path)
			lastSeparator[1] = 0;
		else
			*lastSeparator = 0;
		return path;
	}

	CHAR16* ESP_FS_Context::GetFileName(CHAR16* path)
	{
		if (path == nullptr)
			return nullptr;
		CHAR16* fileName = path;
		for (CHAR16* cursor = path; *cursor != 0; ++cursor)
			if (*cursor == DirectorySeparatorChar)
				fileName = cursor + 1;
		return fileName;
	}

	BOOLEAN ESP_FS_Context::OpenVolume()
	{
		if (!_fileSystem.IsMounted())
		{
			LastStatus = FileStatus::NotOpen;
			return FALSE;
		}
		_isVolumeOpen = TRUE;
		LastStatus = FileStatus::Success;
		return TRUE;
	}

	void ESP_FS_Context::CloseVolume()
	{
		_isVolumeOpen = FALSE;
		LastStatus = FileStatus::Success;
	}

	BOOLEAN ESP_FS_Context::OpenDirectory(const CHAR16* path)
	{
		if (!OpenVolume())
			return FALSE;
		if (IsEmpty(path))
		{
			LastStatus = FileStatus::InvalidParameters;
			return FALSE;
		}
		const FileInfo information = GetFileInfo(path);
		if (LastStatus != FileStatus::Success)
			return FALSE;
		if ((information.Attribute & FileAttribute::Directory) == 0)
		{
			LastStatus = FileStatus::NotFound;
			return FALSE;
		}
		LastStatus = FileStatus::Success;
		return TRUE;
	}

	void ESP_FS_Context::CloseDirectory()
	{
		LastStatus = _fileSystem.IsMounted() ? FileStatus::Success : FileStatus::NotOpen;
	}

	FileHandle ESP_FS_Context::OpenFile(FileInfo* fileInfo, FileMode mode, UINT64 attributes)
	{
		return OpenFile(fileInfo == nullptr ? nullptr : fileInfo->FileName, fileInfo, mode, attributes);
	}

	FileHandle ESP_FS_Context::OpenFile(const CHAR16* path, FileInfo* fileInfo, FileMode mode, UINT64 attributes)
	{
		if (!OpenVolume())
			return Empty_FileHandle;
		if (fileInfo == nullptr || IsEmpty(path) || (mode & FileMode::Read) == 0 || (mode & (FileMode::Write | FileMode::Create)) != 0)
		{
			LastStatus = FileStatus::InvalidParameters;
			return Empty_FileHandle;
		}
		CHAR16* fullPath = GetFullPath(path);
		if (fullPath == nullptr)
			return Empty_FileHandle;
		const CHAR16* name = fullPath;
		while (*name == DirectorySeparatorChar || *name == u'/')
			++name;
		if (*name == 0)
		{
			LastStatus = FileStatus::InvalidParameters;
			return Empty_FileHandle;
		}
		Kernel::System::MemoryManagement::Allocator* allocator = Kernel::System::MemoryManagement::Allocator::GetInstance();
		if (allocator == nullptr || !allocator->IsInitalized())
		{
			LastStatus = FileStatus::NotOpen;
			return Empty_FileHandle;
		}
		auto* context = static_cast<FileReadContext*>(allocator->AllocateZeroed(sizeof(FileReadContext)));
		if (context == nullptr)
		{
			LastStatus = FileStatus::NotEnoughMemory;
			return Empty_FileHandle;
		}
		UINTN nameLength = 0;
		while (name[nameLength] != 0 && nameLength + 1 < MaxPathLength)
			++nameLength;
		if (name[nameLength] != 0)
		{
			allocator->Free(context);
			LastStatus = FileStatus::InvalidParameters;
			return Empty_FileHandle;
		}
		for (UINTN index = 0; index <= nameLength; ++index)
			context->FileName[index] = name[index];
		context->Driver = _fileSystem.Driver;
		context->FileSystemContext = _fileSystem.Context;
		context->Allocator = allocator;
		FileInfo openInfo = *fileInfo;
		const FileStatus openStatus = context->Driver == nullptr || context->Driver->OpenFile == nullptr
			? FileStatus::Unsupported
			: context->Driver->OpenFile(context->FileSystemContext, context->FileName, mode,
				&openInfo, &context->DriverFileContext);
		if (openStatus != FileStatus::Success)
		{
			if (context->DriverFileContext != nullptr && context->Driver != nullptr && context->Driver->CloseFile != nullptr)
				context->Driver->CloseFile(context->FileSystemContext, context->DriverFileContext);
			allocator->Free(context);
			LastStatus = openStatus;
			return Empty_FileHandle;
		}
		openInfo.Size = sizeof(FileInfo);
		openInfo.FileName = context->FileName;
		FileHandle handle{};
		LastStatus = FileHandle::Create(&ReadOnlyOperations, context, &openInfo, mode,
			attributes | openInfo.Attribute, &handle);
		if (LastStatus != FileStatus::Success)
		{
			if (context->Driver->CloseFile != nullptr)
				context->Driver->CloseFile(context->FileSystemContext, context->DriverFileContext);
			allocator->Free(context);
			return Empty_FileHandle;
		}
		return handle;
	}

	FileHandle ESP_FS_Context::CreateFile(const CHAR16*, UINT64)
	{
		LastStatus = FileStatus::Unsupported;
		return Empty_FileHandle;
	}

	BOOLEAN ESP_FS_Context::DeleteFile(FileHandle* handle)
	{
		if (handle == nullptr)
		{
			LastStatus = FileStatus::InvalidParameters;
			return FALSE;
		}
		LastStatus = handle->Delete();
		return LastStatus == FileStatus::Success;
	}

	void ESP_FS_Context::CloseFile(FileHandle& handle)
	{
		LastStatus = handle.Close();
	}

	BOOLEAN ESP_FS_Context::IsRootDirectory() const
	{
		return _fileSystem.IsMounted() ? TRUE : FALSE;
	}

	BOOLEAN ESP_FS_Context::ReturnToRootDirectory()
	{
		LastStatus = _fileSystem.IsMounted() ? FileStatus::Success : FileStatus::NotOpen;
		return LastStatus == FileStatus::Success;
	}

	BOOLEAN ESP_FS_Context::CheckAttribute(const CHAR16* path, UINT64 attribute)
	{
		const FileInfo info = GetFileInfo(path);
		return LastStatus == FileStatus::Success && (info.Attribute & attribute) == attribute;
	}

	BOOLEAN ESP_FS_Context::IsDirectory(const CHAR16* path)
	{
		return DirectoryExists(path);
	}

	BOOLEAN ESP_FS_Context::IsFile(const CHAR16* path)
	{
		return FileExists(path);
	}

	CHAR16* ESP_FS_Context::GetFullPath(const CHAR16* path)
	{
		if (IsEmpty(path))
		{
			LastStatus = FileStatus::InvalidParameters;
			return nullptr;
		}
		UINTN sourceIndex = 0;
		UINTN outputIndex = 0;
		if (path[0] != DirectorySeparatorChar)
			_pathBuffer[outputIndex++] = DirectorySeparatorChar;
		while (path[sourceIndex] != 0 && outputIndex + 1 < MaxPathLength)
			_pathBuffer[outputIndex++] = path[sourceIndex++];
		if (path[sourceIndex] != 0)
		{
			LastStatus = FileStatus::InvalidParameters;
			return nullptr;
		}
		_pathBuffer[outputIndex] = 0;
		LastStatus = FileStatus::Success;
		return _pathBuffer;
	}

	CHAR16* ESP_FS_Context::GetRelativePath(const CHAR16* path)
	{
		CHAR16* fullPath = GetFullPath(path);
		if (fullPath == nullptr)
			return nullptr;
		return fullPath[0] == DirectorySeparatorChar ? fullPath + 1 : fullPath;
	}

	BOOLEAN ESP_FS_Context::DirectoryExists(const CHAR16* path)
	{
		const FileInfo information = GetFileInfo(path);
		return LastStatus == FileStatus::Success && (information.Attribute & FileAttribute::Directory) != 0;
	}

	BOOLEAN ESP_FS_Context::FileExists(const CHAR16* path)
	{
		const FileInfo information = GetFileInfo(path);
		return LastStatus == FileStatus::Success && (information.Attribute & FileAttribute::Directory) == 0;
	}

	VolumeInfo ESP_FS_Context::GetVolumeInfo() const
	{
		return _fileSystem.IsMounted() ? _volume.Info : Empty_VolInfo;
	}

	VolumeLabel ESP_FS_Context::GetVolumeLabel() const
	{
		return GetVolumeInfo().Label;
	}

	DirectoryInfo ESP_FS_Context::GetDirectoryInfo() const
	{
		if (!_fileSystem.IsMounted())
			return Empty_DirectoryInfo;
		DirectoryInfo info{};
		info.Size = sizeof(DirectoryInfo);
		info.Attribute = FileAttribute::Directory;
		info.DirectoryName = RootPath;
		return info;
	}

	DirectoryInfo ESP_FS_Context::GetDirectoryInfo(const CHAR16* path)
	{
		const FileInfo fileInformation = GetFileInfo(path);
		return LastStatus == FileStatus::Success && (fileInformation.Attribute & FileAttribute::Directory) != 0
			? DirectoryInfo::Create(fileInformation) : Empty_DirectoryInfo;
	}

	FileInfo* ESP_FS_Context::EnumerateFiles(OUT UINT64* length)
	{
		if (length != nullptr)
			*length = 0;
		LastStatus = length == nullptr ? FileStatus::InvalidParameters : FileStatus::Unsupported;
		return nullptr;
	}

	FileInfo ESP_FS_Context::GetFileInfo(const CHAR16* path)
	{
		if (IsEmpty(path))
		{
			LastStatus = FileStatus::InvalidParameters;
			return Empty_FileInfo;
		}
		if (!_fileSystem.IsMounted() || _fileSystem.Driver == nullptr)
		{
			LastStatus = FileStatus::NotOpen;
			return Empty_FileInfo;
		}
		CHAR16* fullPath = GetFullPath(path);
		if (fullPath == nullptr)
			return Empty_FileInfo;
		const CHAR16* relativePath = fullPath;
		while (*relativePath == DirectorySeparatorChar || *relativePath == u'/')
			++relativePath;
		FileInfo information{};
		if (_fileSystem.Driver->GetFileInfo == nullptr)
			LastStatus = FileStatus::Unsupported;
		else
			LastStatus = _fileSystem.Driver->GetFileInfo(_fileSystem.Context, relativePath, &information);
		if (LastStatus != FileStatus::Success)
			return Empty_FileInfo;
		information.Size = sizeof(FileInfo);
		information.FileName = path;
		return information;
	}

	BOOLEAN ESP_FS_Context::operator==(const ESP_FS_Context& right) const
	{
		return _volume.Device == right._volume.Device && _volume.FirstBlock == right._volume.FirstBlock
			&& _volume.BlockCount == right._volume.BlockCount && _isVolumeOpen == right._isVolumeOpen;
	}
}