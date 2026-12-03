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
			Kernel::System::IO::FileSystems::FAT::FATVolume* Volume;
			Kernel::IO::BlockDevice* Device;
			Kernel::System::MemoryManagement::Allocator* Allocator;
			UINT64 FileSize;
			CHAR16 FileName[MaxPathLength];
		};

		FileStatus ConvertStatus(Kernel::IO::BlockIoStatus status)
		{
			using Kernel::IO::BlockIoStatus;
			switch (status)
			{
			case BlockIoStatus::Success: return FileStatus::Success;
			case BlockIoStatus::NotFound: return FileStatus::NotFound;
			case BlockIoStatus::ReadOnly: return FileStatus::ReadOnly;
			case BlockIoStatus::InvalidParameters: return FileStatus::InvalidParameters;
			case BlockIoStatus::Unsupported: return FileStatus::Unsupported;
			case BlockIoStatus::NotReady: return FileStatus::NotOpen;
			default: return FileStatus::IoError;
			}
		}

		FileStatus ReadAt(void* opaque, UINT64 offset, UINTN requested, UINTN* bytesRead, void* buffer)
		{
			auto* context = static_cast<FileReadContext*>(opaque);
			if (context == nullptr || bytesRead == nullptr || (requested != 0 && buffer == nullptr))
				return FileStatus::InvalidParameters;
			*bytesRead = 0;
			if (offset >= context->FileSize || requested == 0)
				return FileStatus::Success;
			if (context->FileSize > MAX_UINTN)
				return FileStatus::Unsupported;

			void* fileBuffer = context->Allocator->Allocate(static_cast<UINTN>(context->FileSize));
			if (fileBuffer == nullptr)
				return FileStatus::NotEnoughMemory;
			UINTN fileBytesRead = 0;
			const Kernel::IO::BlockIoStatus readStatus = context->Volume->ReadRootFile(context->FileName,
				static_cast<UINTN>(context->FileSize), fileBuffer, &fileBytesRead);
			if (readStatus != Kernel::IO::BlockIoStatus::Success || fileBytesRead != context->FileSize)
			{
				context->Allocator->Free(fileBuffer);
				return readStatus == Kernel::IO::BlockIoStatus::Success ? FileStatus::IoError : ConvertStatus(readStatus);
			}

			UINT64 available = context->FileSize - offset;
			UINTN bytesToCopy = requested;
			if (available < bytesToCopy)
				bytesToCopy = static_cast<UINTN>(available);
			const UINT8* source = static_cast<const UINT8*>(fileBuffer) + static_cast<UINTN>(offset);
			UINT8* destination = static_cast<UINT8*>(buffer);
			for (UINTN index = 0; index < bytesToCopy; ++index)
				destination[index] = source[index];
			*bytesRead = bytesToCopy;
			context->Allocator->Free(fileBuffer);
			return FileStatus::Success;
		}

		FileStatus FlushFile(void* opaque)
		{
			auto* context = static_cast<FileReadContext*>(opaque);
			return context == nullptr || context->Device == nullptr
				? FileStatus::InvalidParameters : ConvertStatus(context->Device->Flush());
		}

		FileStatus CloseFileContext(void* opaque)
		{
			auto* context = static_cast<FileReadContext*>(opaque);
			if (context == nullptr || context->Allocator == nullptr)
				return FileStatus::InvalidParameters;
			context->Allocator->Free(context);
			return FileStatus::Success;
		}

		FileStatus DeleteFileContext(void*)
		{
			return FileStatus::Unsupported;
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

		BOOLEAN IsRootPath(const CHAR16* path)
		{
			if (path == nullptr || path[0] == 0)
				return FALSE;
			for (UINTN index = 0; path[index] != 0; ++index)
				if (path[index] != ESP_FS_Context::DirectorySeparatorChar)
					return FALSE;
			return TRUE;
		}
	}

	const ESP_FS_Context ESP_FS_Context::EmptyFS{};

	ESP_FS_Context ESP_FS_Context::GetFileSystem(const VolumeHandle& volume, OUT FileStatus* status)
	{
		ESP_FS_Context result{};
		if (status == nullptr)
			return result;
		*status = ConvertStatus(volume.Mount(&result._fatVolume));
		if (*status != FileStatus::Success)
			return EmptyFS;
		result._volume = volume;
		return result;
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
		if (!_fatVolume.IsMounted())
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
		if (!IsRootPath(path))
		{
			LastStatus = FileStatus::Unsupported;
			return FALSE;
		}
		LastStatus = FileStatus::Success;
		return TRUE;
	}

	void ESP_FS_Context::CloseDirectory()
	{
		LastStatus = _fatVolume.IsMounted() ? FileStatus::Success : FileStatus::NotOpen;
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
		const CHAR16* name = fullPath[0] == DirectorySeparatorChar ? fullPath + 1 : fullPath;
		if (*name == 0)
		{
			LastStatus = FileStatus::InvalidParameters;
			return Empty_FileHandle;
		}
		for (const CHAR16* cursor = name; *cursor != 0; ++cursor)
			if (*cursor == DirectorySeparatorChar)
			{
				LastStatus = FileStatus::Unsupported;
				return Empty_FileHandle;
			}
		if (fileInfo->FileSize > MAX_UINTN)
		{
			LastStatus = FileStatus::Unsupported;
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
		context->Volume = &_fatVolume;
		context->Device = _volume.Device;
		context->Allocator = allocator;
		context->FileSize = fileInfo->FileSize;
		FileInfo openInfo = *fileInfo;
		openInfo.FileName = context->FileName;
		FileHandle handle{};
		LastStatus = FileHandle::Create(&ReadOnlyOperations, context, &openInfo, mode,
			attributes | fileInfo->Attribute, &handle);
		if (LastStatus != FileStatus::Success)
		{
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
		return _fatVolume.IsMounted() ? TRUE : FALSE;
	}

	BOOLEAN ESP_FS_Context::ReturnToRootDirectory()
	{
		LastStatus = _fatVolume.IsMounted() ? FileStatus::Success : FileStatus::NotOpen;
		return LastStatus == FileStatus::Success;
	}

	BOOLEAN ESP_FS_Context::CheckAttribute(const CHAR16* path, UINT64 attribute)
	{
		const DirectoryInfo info = GetDirectoryInfo(path);
		return (info.Attribute & attribute) == attribute;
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
		if (!IsEmpty(path) && IsRootPath(path) && _fatVolume.IsMounted())
		{
			LastStatus = FileStatus::Success;
			return TRUE;
		}
		LastStatus = _fatVolume.IsMounted() ? FileStatus::NotFound : FileStatus::NotOpen;
		return FALSE;
	}

	BOOLEAN ESP_FS_Context::FileExists(const CHAR16* path)
	{
		if (IsEmpty(path) || !_fatVolume.IsMounted())
		{
			LastStatus = _fatVolume.IsMounted() ? FileStatus::InvalidParameters : FileStatus::NotOpen;
			return FALSE;
		}
		CHAR16* fullPath = GetFullPath(path);
		if (fullPath == nullptr)
			return FALSE;
		const CHAR16* name = fullPath + 1;
		for (const CHAR16* cursor = name; *cursor != 0; ++cursor)
			if (*cursor == DirectorySeparatorChar)
			{
				LastStatus = FileStatus::Unsupported;
				return FALSE;
			}
		UINTN bytesRead = 0;
		const Kernel::IO::BlockIoStatus status = _fatVolume.ReadRootFile(name, 0, nullptr, &bytesRead);
		LastStatus = status == Kernel::IO::BlockIoStatus::OutOfRange ? FileStatus::Success : ConvertStatus(status);
		return status == Kernel::IO::BlockIoStatus::Success || status == Kernel::IO::BlockIoStatus::OutOfRange;
	}

	VolumeInfo ESP_FS_Context::GetVolumeInfo() const
	{
		return _fatVolume.IsMounted() ? _volume.Info : Empty_VolInfo;
	}

	VolumeLabel ESP_FS_Context::GetVolumeLabel() const
	{
		return GetVolumeInfo().Label;
	}

	DirectoryInfo ESP_FS_Context::GetDirectoryInfo() const
	{
		if (!_fatVolume.IsMounted())
			return Empty_DirectoryInfo;
		DirectoryInfo info{};
		info.Size = sizeof(DirectoryInfo);
		info.Attribute = FileAttribute::Directory;
		info.DirectoryName = RootPath;
		return info;
	}

	DirectoryInfo ESP_FS_Context::GetDirectoryInfo(const CHAR16* path)
	{
		if (DirectoryExists(path))
			return GetDirectoryInfo();
		return Empty_DirectoryInfo;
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
		LastStatus = IsEmpty(path) ? FileStatus::InvalidParameters : FileStatus::Unsupported;
		return Empty_FileInfo;
	}

	BOOLEAN ESP_FS_Context::operator==(const ESP_FS_Context& right) const
	{
		return _volume.Device == right._volume.Device && _volume.FirstBlock == right._volume.FirstBlock
			&& _volume.BlockCount == right._volume.BlockCount && _isVolumeOpen == right._isVolumeOpen;
	}
}