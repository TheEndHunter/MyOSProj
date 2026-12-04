#include "VirtualFileSystem.h"
#include <System/MemoryManagement/Allocator.h>
#include <System/Synchronization/SpinLock.h>

namespace Kernel::FileSystem
{
	namespace
	{
		constexpr UINTN MaximumDrivers = 8;
		constexpr UINTN MaximumMounts = 32;
		constexpr UINTN MaximumPathLength = 256;

		struct MountedVolume
		{
			const FileSystemDriver* Driver = nullptr;
			VolumeHandle Volume{};
			void* Context = nullptr;
			UINTN OpenHandles = 0;
			BOOLEAN Active = FALSE;
			BOOLEAN Unmounting = FALSE;
			CHAR16 Path[MaximumPathLength]{};
		};

		struct VfsFileContext
		{
			Kernel::System::MemoryManagement::Allocator* Allocator = nullptr;
			MountedVolume* Mount = nullptr;
			void* DriverContext = nullptr;
			CHAR16 Path[MaximumPathLength]{};
			CHAR16 RelativePath[MaximumPathLength]{};
		};

		const FileSystemDriver* Drivers[MaximumDrivers]{};
		MountedVolume Mounts[MaximumMounts]{};
		Kernel::System::Synchronization::SpinLock VfsLock{};

		BOOLEAN IsSeparator(CHAR16 character)
		{
			return character == u'/' || character == u'\\';
		}

		FileStatus NormalizePath(const CHAR16* path, CHAR16 output[MaximumPathLength])
		{
			if (path == nullptr || !IsSeparator(path[0]))
				return FileStatus::InvalidParameters;
			UINTN inputIndex = 0;
			UINTN outputIndex = 0;
			output[outputIndex++] = u'\\';
			while (IsSeparator(path[inputIndex]))
				++inputIndex;
			while (path[inputIndex] != 0)
			{
				UINTN componentStart = inputIndex;
				while (path[inputIndex] != 0 && !IsSeparator(path[inputIndex]))
				{
					if (outputIndex >= MaximumPathLength - 1)
						return FileStatus::InvalidParameters;
					++inputIndex;
				}
				const UINTN componentLength = inputIndex - componentStart;
				if (componentLength == 2 && path[componentStart] == u'.' && path[componentStart + 1] == u'.')
					return FileStatus::AccessDenied;
				if (!(componentLength == 1 && path[componentStart] == u'.') && componentLength != 0)
				{
					const UINTN separatorLength = outputIndex > 1 ? 1 : 0;
					if (componentLength + separatorLength >= MaximumPathLength - outputIndex)
						return FileStatus::InvalidParameters;
					if (separatorLength != 0)
						output[outputIndex++] = u'\\';
					for (UINTN index = 0; index < componentLength; ++index)
					{
						CHAR16 character = path[componentStart + index];
						output[outputIndex++] = IsSeparator(character) ? u'\\' : character;
					}
				}
				while (IsSeparator(path[inputIndex]))
					++inputIndex;
			}
			output[outputIndex] = 0;
			return FileStatus::Success;
		}

		BOOLEAN EqualPath(const CHAR16* left, const CHAR16* right)
		{
			return Kernel::FileSystem::EqualFileName(left, right);
		}

		BOOLEAN IsPathPrefix(const CHAR16* prefix, const CHAR16* path)
		{
			UINTN index = 0;
			while (prefix[index] != 0 && prefix[index] == path[index])
				++index;
			if (prefix[index] != 0)
				return FALSE;
			return index == 1 || path[index] == 0 || path[index] == u'\\';
		}

		MountedVolume* AcquireMount(const CHAR16* normalizedPath, const CHAR16** relativePath)
		{
			MountedVolume* best = nullptr;
			UINTN bestLength = 0;
			Kernel::System::Synchronization::ScopedLock lock(VfsLock);
			for (UINTN index = 0; index < MaximumMounts; ++index)
			{
				MountedVolume& mount = Mounts[index];
				if (!mount.Active || mount.Unmounting || !IsPathPrefix(mount.Path, normalizedPath))
					continue;
				UINTN pathLength = 0;
				while (mount.Path[pathLength] != 0)
					++pathLength;
				if (best == nullptr || pathLength > bestLength)
				{
					best = &mount;
					bestLength = pathLength;
				}
			}
			if (best == nullptr || best->OpenHandles == MAX_UINTN)
				return nullptr;
			++best->OpenHandles;
			*relativePath = normalizedPath + bestLength;
			if (**relativePath == u'\\')
				++*relativePath;
			return best;
		}

		void ReleaseMount(MountedVolume* mount)
		{
			if (mount == nullptr)
				return;
			Kernel::System::Synchronization::ScopedLock lock(VfsLock);
			if (mount->OpenHandles != 0)
				--mount->OpenHandles;
		}

		FileStatus ReadAt(void* opaque, UINT64 offset, UINTN requested, UINTN* bytesRead, void* buffer)
		{
			auto* context = static_cast<VfsFileContext*>(opaque);
			if (context == nullptr || context->Mount == nullptr || bytesRead == nullptr ||
				(requested != 0 && buffer == nullptr))
				return FileStatus::InvalidParameters;
			*bytesRead = 0;
			const FileSystemDriver* driver = context->Mount->Driver;
			if (driver->ReadAt == nullptr)
				return FileStatus::Unsupported;
			const FileStatus status = driver->ReadAt(context->Mount->Context, context->DriverContext,
				offset, requested, bytesRead, buffer);
			if (*bytesRead > requested)
			{
				*bytesRead = 0;
				return FileStatus::IoError;
			}
			return status;
		}

		FileStatus WriteAt(void* opaque, UINT64 offset, UINTN requested, UINTN* bytesWritten, const void* buffer)
		{
			auto* context = static_cast<VfsFileContext*>(opaque);
			if (context == nullptr || context->Mount == nullptr || bytesWritten == nullptr ||
				(requested != 0 && buffer == nullptr))
				return FileStatus::InvalidParameters;
			*bytesWritten = 0;
			const FileSystemDriver* driver = context->Mount->Driver;
			if (driver->WriteAt == nullptr)
				return FileStatus::Unsupported;
			const FileStatus status = driver->WriteAt(context->Mount->Context, context->DriverContext,
				offset, requested, bytesWritten, buffer);
			if (*bytesWritten > requested)
			{
				*bytesWritten = 0;
				return FileStatus::IoError;
			}
			return status;
		}

		FileStatus FlushFile(void* opaque)
		{
			auto* context = static_cast<VfsFileContext*>(opaque);
			if (context == nullptr || context->Mount == nullptr)
				return FileStatus::InvalidParameters;
			const FileSystemDriver* driver = context->Mount->Driver;
			return driver->FlushFile == nullptr ? FileStatus::Unsupported
				: driver->FlushFile(context->Mount->Context, context->DriverContext);
		}

		FileStatus CloseFile(void* opaque)
		{
			auto* context = static_cast<VfsFileContext*>(opaque);
			if (context == nullptr || context->Mount == nullptr || context->Allocator == nullptr)
				return FileStatus::InvalidParameters;
			const FileSystemDriver* driver = context->Mount->Driver;
			const FileStatus status = driver->CloseFile == nullptr ? FileStatus::Success
				: driver->CloseFile(context->Mount->Context, context->DriverContext);
			if (status != FileStatus::Success)
				return status;
			ReleaseMount(context->Mount);
			context->Allocator->Free(context);
			return FileStatus::Success;
		}

		FileStatus DeleteOpenFile(void* opaque)
		{
			auto* context = static_cast<VfsFileContext*>(opaque);
			if (context == nullptr || context->Mount == nullptr)
				return FileStatus::InvalidParameters;
			const FileSystemDriver* driver = context->Mount->Driver;
			return driver->DeleteFile == nullptr ? FileStatus::Unsupported
				: driver->DeleteFile(context->Mount->Context, context->RelativePath);
		}

		const FileOperations VfsFileOperations = { ReadAt, WriteAt, FlushFile, CloseFile, DeleteOpenFile };

		FileStatus CreateHandle(MountedVolume* mount, const CHAR16* normalizedPath, const CHAR16* relativePath,
			FileMode mode, UINT64 attributes, BOOLEAN create, FileHandle* handle)
		{
			auto* allocator = Kernel::System::MemoryManagement::Allocator::GetInstance();
			if (allocator == nullptr || !allocator->IsInitalized())
			{
				ReleaseMount(mount);
				return FileStatus::NotOpen;
			}
			auto* context = static_cast<VfsFileContext*>(allocator->AllocateZeroed(sizeof(VfsFileContext)));
			if (context == nullptr)
			{
				ReleaseMount(mount);
				return FileStatus::NotEnoughMemory;
			}
			context->Allocator = allocator;
			context->Mount = mount;
			for (UINTN index = 0; normalizedPath[index] != 0; ++index)
				context->Path[index] = normalizedPath[index];
			for (UINTN index = 0; relativePath[index] != 0; ++index)
				context->RelativePath[index] = relativePath[index];

			FileInfo information{};
			FileStatus status;
			if (create)
			{
				if (mount->Driver->CreateFile == nullptr)
					status = FileStatus::Unsupported;
				else
					status = mount->Driver->CreateFile(mount->Context, context->RelativePath, attributes,
						&information, &context->DriverContext);
			}
			else if (mount->Driver->OpenFile == nullptr)
				status = FileStatus::Unsupported;
			else
				status = mount->Driver->OpenFile(mount->Context, context->RelativePath, mode,
					&information, &context->DriverContext);
			if (status != FileStatus::Success)
			{
				if (context->DriverContext != nullptr && mount->Driver->CloseFile != nullptr)
					mount->Driver->CloseFile(mount->Context, context->DriverContext);
				ReleaseMount(mount);
				allocator->Free(context);
				return status;
			}

			information.Size = sizeof(FileInfo);
			information.FileName = context->Path;
			status = FileHandle::Create(&VfsFileOperations, context, &information, mode,
				attributes | information.Attribute, handle);
			if (status != FileStatus::Success)
			{
				if (mount->Driver->CloseFile != nullptr)
					mount->Driver->CloseFile(mount->Context, context->DriverContext);
				ReleaseMount(mount);
				allocator->Free(context);
			}
			return status;
		}
	}

	FileStatus VirtualFileSystem::RegisterDriver(const FileSystemDriver* driver)
	{
		if (driver == nullptr || driver->Name == nullptr || driver->Name[0] == 0 || driver->Probe == nullptr ||
			driver->Mount == nullptr || driver->Unmount == nullptr || driver->OpenFile == nullptr ||
			driver->ReadAt == nullptr || driver->CloseFile == nullptr)
			return FileStatus::InvalidParameters;
		Kernel::System::Synchronization::ScopedLock lock(VfsLock);
		UINTN freeSlot = MaximumDrivers;
		for (UINTN index = 0; index < MaximumDrivers; ++index)
		{
			if (Drivers[index] == nullptr)
			{
				if (freeSlot == MaximumDrivers)
					freeSlot = index;
				continue;
			}
			UINTN character = 0;
			while (Drivers[index]->Name[character] != 0 && driver->Name[character] != 0 &&
				Drivers[index]->Name[character] == driver->Name[character])
				++character;
			if (Drivers[index]->Name[character] == driver->Name[character])
				return FileStatus::AlreadyExists;
		}
		if (freeSlot == MaximumDrivers)
			return FileStatus::NotEnoughSpace;
		Drivers[freeSlot] = driver;
		return FileStatus::Success;
	}

	FileStatus VirtualFileSystem::MountVolumeContext(const VolumeHandle& volume, MountedFileSystemContext* context)
	{
		if (context == nullptr || !volume.IsValid())
			return FileStatus::InvalidParameters;
		if (context->Driver != nullptr || context->Context != nullptr)
			return FileStatus::AlreadyExists;

		const FileSystemDriver* driverSnapshot[MaximumDrivers]{};
		{
			Kernel::System::Synchronization::ScopedLock lock(VfsLock);
			for (UINTN index = 0; index < MaximumDrivers; ++index)
				driverSnapshot[index] = Drivers[index];
		}

		const FileSystemDriver* selectedDriver = nullptr;
		Kernel::IO::BlockIoStatus probeFailure = Kernel::IO::BlockIoStatus::Unsupported;
		for (const FileSystemDriver* driver : driverSnapshot)
		{
			if (driver == nullptr)
				continue;
			const Kernel::IO::BlockIoStatus probeStatus = driver->Probe(volume);
			if (probeStatus == Kernel::IO::BlockIoStatus::Success)
			{
				selectedDriver = driver;
				break;
			}
			if (probeStatus != Kernel::IO::BlockIoStatus::InvalidParameters &&
				probeStatus != Kernel::IO::BlockIoStatus::Unsupported)
				probeFailure = probeStatus;
		}
		if (selectedDriver == nullptr)
		{
			switch (probeFailure)
			{
			case Kernel::IO::BlockIoStatus::NotReady: return FileStatus::NotOpen;
			case Kernel::IO::BlockIoStatus::IoError:
			case Kernel::IO::BlockIoStatus::OutOfRange: return FileStatus::IoError;
			default: return FileStatus::Unsupported;
			}
		}

		void* driverContext = nullptr;
		const FileStatus mountStatus = selectedDriver->Mount(volume, &driverContext);
		if (mountStatus != FileStatus::Success)
			return mountStatus;
		if (driverContext == nullptr)
		{
			selectedDriver->Unmount(driverContext);
			return FileStatus::IoError;
		}
		context->Driver = selectedDriver;
		context->Volume = volume;
		context->Context = driverContext;
		return FileStatus::Success;
	}

	FileStatus VirtualFileSystem::UnmountVolumeContext(MountedFileSystemContext* context)
	{
		if (context == nullptr || !context->IsMounted())
			return FileStatus::NotOpen;
		const FileStatus status = context->Driver->Unmount(context->Context);
		if (status == FileStatus::Success)
			*context = MountedFileSystemContext{};
		return status;
	}

	FileStatus VirtualFileSystem::MountVolume(const VolumeHandle& volume, const CHAR16* mountPath,
		const CHAR8** mountedDriverName)
	{
		CHAR16 normalizedPath[MaximumPathLength]{};
		FileStatus status = NormalizePath(mountPath, normalizedPath);
		if (status != FileStatus::Success || !volume.IsValid())
			return status == FileStatus::Success ? FileStatus::InvalidParameters : status;

		const FileSystemDriver* driverSnapshot[MaximumDrivers]{};
		{
			Kernel::System::Synchronization::ScopedLock lock(VfsLock);
			for (const MountedVolume& mount : Mounts)
				if (mount.Active && EqualPath(mount.Path, normalizedPath))
					return FileStatus::AlreadyExists;
			for (UINTN index = 0; index < MaximumDrivers; ++index)
				driverSnapshot[index] = Drivers[index];
		}

		const FileSystemDriver* selectedDriver = nullptr;
		Kernel::IO::BlockIoStatus probeFailure = Kernel::IO::BlockIoStatus::Unsupported;
		for (const FileSystemDriver* driver : driverSnapshot)
		{
			if (driver == nullptr)
				continue;
			const Kernel::IO::BlockIoStatus probeStatus = driver->Probe(volume);
			if (probeStatus == Kernel::IO::BlockIoStatus::Success)
			{
				selectedDriver = driver;
				break;
			}
			if (probeStatus != Kernel::IO::BlockIoStatus::InvalidParameters &&
				probeStatus != Kernel::IO::BlockIoStatus::Unsupported)
				probeFailure = probeStatus;
		}
		if (selectedDriver == nullptr)
		{
			switch (probeFailure)
			{
			case Kernel::IO::BlockIoStatus::NotReady: return FileStatus::NotOpen;
			case Kernel::IO::BlockIoStatus::IoError: return FileStatus::IoError;
			case Kernel::IO::BlockIoStatus::OutOfRange: return FileStatus::IoError;
			default: return FileStatus::Unsupported;
			}
		}

		void* context = nullptr;
		status = selectedDriver->Mount(volume, &context);
		if (status != FileStatus::Success)
			return status;
		if (context == nullptr)
		{
			selectedDriver->Unmount(context);
			return FileStatus::IoError;
		}

		MountedVolume* freeSlot = nullptr;
		BOOLEAN duplicateMountPath = FALSE;
		{
			Kernel::System::Synchronization::ScopedLock lock(VfsLock);
			for (MountedVolume& mount : Mounts)
			{
				if (mount.Active && EqualPath(mount.Path, normalizedPath))
					duplicateMountPath = TRUE;
				if (!mount.Active && freeSlot == nullptr)
					freeSlot = &mount;
			}
			if (!duplicateMountPath && freeSlot != nullptr)
			{
				freeSlot->Driver = selectedDriver;
				freeSlot->Volume = volume;
				freeSlot->Context = context;
				freeSlot->OpenHandles = 0;
				freeSlot->Active = TRUE;
				freeSlot->Unmounting = FALSE;
				for (UINTN index = 0; normalizedPath[index] != 0; ++index)
					freeSlot->Path[index] = normalizedPath[index];
			}
		}
		if (duplicateMountPath || freeSlot == nullptr)
		{
			selectedDriver->Unmount(context);
			return duplicateMountPath ? FileStatus::AlreadyExists : FileStatus::NotEnoughSpace;
		}
		if (mountedDriverName != nullptr)
			*mountedDriverName = selectedDriver->Name;
		return FileStatus::Success;
	}

	FileStatus VirtualFileSystem::UnmountVolume(const CHAR16* mountPath)
	{
		CHAR16 normalizedPath[MaximumPathLength]{};
		const FileStatus normalizeStatus = NormalizePath(mountPath, normalizedPath);
		if (normalizeStatus != FileStatus::Success)
			return normalizeStatus;
		MountedVolume* selectedMount = nullptr;
		const FileSystemDriver* driver = nullptr;
		void* context = nullptr;
		{
			Kernel::System::Synchronization::ScopedLock lock(VfsLock);
			for (MountedVolume& mount : Mounts)
				if (mount.Active && EqualPath(mount.Path, normalizedPath))
				{
					if (mount.OpenHandles != 0 || mount.Unmounting)
						return FileStatus::AccessDenied;
					mount.Unmounting = TRUE;
					selectedMount = &mount;
					driver = mount.Driver;
					context = mount.Context;
					break;
				}
		}
		if (selectedMount == nullptr)
			return FileStatus::NotFound;
		const FileStatus status = driver->Unmount(context);
		Kernel::System::Synchronization::ScopedLock lock(VfsLock);
		if (status == FileStatus::Success)
			*selectedMount = MountedVolume{};
		else
			selectedMount->Unmounting = FALSE;
		return status;
	}

	FileStatus VirtualFileSystem::OpenFile(const CHAR16* path, FileMode mode, UINT64 attributes, FileHandle* handle)
	{
		if (handle == nullptr)
			return FileStatus::InvalidParameters;
		*handle = FileHandle{};
		CHAR16 normalizedPath[MaximumPathLength]{};
		const FileStatus normalizeStatus = NormalizePath(path, normalizedPath);
		if (normalizeStatus != FileStatus::Success)
			return normalizeStatus;
		const CHAR16* relativePath = nullptr;
		MountedVolume* mount = AcquireMount(normalizedPath, &relativePath);
		if (mount == nullptr)
			return FileStatus::NotOpen;
		return CreateHandle(mount, normalizedPath, relativePath, mode, attributes, FALSE, handle);
	}

	FileStatus VirtualFileSystem::CreateFile(const CHAR16* path, UINT64 attributes, FileHandle* handle)
	{
		if (handle == nullptr)
			return FileStatus::InvalidParameters;
		*handle = FileHandle{};
		CHAR16 normalizedPath[MaximumPathLength]{};
		const FileStatus normalizeStatus = NormalizePath(path, normalizedPath);
		if (normalizeStatus != FileStatus::Success)
			return normalizeStatus;
		const CHAR16* relativePath = nullptr;
		MountedVolume* mount = AcquireMount(normalizedPath, &relativePath);
		if (mount == nullptr)
			return FileStatus::NotOpen;
		return CreateHandle(mount, normalizedPath, relativePath, static_cast<FileMode>(FileMode::Read | FileMode::Write | FileMode::Create),
			attributes, TRUE, handle);
	}

	FileStatus VirtualFileSystem::GetFileInfo(const CHAR16* path, FileInfo* information)
	{
		if (information == nullptr)
			return FileStatus::InvalidParameters;
		CHAR16 normalizedPath[MaximumPathLength]{};
		const FileStatus normalizeStatus = NormalizePath(path, normalizedPath);
		if (normalizeStatus != FileStatus::Success)
			return normalizeStatus;
		const CHAR16* relativePath = nullptr;
		MountedVolume* mount = AcquireMount(normalizedPath, &relativePath);
		if (mount == nullptr)
			return FileStatus::NotOpen;
		const FileStatus status = mount->Driver->GetFileInfo == nullptr ? FileStatus::Unsupported
			: mount->Driver->GetFileInfo(mount->Context, relativePath, information);
		if (status == FileStatus::Success)
		{
			information->Size = sizeof(FileInfo);
			information->FileName = path;
		}
		ReleaseMount(mount);
		return status;
	}

	FileStatus VirtualFileSystem::Enumerate(const CHAR16* path, VfsDirectoryEntry* entries, UINTN capacity, UINTN* count)
	{
		if (count == nullptr || (capacity != 0 && entries == nullptr))
			return FileStatus::InvalidParameters;
		*count = 0;
		CHAR16 normalizedPath[MaximumPathLength]{};
		const FileStatus normalizeStatus = NormalizePath(path, normalizedPath);
		if (normalizeStatus != FileStatus::Success)
			return normalizeStatus;
		const CHAR16* relativePath = nullptr;
		MountedVolume* mount = AcquireMount(normalizedPath, &relativePath);
		if (mount == nullptr)
			return FileStatus::NotOpen;
		const FileStatus status = mount->Driver->Enumerate == nullptr ? FileStatus::Unsupported
			: mount->Driver->Enumerate(mount->Context, relativePath, entries, capacity, count);
		if (*count > capacity)
		{
			*count = 0;
			ReleaseMount(mount);
			return FileStatus::IoError;
		}
		if (status == FileStatus::Success)
		{
			for (UINTN index = 0; index < *count; ++index)
			{
				BOOLEAN terminated = FALSE;
				for (UINTN character = 0; character < MaximumPathLength; ++character)
					if (entries[index].Name[character] == 0)
					{
						terminated = TRUE;
						break;
					}
				if (!terminated)
				{
					*count = 0;
					ReleaseMount(mount);
					return FileStatus::IoError;
				}
				entries[index].Info.Size = sizeof(FileInfo);
				entries[index].Info.FileName = entries[index].Name;
			}
		}
		ReleaseMount(mount);
		return status;
	}

	FileStatus VirtualFileSystem::DeleteFile(const CHAR16* path)
	{
		CHAR16 normalizedPath[MaximumPathLength]{};
		const FileStatus normalizeStatus = NormalizePath(path, normalizedPath);
		if (normalizeStatus != FileStatus::Success)
			return normalizeStatus;
		const CHAR16* relativePath = nullptr;
		MountedVolume* mount = AcquireMount(normalizedPath, &relativePath);
		if (mount == nullptr)
			return FileStatus::NotOpen;
		const FileStatus status = mount->Driver->DeleteFile == nullptr ? FileStatus::Unsupported
			: mount->Driver->DeleteFile(mount->Context, relativePath);
		ReleaseMount(mount);
		return status;
	}
}
