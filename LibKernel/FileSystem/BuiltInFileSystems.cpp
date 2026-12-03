#include <FileSystem/VirtualFileSystem.h>
#include <System/IO/FileSystems/Ext.h>
#include <System/IO/FileSystems/FAT.h>
#include <System/MemoryManagement/Allocator.h>

namespace Kernel::FileSystem
{
	namespace
	{
		using Kernel::IO::BlockIoStatus;
		using Kernel::System::IO::FileSystems::Ext::ExtFileInformation;
		using Kernel::System::IO::FileSystems::Ext::ExtDirectoryEntry;
		using Kernel::System::IO::FileSystems::Ext::ExtVolume;
		using Kernel::System::IO::FileSystems::FAT::FATFileReference;
		using Kernel::System::IO::FileSystems::FAT::FATDirectoryEntryInfo;
		using Kernel::System::IO::FileSystems::FAT::FATVolume;
		using Kernel::System::MemoryManagement::Allocator;

		struct FATMountContext
		{
			Allocator* Memory = nullptr;
			VolumeHandle Volume{};
			FATVolume Filesystem{};
		};

		struct FATFileContext
		{
			Allocator* Memory = nullptr;
			FATMountContext* Mount = nullptr;
			FATFileReference Reference{};
			CHAR16 Name[256]{};
		};

		struct ExtMountContext
		{
			Allocator* Memory = nullptr;
			VolumeHandle Volume{};
			ExtVolume Filesystem{};
		};

		struct ExtFileContext
		{
			Allocator* Memory = nullptr;
			ExtMountContext* Mount = nullptr;
			ExtFileInformation Information{};
		};

		FileStatus ConvertStatus(BlockIoStatus status)
		{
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

		Allocator* GetAllocator()
		{
			Allocator* allocator = Allocator::GetInstance();
			return allocator != nullptr && allocator->IsInitalized() ? allocator : nullptr;
		}

		BlockIoStatus ProbeFAT(const VolumeHandle& volume)
		{
			FATVolume filesystem{};
			if (!volume.IsValid())
				return BlockIoStatus::InvalidParameters;
			return FATVolume::Mount(*volume.Device, volume.FirstBlock, volume.BlockCount, &filesystem);
		}

		FileStatus MountFAT(const VolumeHandle& volume, void** fileSystemContext)
		{
			if (fileSystemContext == nullptr || !volume.IsValid())
				return FileStatus::InvalidParameters;
			*fileSystemContext = nullptr;
			Allocator* allocator = GetAllocator();
			if (allocator == nullptr)
				return FileStatus::NotOpen;
			auto* context = static_cast<FATMountContext*>(allocator->AllocateZeroed(sizeof(FATMountContext)));
			if (context == nullptr)
				return FileStatus::NotEnoughMemory;
			context->Memory = allocator;
			context->Volume = volume;
			const FileStatus status = ConvertStatus(FATVolume::Mount(*volume.Device, volume.FirstBlock,
				volume.BlockCount, &context->Filesystem));
			if (status != FileStatus::Success)
			{
				allocator->Free(context);
				return status;
			}
			*fileSystemContext = context;
			return FileStatus::Success;
		}

		FileStatus EnumerateExt(void* fileSystemContext, const CHAR16* path,
			VfsDirectoryEntry* entries, UINTN capacity, UINTN* count)
		{
			auto* context = static_cast<ExtMountContext*>(fileSystemContext);
			if (context == nullptr || count == nullptr || (capacity != 0 && entries == nullptr) ||
				capacity > MAX_UINTN / sizeof(ExtDirectoryEntry))
				return FileStatus::InvalidParameters;
			*count = 0;
			auto* filesystemEntries = capacity == 0 ? nullptr : static_cast<ExtDirectoryEntry*>(
				context->Memory->AllocateZeroed(capacity * sizeof(ExtDirectoryEntry)));
			if (capacity != 0 && filesystemEntries == nullptr)
				return FileStatus::NotEnoughMemory;
			const BlockIoStatus status = context->Filesystem.Enumerate(path, filesystemEntries, capacity, count);
			if (status == BlockIoStatus::Success || status == BlockIoStatus::BufferTooSmall)
				for (UINTN index = 0; index < *count; ++index)
				{
					entries[index].Info.FileSize = filesystemEntries[index].Information.Size;
					entries[index].Info.Attribute = FileAttribute::ReadOnly;
					if ((filesystemEntries[index].Information.Mode & 0xF000) == 0x4000)
						entries[index].Info.Attribute |= FileAttribute::Directory;
					for (UINTN character = 0; character < sizeof(entries[index].Name) / sizeof(entries[index].Name[0]); ++character)
						entries[index].Name[character] = filesystemEntries[index].Name[character];
				}
			if (filesystemEntries != nullptr)
				context->Memory->Free(filesystemEntries);
			return status == BlockIoStatus::BufferTooSmall ? FileStatus::NotEnoughSpace : ConvertStatus(status);
		}

		FileStatus UnmountFAT(void* fileSystemContext)
		{
			auto* context = static_cast<FATMountContext*>(fileSystemContext);
			if (context == nullptr || context->Memory == nullptr)
				return FileStatus::InvalidParameters;
			context->Memory->Free(context);
			return FileStatus::Success;
		}

		FileStatus OpenFATFile(void* fileSystemContext, const CHAR16* path, FileMode mode,
			FileInfo* information, void** fileContext)
		{
			auto* mount = static_cast<FATMountContext*>(fileSystemContext);
			if (mount == nullptr || path == nullptr || path[0] == 0 || information == nullptr || fileContext == nullptr)
				return FileStatus::InvalidParameters;
			if ((mode & FileMode::Write) != 0 || (mode & FileMode::Create) != 0)
				return FileStatus::ReadOnly;
			*fileContext = nullptr;
			auto* context = static_cast<FATFileContext*>(mount->Memory->AllocateZeroed(sizeof(FATFileContext)));
			if (context == nullptr)
				return FileStatus::NotEnoughMemory;
			context->Memory = mount->Memory;
			context->Mount = mount;
			UINTN nameLength = 0;
			while (path[nameLength] != 0 && nameLength + 1 < sizeof(context->Name) / sizeof(context->Name[0]))
				++nameLength;
			if (path[nameLength] != 0)
			{
				mount->Memory->Free(context);
				return FileStatus::InvalidParameters;
			}
			for (UINTN index = 0; index <= nameLength; ++index)
			{
				context->Name[index] = path[index];
			}
			if (mount->Filesystem.GetType() == Kernel::System::IO::FileSystems::FAT::FATType::ExFAT)
				for (UINTN index = 0; context->Name[index] != 0; ++index)
					if (context->Name[index] == u'/' || context->Name[index] == u'\\')
					{
						mount->Memory->Free(context);
						return FileStatus::Unsupported;
					}
			UINTN bytesRead = 0;
			const BlockIoStatus lookup = mount->Filesystem.ReadRootFileAt(context->Name, 0, 0, nullptr,
				&bytesRead, &context->Reference);
			if (lookup != BlockIoStatus::Success)
			{
				mount->Memory->Free(context);
				return ConvertStatus(lookup);
			}
			information->FileSize = context->Reference.Type == Kernel::System::IO::FileSystems::FAT::FATType::ExFAT
				? context->Reference.ExFatEntry.file_length : context->Reference.FatEntry.file_size;
			information->Attribute = FileAttribute::ReadOnly;
			if (context->Reference.Type == Kernel::System::IO::FileSystems::FAT::FATType::ExFAT)
				information->Attribute |= context->Reference.ExFatEntry.attributes & FileAttribute::ValidAttrib;
			else
				information->Attribute |= context->Reference.FatEntry.attributes & FileAttribute::ValidAttrib;
			*fileContext = context;
			return FileStatus::Success;
		}

		FileStatus ReadFATFile(void* fileSystemContext, void* fileContext, UINT64 offset,
			UINTN requested, UINTN* bytesRead, void* buffer)
		{
			auto* mount = static_cast<FATMountContext*>(fileSystemContext);
			auto* context = static_cast<FATFileContext*>(fileContext);
			if (mount == nullptr || context == nullptr || context->Mount != mount)
				return FileStatus::InvalidParameters;
			return ConvertStatus(mount->Filesystem.ReadRootFileAt(context->Name, offset, requested,
				buffer, bytesRead, &context->Reference));
		}

		FileStatus CloseFATFile(void*, void* fileContext)
		{
			auto* context = static_cast<FATFileContext*>(fileContext);
			if (context == nullptr || context->Memory == nullptr)
				return FileStatus::InvalidParameters;
			context->Memory->Free(context);
			return FileStatus::Success;
		}

		FileStatus FlushFATFile(void* fileSystemContext, void*)
		{
			auto* context = static_cast<FATMountContext*>(fileSystemContext);
			return context == nullptr ? FileStatus::InvalidParameters : ConvertStatus(context->Volume.Flush());
		}

		FileStatus GetFATFileInfo(void* fileSystemContext, const CHAR16* path, FileInfo* information)
		{
			if (path == nullptr || information == nullptr)
				return FileStatus::InvalidParameters;
			UINTN index = 0;
			while (path[index] == u'/' || path[index] == u'\\')
				++index;
			if (path[index] == 0)
			{
				information->FileSize = 0;
				information->Attribute = FileAttribute::ReadOnly | FileAttribute::Directory;
				return FileStatus::Success;
			}
			void* fileContext = nullptr;
			const FileStatus status = OpenFATFile(fileSystemContext, path, FileMode::Read, information, &fileContext);
			if (status == FileStatus::Success)
				CloseFATFile(fileSystemContext, fileContext);
			return status;
		}

		FileStatus EnumerateFAT(void* fileSystemContext, const CHAR16* path,
			VfsDirectoryEntry* entries, UINTN capacity, UINTN* count)
		{
			auto* context = static_cast<FATMountContext*>(fileSystemContext);
			if (context == nullptr || count == nullptr || (capacity != 0 && entries == nullptr) ||
				capacity > MAX_UINTN / sizeof(FATDirectoryEntryInfo))
				return FileStatus::InvalidParameters;
			*count = 0;
			auto* filesystemEntries = capacity == 0 ? nullptr : static_cast<FATDirectoryEntryInfo*>(
				context->Memory->AllocateZeroed(capacity * sizeof(FATDirectoryEntryInfo)));
			if (capacity != 0 && filesystemEntries == nullptr)
				return FileStatus::NotEnoughMemory;
			const BlockIoStatus status = context->Filesystem.EnumerateDirectory(path,
				filesystemEntries, capacity, count);
			if (status == BlockIoStatus::Success || status == BlockIoStatus::BufferTooSmall)
				for (UINTN index = 0; index < *count; ++index)
				{
					entries[index].Info.FileSize = filesystemEntries[index].FileSize;
					entries[index].Info.Attribute = FileAttribute::ReadOnly |
						(filesystemEntries[index].Attributes & FileAttribute::ValidAttrib);
					for (UINTN character = 0; character < sizeof(entries[index].Name) / sizeof(entries[index].Name[0]); ++character)
						entries[index].Name[character] = filesystemEntries[index].Name[character];
				}
			if (filesystemEntries != nullptr)
				context->Memory->Free(filesystemEntries);
			return status == BlockIoStatus::BufferTooSmall ? FileStatus::NotEnoughSpace : ConvertStatus(status);
		}

		BlockIoStatus ProbeExt(const VolumeHandle& volume)
		{
			ExtVolume filesystem{};
			return ExtVolume::Mount(volume, &filesystem);
		}

		FileStatus MountExt(const VolumeHandle& volume, void** fileSystemContext)
		{
			if (fileSystemContext == nullptr || !volume.IsValid())
				return FileStatus::InvalidParameters;
			*fileSystemContext = nullptr;
			Allocator* allocator = GetAllocator();
			if (allocator == nullptr)
				return FileStatus::NotOpen;
			auto* context = static_cast<ExtMountContext*>(allocator->AllocateZeroed(sizeof(ExtMountContext)));
			if (context == nullptr)
				return FileStatus::NotEnoughMemory;
			context->Memory = allocator;
			context->Volume = volume;
			const FileStatus status = ConvertStatus(ExtVolume::Mount(volume, &context->Filesystem));
			if (status != FileStatus::Success)
			{
				allocator->Free(context);
				return status;
			}
			*fileSystemContext = context;
			return FileStatus::Success;
		}

		FileStatus UnmountExt(void* fileSystemContext)
		{
			auto* context = static_cast<ExtMountContext*>(fileSystemContext);
			if (context == nullptr || context->Memory == nullptr)
				return FileStatus::InvalidParameters;
			context->Memory->Free(context);
			return FileStatus::Success;
		}

		FileStatus OpenExtFile(void* fileSystemContext, const CHAR16* path, FileMode mode,
			FileInfo* information, void** fileContext)
		{
			auto* mount = static_cast<ExtMountContext*>(fileSystemContext);
			if (mount == nullptr || path == nullptr || information == nullptr || fileContext == nullptr)
				return FileStatus::InvalidParameters;
			if ((mode & FileMode::Write) != 0 || (mode & FileMode::Create) != 0)
				return FileStatus::ReadOnly;
			*fileContext = nullptr;
			ExtFileInformation fileInformation{};
			const BlockIoStatus lookupStatus = mount->Filesystem.Lookup(path, &fileInformation);
			if (lookupStatus != BlockIoStatus::Success)
				return ConvertStatus(lookupStatus);
			if ((fileInformation.Mode & 0xF000) != 0x8000)
				return FileStatus::Unsupported;
			auto* context = static_cast<ExtFileContext*>(mount->Memory->AllocateZeroed(sizeof(ExtFileContext)));
			if (context == nullptr)
				return FileStatus::NotEnoughMemory;
			context->Memory = mount->Memory;
			context->Mount = mount;
			context->Information = fileInformation;
			information->FileSize = fileInformation.Size;
			information->Attribute = FileAttribute::ReadOnly;
			*fileContext = context;
			return FileStatus::Success;
		}

		FileStatus ReadExtFile(void* fileSystemContext, void* fileContext, UINT64 offset,
			UINTN requested, UINTN* bytesRead, void* buffer)
		{
			auto* mount = static_cast<ExtMountContext*>(fileSystemContext);
			auto* context = static_cast<ExtFileContext*>(fileContext);
			if (mount == nullptr || context == nullptr || context->Mount != mount)
				return FileStatus::InvalidParameters;
			return ConvertStatus(mount->Filesystem.ReadFileAt(context->Information, offset,
				requested, buffer, bytesRead));
		}

		FileStatus CloseExtFile(void*, void* fileContext)
		{
			auto* context = static_cast<ExtFileContext*>(fileContext);
			if (context == nullptr || context->Memory == nullptr)
				return FileStatus::InvalidParameters;
			context->Memory->Free(context);
			return FileStatus::Success;
		}

		FileStatus FlushExtFile(void* fileSystemContext, void*)
		{
			auto* context = static_cast<ExtMountContext*>(fileSystemContext);
			return context == nullptr ? FileStatus::InvalidParameters : ConvertStatus(context->Volume.Flush());
		}

		FileStatus GetExtFileInfo(void* fileSystemContext, const CHAR16* path, FileInfo* information)
		{
			if (information == nullptr)
				return FileStatus::InvalidParameters;
			auto* context = static_cast<ExtMountContext*>(fileSystemContext);
			if (context == nullptr)
				return FileStatus::InvalidParameters;
			ExtFileInformation fileInformation{};
			const BlockIoStatus status = context->Filesystem.Lookup(path, &fileInformation);
			if (status != BlockIoStatus::Success)
				return ConvertStatus(status);
			information->FileSize = fileInformation.Size;
			information->Attribute = FileAttribute::ReadOnly;
			if ((fileInformation.Mode & 0xF000) == 0x4000)
				information->Attribute |= FileAttribute::Directory;
			return FileStatus::Success;
		}

		const CHAR8 FATName[] = u8"FAT";
		const CHAR8 ExtName[] = u8"ext2/3";
		const FileSystemDriver FATDriver = {
			FATName, ProbeFAT, MountFAT, UnmountFAT, OpenFATFile, ReadFATFile,
			nullptr, FlushFATFile, CloseFATFile, nullptr, GetFATFileInfo, EnumerateFAT, nullptr
		};
		const FileSystemDriver ExtDriver = {
			ExtName, ProbeExt, MountExt, UnmountExt, OpenExtFile, ReadExtFile,
			nullptr, FlushExtFile, CloseExtFile, nullptr, GetExtFileInfo, EnumerateExt, nullptr
		};
	}

	FileStatus RegisterBuiltInFileSystems()
	{
		FileStatus status = VirtualFileSystem::RegisterDriver(&FATDriver);
		if (status != FileStatus::Success && status != FileStatus::AlreadyExists)
			return status;
		status = VirtualFileSystem::RegisterDriver(&ExtDriver);
		return status == FileStatus::AlreadyExists ? FileStatus::Success : status;
	}
}
