#include "FilesystemDiagnostics.h"

#if defined(_DEBUG)
#include <KTest/KTest.h>
#include <FileSystem/VirtualFileSystem.h>
#include <System/IO/FileSystems/Ext.h>
#include <System/IO/FileSystems/FAT.h>

namespace Kernel
{
	namespace System
	{
		namespace Diagnostics
		{
			namespace
			{
				struct Fat12DiagnosticDisk { UINT8 Bytes[16 * 512]{}; };
				Fat12DiagnosticDisk g_fat12DiagnosticDisk{};

				Kernel::IO::BlockIoStatus ReadFat12DiagnosticDisk(void* context, UINT64 firstBlock,
					UINTN blockCount, void* buffer)
				{
					auto* disk = static_cast<Fat12DiagnosticDisk*>(context);
					if (disk == nullptr || buffer == nullptr || firstBlock >= 16 || blockCount > 16 - firstBlock)
						return Kernel::IO::BlockIoStatus::OutOfRange;
					const UINTN offset = static_cast<UINTN>(firstBlock) * 512;
					const UINTN byteCount = blockCount * 512;
					auto* destination = static_cast<UINT8*>(buffer);
					for (UINTN index = 0; index < byteCount; ++index)
						destination[index] = disk->Bytes[offset + index];
					return Kernel::IO::BlockIoStatus::Success;
				}

				const Kernel::IO::BlockDeviceOperations Fat12DiagnosticOperations = {
					&ReadFat12DiagnosticDisk, nullptr, nullptr
				};

				struct ExtDiagnosticDisk { UINT8 Bytes[32 * 512]{}; };
				ExtDiagnosticDisk g_extDiagnosticDisk{};

				Kernel::IO::BlockIoStatus ReadExtDiagnosticDisk(void* context, UINT64 firstBlock,
					UINTN blockCount, void* buffer)
				{
					auto* disk = static_cast<ExtDiagnosticDisk*>(context);
					if (disk == nullptr || buffer == nullptr || firstBlock >= 32 || blockCount > 32 - firstBlock)
						return Kernel::IO::BlockIoStatus::OutOfRange;
					const UINTN offset = static_cast<UINTN>(firstBlock) * 512;
					const UINTN byteCount = blockCount * 512;
					auto* destination = static_cast<UINT8*>(buffer);
					for (UINTN index = 0; index < byteCount; ++index)
						destination[index] = disk->Bytes[offset + index];
					return Kernel::IO::BlockIoStatus::Success;
				}

				const Kernel::IO::BlockDeviceOperations ExtDiagnosticOperations = {
					&ReadExtDiagnosticDisk, nullptr, nullptr
				};

				struct ExFatDiagnosticDisk { UINT8 Bytes[32 * 512]{}; };
				ExFatDiagnosticDisk g_exFatDiagnosticDisk{};

				Kernel::IO::BlockIoStatus ReadExFatDiagnosticDisk(void* context, UINT64 firstBlock,
					UINTN blockCount, void* buffer)
				{
					auto* disk = static_cast<ExFatDiagnosticDisk*>(context);
					if (disk == nullptr || buffer == nullptr || firstBlock >= 32 || blockCount > 32 - firstBlock)
						return Kernel::IO::BlockIoStatus::OutOfRange;
					const UINTN offset = static_cast<UINTN>(firstBlock) * 512;
					const UINTN byteCount = blockCount * 512;
					auto* destination = static_cast<UINT8*>(buffer);
					for (UINTN index = 0; index < byteCount; ++index)
						destination[index] = disk->Bytes[offset + index];
					return Kernel::IO::BlockIoStatus::Success;
				}

				const Kernel::IO::BlockDeviceOperations ExFatDiagnosticOperations = {
					&ReadExFatDiagnosticDisk, nullptr, nullptr
				};

				void WriteDiagnosticUInt32LE(UINT8* bytes, UINT32 value)
				{
					bytes[0] = static_cast<UINT8>(value);
					bytes[1] = static_cast<UINT8>(value >> 8);
					bytes[2] = static_cast<UINT8>(value >> 16);
					bytes[3] = static_cast<UINT8>(value >> 24);
				}

				void WriteDiagnosticUInt16LE(UINT8* bytes, UINT16 value)
				{
					bytes[0] = static_cast<UINT8>(value);
					bytes[1] = static_cast<UINT8>(value >> 8);
				}

#if defined(KERNEL_ARCH_X64)
				constexpr UINTN VfsDiagnosticEntryCapacity = 64;
				Kernel::FileSystem::VfsDirectoryEntry g_vfsDiagnosticEntries[VfsDiagnosticEntryCapacity]{};
				Kernel::FileSystem::VfsDirectoryEntry g_vfsDiagnosticNestedEntries[VfsDiagnosticEntryCapacity]{};

				void BuildVolumeMountPath(UINTN mountIndex, CHAR16 mountPath[16])
				{
					mountPath[0] = u'\\';
					mountPath[1] = u'v';
					mountPath[2] = u'o';
					mountPath[3] = u'l';
					CHAR16 digits[10]{};
					UINTN digitCount = 0;
					do
					{
						digits[digitCount++] = static_cast<CHAR16>(u'0' + mountIndex % 10);
						mountIndex /= 10;
					} while (mountIndex != 0);
					for (UINTN index = 0; index < digitCount; ++index)
						mountPath[4 + index] = digits[digitCount - index - 1];
					mountPath[4 + digitCount] = 0;
				}

				BOOLEAN BuildVfsEntryPath(const CHAR16* mountPath, const CHAR16* entryName,
					CHAR16* path, UINTN pathCapacity)
				{
					if (mountPath == nullptr || entryName == nullptr || path == nullptr || pathCapacity < 2)
						return FALSE;
					UINTN mountLength = 0;
					while (mountLength < pathCapacity && mountPath[mountLength] != 0)
						++mountLength;
					UINTN entryLength = 0;
					while (entryLength < pathCapacity && entryName[entryLength] != 0)
						++entryLength;
					if (mountLength == 0 || mountLength >= pathCapacity || entryLength == 0 ||
						entryLength >= pathCapacity - mountLength - 1)
						return FALSE;
					for (UINTN index = 0; index < mountLength; ++index)
						path[index] = mountPath[index];
					path[mountLength] = u'\\';
					for (UINTN index = 0; index < entryLength; ++index)
						path[mountLength + 1 + index] = entryName[index];
					path[mountLength + 1 + entryLength] = 0;
					return TRUE;
				}
#endif
			}

			BOOLEAN RunFat12Diagnostics(Console& console)
			{
				using Kernel::IO::BlockIoStatus;
				using Kernel::IO::BlockDevice;
				using Kernel::System::IO::FileSystems::FAT::FATDirectoryEntry;
				using Kernel::System::IO::FileSystems::FAT::FAT16BootSector;
				using Kernel::System::IO::FileSystems::FAT::FATFileReference;
				using Kernel::System::IO::FileSystems::FAT::FATType;
				using Kernel::System::IO::FileSystems::FAT::FATVolume;

				for (UINTN index = 0; index < sizeof(g_fat12DiagnosticDisk.Bytes); ++index)
					g_fat12DiagnosticDisk.Bytes[index] = 0;
				FAT16BootSector boot{};
				boot.bytes_per_sector = 512;
				boot.sectors_per_cluster = 1;
				boot.reserved_sectors = 1;
				boot.fat_count = 1;
				boot.root_entry_count = 16;
				boot.total_sectors_16 = 16;
				boot.media_type = 0xF8;
				boot.sectors_per_fat = 1;
				boot.boot_signature_word = 0xAA55;
				auto* bootBytes = reinterpret_cast<UINT8*>(&boot);
				for (UINTN index = 0; index < sizeof(boot); ++index)
					g_fat12DiagnosticDisk.Bytes[index] = bootBytes[index];

				g_fat12DiagnosticDisk.Bytes[512 + 3] = 0xFF;
				g_fat12DiagnosticDisk.Bytes[512 + 4] = 0x0F;
				FATDirectoryEntry file{};
				file.filename[0] = 'H'; file.filename[1] = 'E'; file.filename[2] = 'L';
				file.filename[3] = 'L'; file.filename[4] = 'O';
				for (UINTN index = 5; index < sizeof(file.filename); ++index)
					file.filename[index] = ' ';
				file.extension[0] = 'T'; file.extension[1] = 'X'; file.extension[2] = 'T';
				file.attributes = Kernel::System::IO::FileSystems::FAT::FAT_ATTR_ARCHIVE;
				file.cluster_low = 2;
				file.file_size = 5;
				auto* rootBytes = g_fat12DiagnosticDisk.Bytes + 2 * 512;
				auto* fileBytes = reinterpret_cast<const UINT8*>(&file);
				for (UINTN index = 0; index < sizeof(file); ++index)
					rootBytes[index] = fileBytes[index];
				const UINT8 fileContents[] = { 'H', 'E', 'L', 'L', 'O' };
				for (UINTN index = 0; index < sizeof(fileContents); ++index)
					g_fat12DiagnosticDisk.Bytes[3 * 512 + index] = fileContents[index];

				const BlockDevice device = { &g_fat12DiagnosticDisk, &Fat12DiagnosticOperations, 16, 512, TRUE };
				FATVolume volume{};
				const BlockIoStatus mountStatus = FATVolume::Mount(device, 0, 16, &volume);
				FATFileReference fileReference{};
				const BlockIoStatus lookupStatus = mountStatus == BlockIoStatus::Success
					? volume.LookupPath(u"HELLO.TXT", &fileReference) : mountStatus;
				UINT8 data[4]{};
				UINTN bytesRead = 0;
				const BlockIoStatus readStatus = lookupStatus == BlockIoStatus::Success
					? volume.ReadFileAt(fileReference.FatEntry, 1, 3, data, &bytesRead) : lookupStatus;
				const BOOLEAN offsetReadPassed = readStatus == BlockIoStatus::Success && bytesRead == 3 &&
					data[0] == 'E' && data[1] == 'L' && data[2] == 'L';
				bytesRead = 0;
				const BlockIoStatus partialStatus = lookupStatus == BlockIoStatus::Success
					? volume.ReadFileAt(fileReference.FatEntry, 4, sizeof(data), data, &bytesRead) : lookupStatus;
				const BOOLEAN partialReadPassed = partialStatus == BlockIoStatus::Success && bytesRead == 1 && data[0] == 'O';
				const BOOLEAN mountedAndRead = mountStatus == BlockIoStatus::Success && volume.IsMounted() &&
					volume.GetType() == FATType::FAT12 && lookupStatus == BlockIoStatus::Success &&
					fileReference.Type == FATType::FAT12 && offsetReadPassed && partialReadPassed;
				Kernel::System::KTest::WriteResult(console, u8"FAT12 mount, root lookup, and offset reads",
					mountedAndRead ? u8"PASS" : u8"FAIL");

				g_fat12DiagnosticDisk.Bytes[13] = 0;
				FATVolume invalidVolume{};
				const BlockIoStatus invalidBpbStatus = FATVolume::Mount(device, 0, 16, &invalidVolume);
				const BOOLEAN invalidBpbRejected = invalidBpbStatus == BlockIoStatus::InvalidParameters &&
					!invalidVolume.IsMounted();
				Kernel::System::KTest::WriteResult(console, u8"FAT12 mount rejects invalid cluster geometry",
					invalidBpbRejected ? u8"PASS" : u8"FAIL");
				return mountedAndRead && invalidBpbRejected;
			}

			BOOLEAN RunExtDiagnostics(Console& console)
			{
				using Kernel::IO::BlockIoStatus;
				using Kernel::IO::BlockDevice;
				using Kernel::FileSystem::VolumeHandle;
				using Kernel::System::IO::FileSystems::Ext::ExtFileInformation;
				using Kernel::System::IO::FileSystems::Ext::ExtVolume;

				for (UINTN index = 0; index < sizeof(g_extDiagnosticDisk.Bytes); ++index)
					g_extDiagnosticDisk.Bytes[index] = 0;
				UINT8* superBlock = g_extDiagnosticDisk.Bytes + 1024;
				WriteDiagnosticUInt32LE(superBlock, 16);
				WriteDiagnosticUInt32LE(superBlock + 4, 16);
				WriteDiagnosticUInt32LE(superBlock + 20, 1);
				WriteDiagnosticUInt32LE(superBlock + 24, 0);
				WriteDiagnosticUInt32LE(superBlock + 32, 16);
				WriteDiagnosticUInt32LE(superBlock + 40, 16);
				WriteDiagnosticUInt16LE(superBlock + 56, 0xEF53);
				WriteDiagnosticUInt16LE(superBlock + 58, 1);
				WriteDiagnosticUInt32LE(superBlock + 76, 1);
				WriteDiagnosticUInt16LE(superBlock + 88, 128);
				WriteDiagnosticUInt32LE(superBlock + 96, 0x0002);
				WriteDiagnosticUInt32LE(g_extDiagnosticDisk.Bytes + 2 * 1024 + 8, 5);

				UINT8* rootInode = g_extDiagnosticDisk.Bytes + 5 * 1024 + 128;
				WriteDiagnosticUInt16LE(rootInode, 0x41ED);
				WriteDiagnosticUInt32LE(rootInode + 4, 1024);
				WriteDiagnosticUInt32LE(rootInode + 40, 9);
				UINT8* fileInode = g_extDiagnosticDisk.Bytes + 5 * 1024 + 2 * 128;
				WriteDiagnosticUInt16LE(fileInode, 0x81A4);
				WriteDiagnosticUInt32LE(fileInode + 4, 5);
				WriteDiagnosticUInt32LE(fileInode + 40, 10);

				UINT8* directory = g_extDiagnosticDisk.Bytes + 9 * 1024;
				WriteDiagnosticUInt32LE(directory, 2);
				WriteDiagnosticUInt16LE(directory + 4, 12);
				directory[6] = 1; directory[7] = 2; directory[8] = '.';
				WriteDiagnosticUInt32LE(directory + 12, 2);
				WriteDiagnosticUInt16LE(directory + 16, 12);
				directory[18] = 2; directory[19] = 2; directory[20] = '.'; directory[21] = '.';
				WriteDiagnosticUInt32LE(directory + 24, 3);
				WriteDiagnosticUInt16LE(directory + 28, 1000);
				directory[30] = 9; directory[31] = 1;
				const UINT8 fileName[] = { 'h', 'e', 'l', 'l', 'o', '.', 't', 'x', 't' };
				for (UINTN index = 0; index < sizeof(fileName); ++index)
					directory[32 + index] = fileName[index];
				const UINT8 fileContents[] = { 'H', 'E', 'L', 'L', 'O' };
				for (UINTN index = 0; index < sizeof(fileContents); ++index)
					g_extDiagnosticDisk.Bytes[10 * 1024 + index] = fileContents[index];

				BlockDevice device = { &g_extDiagnosticDisk, &ExtDiagnosticOperations, 32, 512, TRUE };
				VolumeHandle volumeHandle = VolumeHandle::Create(&device, 0, 32);
				ExtVolume volume{};
				const BlockIoStatus mountStatus = ExtVolume::Mount(volumeHandle, &volume);
				ExtFileInformation fileInformation{};
				const BlockIoStatus lookupStatus = mountStatus == BlockIoStatus::Success
					? volume.Lookup(u"hello.txt", &fileInformation) : mountStatus;
				UINT8 data[4]{};
				UINTN bytesRead = 0;
				const BlockIoStatus readStatus = lookupStatus == BlockIoStatus::Success
					? volume.ReadFileAt(fileInformation, 1, 3, data, &bytesRead) : lookupStatus;
				const BOOLEAN offsetReadPassed = readStatus == BlockIoStatus::Success && bytesRead == 3 &&
					data[0] == 'E' && data[1] == 'L' && data[2] == 'L';
				bytesRead = 0;
				const BlockIoStatus endStatus = lookupStatus == BlockIoStatus::Success
					? volume.ReadFileAt(fileInformation, 5, sizeof(data), data, &bytesRead) : lookupStatus;
				const BOOLEAN endOfFilePassed = endStatus == BlockIoStatus::Success && bytesRead == 0;
				const BlockIoStatus outOfRangeStatus = lookupStatus == BlockIoStatus::Success
					? volume.ReadFileAt(fileInformation, 6, 1, data, &bytesRead) : lookupStatus;
				const BOOLEAN passed = mountStatus == BlockIoStatus::Success && volume.IsMounted() &&
					lookupStatus == BlockIoStatus::Success && fileInformation.InodeNumber == 3 &&
					fileInformation.Size == 5 && offsetReadPassed && endOfFilePassed &&
					outOfRangeStatus == BlockIoStatus::OutOfRange;
				Kernel::System::KTest::WriteResult(console, u8"Ext2 mount, path lookup, range read, and EOF bounds",
					passed ? u8"PASS" : u8"FAIL");
				return passed;
			}

			BOOLEAN RunExFatDiagnostics(Console& console)
			{
				using Kernel::IO::BlockIoStatus;
				using Kernel::IO::BlockDevice;
				using Kernel::System::IO::FileSystems::FAT::ExFATBootSector;
				using Kernel::System::IO::FileSystems::FAT::FATType;
				using Kernel::System::IO::FileSystems::FAT::FATVolume;

				for (UINTN index = 0; index < sizeof(g_exFatDiagnosticDisk.Bytes); ++index)
					g_exFatDiagnosticDisk.Bytes[index] = 0;
				ExFATBootSector boot{};
				const CHAR exFatName[8] = { 'E', 'X', 'F', 'A', 'T', ' ', ' ', ' ' };
				for (UINTN index = 0; index < sizeof(exFatName); ++index)
					boot.fs_name[index] = exFatName[index];
				boot.volume_length = 30;
				boot.fat_offset = 24;
				boot.fat_length = 1;
				boot.cluster_heap_offset = 25;
				boot.cluster_count = 5;
				boot.root_dir_cluster = 2;
				boot.bytes_per_sector_shift = 9;
				boot.sectors_per_cluster_shift = 0;
				boot.number_of_fats = 1;
				boot.boot_signature_word = 0xAA55;
				auto* bootBytes = reinterpret_cast<const UINT8*>(&boot);
				for (UINTN index = 0; index < sizeof(boot); ++index)
					g_exFatDiagnosticDisk.Bytes[index] = bootBytes[index];

				UINT32 checksum = 0;
				for (UINTN sectorIndex = 0; sectorIndex < 11; ++sectorIndex)
					for (UINTN byteIndex = 0; byteIndex < 512; ++byteIndex)
					{
						if (sectorIndex == 0 && (byteIndex == 106 || byteIndex == 107 || byteIndex == 112))
							continue;
						checksum = (checksum >> 1) | (checksum << 31);
						checksum += g_exFatDiagnosticDisk.Bytes[sectorIndex * 512 + byteIndex];
					}
				for (UINTN offset = 0; offset < 512; offset += sizeof(UINT32))
					WriteDiagnosticUInt32LE(g_exFatDiagnosticDisk.Bytes + 11 * 512 + offset, checksum);

				const BlockDevice device = { &g_exFatDiagnosticDisk, &ExFatDiagnosticOperations, 32, 512, TRUE };
				FATVolume volume{};
				const BlockIoStatus mountStatus = FATVolume::Mount(device, 0, 32, &volume);
				const BOOLEAN mounted = mountStatus == BlockIoStatus::Success && volume.IsMounted() &&
					volume.GetType() == FATType::ExFAT;
				g_exFatDiagnosticDisk.Bytes[11 * 512] ^= 1;
				FATVolume invalidVolume{};
				const BlockIoStatus invalidChecksumStatus = FATVolume::Mount(device, 0, 32, &invalidVolume);
				const BOOLEAN checksumRejected = invalidChecksumStatus == BlockIoStatus::IoError &&
					!invalidVolume.IsMounted();
				const BOOLEAN passed = mounted && checksumRejected;
				Kernel::System::KTest::WriteResult(console, u8"exFAT boot-region mount and checksum rejection",
					passed ? u8"PASS" : u8"FAIL");
				return passed;
			}

#if defined(KERNEL_ARCH_X64)
			BOOLEAN RunVfsDiagnostics(Console& console, const UINTN* mountedVolumeIndices,
				UINTN mountedVolumeCount)
			{
				using Kernel::FileSystem::FileAttribute;
				using Kernel::FileSystem::FileHandle;
				using Kernel::FileSystem::FileInfo;
				using Kernel::FileSystem::FileMode;
				using Kernel::FileSystem::FileStatus;
				using Kernel::FileSystem::VirtualFileSystem;
				if ((mountedVolumeCount != 0 && mountedVolumeIndices == nullptr) ||
					mountedVolumeCount > VfsDiagnosticEntryCapacity)
				{
					Kernel::System::KTest::WriteResult(console, u8"VFS enumerates mounted volume roots", u8"FAIL");
					return FALSE;
				}

				BOOLEAN rootEnumerationPassed = mountedVolumeCount != 0;
				BOOLEAN nestedEnumerationsPassed = TRUE;
				UINTN enumeratedMountCount = 0;
				UINTN nestedDirectoryCount = 0;
				CHAR16 selectedFilePath[256]{};
				UINT64 selectedFileSize = 0;
				BOOLEAN selectedFile = FALSE;

				for (UINTN mountOffset = 0; mountOffset < mountedVolumeCount; ++mountOffset)
				{
					CHAR16 mountPath[16]{};
					BuildVolumeMountPath(mountedVolumeIndices[mountOffset], mountPath);
					UINTN entryCount = 0;
					const FileStatus enumerationStatus = VirtualFileSystem::Enumerate(mountPath,
						g_vfsDiagnosticEntries, VfsDiagnosticEntryCapacity, &entryCount);
					if (enumerationStatus != FileStatus::Success || entryCount > VfsDiagnosticEntryCapacity)
					{
						rootEnumerationPassed = FALSE;
						continue;
					}
					++enumeratedMountCount;
					for (UINTN entryIndex = 0; entryIndex < entryCount; ++entryIndex)
					{
						const auto& entry = g_vfsDiagnosticEntries[entryIndex];
						if ((entry.Info.Attribute & FileAttribute::Directory) != 0)
						{
							CHAR16 directoryPath[256]{};
							if (!BuildVfsEntryPath(mountPath, entry.Name, directoryPath,
								sizeof(directoryPath) / sizeof(directoryPath[0])))
								continue;
							++nestedDirectoryCount;
							UINTN nestedEntryCount = 0;
							const FileStatus nestedStatus = VirtualFileSystem::Enumerate(directoryPath,
								g_vfsDiagnosticNestedEntries, VfsDiagnosticEntryCapacity, &nestedEntryCount);
							if (nestedStatus != FileStatus::Success || nestedEntryCount > VfsDiagnosticEntryCapacity)
								nestedEnumerationsPassed = FALSE;
						}
						else if (!selectedFile && entry.Info.FileSize != 0 &&
							BuildVfsEntryPath(mountPath, entry.Name, selectedFilePath,
								sizeof(selectedFilePath) / sizeof(selectedFilePath[0])))
						{
							selectedFile = TRUE;
							selectedFileSize = entry.Info.FileSize;
						}
					}
				}

				rootEnumerationPassed = rootEnumerationPassed && enumeratedMountCount == mountedVolumeCount;
				Kernel::System::KTest::WriteResult(console, u8"VFS enumerates mounted volume roots",
					rootEnumerationPassed ? u8"PASS" : u8"FAIL");
				const BOOLEAN nestedEnumerationPassed = nestedDirectoryCount != 0 && nestedEnumerationsPassed;
				Kernel::System::KTest::WriteResult(console, u8"VFS enumerates nested directories",
					nestedEnumerationPassed ? u8"PASS" : u8"FAIL");

				FileInfo metadata{};
				const FileStatus metadataStatus = selectedFile
					? VirtualFileSystem::GetFileInfo(selectedFilePath, &metadata) : FileStatus::NotFound;
				const BOOLEAN metadataPassed = selectedFile && metadataStatus == FileStatus::Success &&
					metadata.FileSize == selectedFileSize && (metadata.Attribute & FileAttribute::Directory) == 0;
				FileHandle handle{};
				const FileStatus openStatus = selectedFile
					? VirtualFileSystem::OpenFile(selectedFilePath, FileMode::Read, 0, &handle) : FileStatus::NotFound;
				const BOOLEAN opened = openStatus == FileStatus::Success && handle.IsValid() &&
					handle.Size == selectedFileSize;
				Kernel::System::KTest::WriteResult(console, u8"VFS metadata and read-only file open",
					metadataPassed && opened ? u8"PASS" : u8"FAIL");

				BOOLEAN rangeReadsPassed = FALSE;
				if (handle.IsValid() && selectedFileSize != 0)
				{
					UINT8 buffer[4]{};
					const UINTN firstRequest = selectedFileSize < sizeof(buffer)
						? static_cast<UINTN>(selectedFileSize) : sizeof(buffer);
					UINTN firstReadCount = firstRequest;
					const FileStatus firstReadStatus = handle.Read(&firstReadCount, buffer);
					UINT64 firstPosition = 0;
					const BOOLEAN firstReadPassed = firstReadStatus == FileStatus::Success &&
						firstReadCount == firstRequest && handle.GetPosition(&firstPosition) == FileStatus::Success &&
						firstPosition == firstRequest;

					UINT64 offset = selectedFileSize / 2;
					if (offset == 0 && selectedFileSize > 1)
						offset = 1;
					const UINT64 remaining = selectedFileSize - offset;
					const UINTN offsetRequest = remaining < sizeof(buffer)
						? static_cast<UINTN>(remaining) : sizeof(buffer);
					const BOOLEAN positioned = handle.SetPosition(offset) == FileStatus::Success;
					UINTN offsetReadCount = offsetRequest;
					const FileStatus offsetReadStatus = positioned
						? handle.Read(&offsetReadCount, buffer) : FileStatus::InvalidParameters;
					UINT64 offsetPosition = 0;
					const BOOLEAN offsetReadPassed = offsetReadStatus == FileStatus::Success &&
						offsetReadCount == offsetRequest && handle.GetPosition(&offsetPosition) == FileStatus::Success &&
						offsetPosition == offset + offsetRequest;

					const BOOLEAN eofPositioned = handle.SetPosition(selectedFileSize) == FileStatus::Success;
					UINTN eofReadCount = 1;
					const FileStatus eofStatus = eofPositioned
						? handle.Read(&eofReadCount, buffer) : FileStatus::InvalidParameters;
					const BOOLEAN eofHandled = eofStatus == FileStatus::EndOfFile && eofReadCount == 0;
					const BOOLEAN closed = handle.Close() == FileStatus::Success;
					rangeReadsPassed = firstReadPassed && offsetReadPassed && eofHandled && closed;
				}
				else if (handle.IsValid())
					handle.Close();
				Kernel::System::KTest::WriteResult(console, u8"VFS offset reads, seeking and EOF handling",
					rangeReadsPassed ? u8"PASS" : u8"FAIL");
				return rootEnumerationPassed && nestedEnumerationPassed && metadataPassed && opened && rangeReadsPassed;
			}
#endif
		}
	}
}
#endif