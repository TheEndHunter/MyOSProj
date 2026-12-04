#include <FileSystem/VirtualFileSystem.h>
#include <System/IO/BlockCacheDevice.h>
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
			Kernel::IO::BlockCacheDevice Cache{};
			void* CacheMemory = nullptr;
			void* ExFATUpcaseTable = nullptr;
			VolumeHandle Volume{};
			FATVolume Filesystem{};
		};

		struct FATFileContext
		{
			Allocator* Memory = nullptr;
			FATMountContext* Mount = nullptr;
			FATFileReference Reference{};
		};

		struct ExtMountContext
		{
			Allocator* Memory = nullptr;
			Kernel::IO::BlockCacheDevice Cache{};
			void* CacheMemory = nullptr;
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

		FileStatus CreateCachedVolume(const VolumeHandle& volume, Allocator* allocator,
			Kernel::IO::BlockCacheDevice& cache, void** cacheMemory, VolumeHandle* cachedVolume)
		{
			if (allocator == nullptr || cacheMemory == nullptr || cachedVolume == nullptr || !volume.IsValid())
				return FileStatus::InvalidParameters;
			if (volume.Device->BlockSize == 0 || volume.Device->BlockSize > 4096)
				return FileStatus::Unsupported;

			const UINTN cacheMemorySize = volume.Device->BlockSize * Kernel::IO::BlockCacheDevice::MaximumCachedBlocks;
			*cacheMemory = allocator->AllocateZeroed(cacheMemorySize);
			if (*cacheMemory == nullptr)
				return FileStatus::NotEnoughMemory;

			const BlockIoStatus status = cache.Initialize(*volume.Device, *cacheMemory, cacheMemorySize);
			if (status != BlockIoStatus::Success)
			{
				allocator->Free(*cacheMemory);
				*cacheMemory = nullptr;
				return ConvertStatus(status);
			}

			*cachedVolume = volume;
			cachedVolume->Device = cache.GetDevice();
			return FileStatus::Success;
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
			void* contextMemory = allocator->AllocateZeroed(sizeof(FATMountContext));
			if (contextMemory == nullptr)
				return FileStatus::NotEnoughMemory;
			auto* context = new (contextMemory) FATMountContext{};
			context->Memory = allocator;
			const FileStatus cacheStatus = CreateCachedVolume(volume, allocator, context->Cache,
				&context->CacheMemory, &context->Volume);
			if (cacheStatus != FileStatus::Success)
			{
				allocator->Free(context);
				return cacheStatus;
			}
			const FileStatus status = ConvertStatus(FATVolume::Mount(*context->Volume.Device,
				context->Volume.FirstBlock, context->Volume.BlockCount, &context->Filesystem));
			if (status != FileStatus::Success)
			{
				allocator->Free(context->CacheMemory);
				allocator->Free(context);
				return status;
			}
			if (context->Filesystem.GetType() == Kernel::System::IO::FileSystems::FAT::FATType::ExFAT)
			{
				constexpr UINTN UpcaseEntryCount = 65536;
				context->ExFATUpcaseTable = allocator->AllocateZeroed(UpcaseEntryCount * sizeof(UINT16));
				if (context->ExFATUpcaseTable == nullptr)
				{
					allocator->Free(context->CacheMemory);
					allocator->Free(context);
					return FileStatus::NotEnoughMemory;
				}
				const BlockIoStatus upcaseStatus = context->Filesystem.InitializeExFATUpcaseTable(
					static_cast<UINT16*>(context->ExFATUpcaseTable), UpcaseEntryCount);
				if (upcaseStatus != BlockIoStatus::Success)
				{
					allocator->Free(context->ExFATUpcaseTable);
					allocator->Free(context->CacheMemory);
					allocator->Free(context);
					return ConvertStatus(upcaseStatus);
				}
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
			if (*count > capacity)
			{
				if (filesystemEntries != nullptr)
					context->Memory->Free(filesystemEntries);
				*count = 0;
				return FileStatus::IoError;
			}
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
			if (context->ExFATUpcaseTable != nullptr)
				context->Memory->Free(context->ExFATUpcaseTable);
			context->Memory->Free(context->CacheMemory);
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
			const BlockIoStatus lookup = mount->Filesystem.LookupPath(path, &context->Reference);
			if (lookup != BlockIoStatus::Success)
			{
				mount->Memory->Free(context);
				return ConvertStatus(lookup);
			}
			const BOOLEAN isExFat = context->Reference.Type == Kernel::System::IO::FileSystems::FAT::FATType::ExFAT;
			if ((isExFat && context->Reference.ExFatEntry.is_directory) ||
				(!isExFat && (context->Reference.FatEntry.attributes &
				Kernel::System::IO::FileSystems::FAT::FAT_ATTR_DIRECTORY) != 0))
			{
				mount->Memory->Free(context);
				return FileStatus::InvalidParameters;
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
			if (context->Reference.Type == Kernel::System::IO::FileSystems::FAT::FATType::ExFAT)
				return ConvertStatus(mount->Filesystem.ReadFileAt(context->Reference.ExFatEntry, offset,
					requested, buffer, bytesRead));
			return ConvertStatus(mount->Filesystem.ReadFileAt(context->Reference.FatEntry, offset,
				requested, buffer, bytesRead));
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
			auto* mount = static_cast<FATMountContext*>(fileSystemContext);
			if (mount == nullptr || path == nullptr || information == nullptr)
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
			FATFileReference reference{};
			const BlockIoStatus status = mount->Filesystem.LookupPath(path, &reference);
			if (status != BlockIoStatus::Success)
				return ConvertStatus(status);
			if (reference.Type == Kernel::System::IO::FileSystems::FAT::FATType::ExFAT)
			{
				information->FileSize = reference.ExFatEntry.file_length;
				information->Attribute = FileAttribute::ReadOnly |
					(reference.ExFatEntry.attributes & FileAttribute::ValidAttrib);
			}
			else
			{
				information->FileSize = reference.FatEntry.file_size;
				information->Attribute = FileAttribute::ReadOnly |
					(reference.FatEntry.attributes & FileAttribute::ValidAttrib);
			}
			return FileStatus::Success;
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
			if (*count > capacity)
			{
				if (filesystemEntries != nullptr)
					context->Memory->Free(filesystemEntries);
				*count = 0;
				return FileStatus::IoError;
			}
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
			void* contextMemory = allocator->AllocateZeroed(sizeof(ExtMountContext));
			if (contextMemory == nullptr)
				return FileStatus::NotEnoughMemory;
			auto* context = new (contextMemory) ExtMountContext{};
			context->Memory = allocator;
			const FileStatus cacheStatus = CreateCachedVolume(volume, allocator, context->Cache,
				&context->CacheMemory, &context->Volume);
			if (cacheStatus != FileStatus::Success)
			{
				allocator->Free(context);
				return cacheStatus;
			}
			const FileStatus status = ConvertStatus(ExtVolume::Mount(context->Volume, &context->Filesystem));
			if (status != FileStatus::Success)
			{
				allocator->Free(context->CacheMemory);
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
			context->Memory->Free(context->CacheMemory);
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
		const CHAR8 ExtName[] = u8"ext2/3/4";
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
