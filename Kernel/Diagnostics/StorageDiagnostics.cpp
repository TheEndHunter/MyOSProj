#include "StorageDiagnostics.h"

#if defined(_DEBUG)
#include <KTest/KTest.h>
#include <System/IO/Partitions/Partitioning.h>
#include <System/KernelConsole.h>

namespace Kernel
{
	namespace System
	{
		namespace Diagnostics
		{
			namespace
			{
				struct PartitionDiagnosticDisk
				{
					UINT8 Bytes[8 * 512]{};
					UINTN ReadCount = 0;
				};

				PartitionDiagnosticDisk g_partitionDiagnosticDisk{};

				Kernel::IO::BlockIoStatus ReadPartitionDiagnosticDisk(void* context, UINT64 firstBlock,
					UINTN blockCount, void* buffer)
				{
					auto* disk = static_cast<PartitionDiagnosticDisk*>(context);
					if (disk == nullptr || buffer == nullptr || firstBlock >= 8 || blockCount > 8 - firstBlock)
						return Kernel::IO::BlockIoStatus::OutOfRange;
					const UINTN offset = static_cast<UINTN>(firstBlock) * 512;
					const UINTN byteCount = blockCount * 512;
					auto* destination = static_cast<UINT8*>(buffer);
					for (UINTN index = 0; index < byteCount; ++index)
						destination[index] = disk->Bytes[offset + index];
					++disk->ReadCount;
					return Kernel::IO::BlockIoStatus::Success;
				}

				const Kernel::IO::BlockDeviceOperations PartitionDiagnosticOperations = {
					&ReadPartitionDiagnosticDisk, nullptr, nullptr
				};

				void WriteDiagnosticUInt32LE(UINT8* bytes, UINT32 value)
				{
					bytes[0] = static_cast<UINT8>(value);
					bytes[1] = static_cast<UINT8>(value >> 8);
					bytes[2] = static_cast<UINT8>(value >> 16);
					bytes[3] = static_cast<UINT8>(value >> 24);
				}
			}

			BOOLEAN RunPartitionDiagnostics(Console& console)
			{
				using Kernel::IO::BlockIoStatus;
				using Kernel::IO::BlockDevice;
				using Kernel::IO::Partitions::PartitionBlockDevice;
				using Kernel::IO::Partitions::PartitionInfo;
				using Kernel::IO::Partitions::PartitionParser;
				using Kernel::IO::Partitions::PartitionScheme;

				for (UINTN index = 0; index < sizeof(g_partitionDiagnosticDisk.Bytes); ++index)
					g_partitionDiagnosticDisk.Bytes[index] = 0;
				g_partitionDiagnosticDisk.ReadCount = 0;
				UINT8* const mbr = g_partitionDiagnosticDisk.Bytes;
				mbr[446 + 4] = 0x0C;
				WriteDiagnosticUInt32LE(mbr + 446 + 8, 1);
				WriteDiagnosticUInt32LE(mbr + 446 + 12, 3);
				mbr[462 + 4] = 0x83;
				WriteDiagnosticUInt32LE(mbr + 462 + 8, 4);
				WriteDiagnosticUInt32LE(mbr + 462 + 12, 2);
				mbr[510] = 0x55;
				mbr[511] = 0xAA;
				g_partitionDiagnosticDisk.Bytes[2 * 512] = 0xA5;

				const BlockDevice parent = {
					&g_partitionDiagnosticDisk, &PartitionDiagnosticOperations, 8, 512, TRUE
				};
				PartitionInfo partitions[2]{};
				UINTN partitionCount = 0;
				const BlockIoStatus parseStatus = PartitionParser::QueryMap(parent, partitions, 2, &partitionCount);
				const BOOLEAN parsed = parseStatus == BlockIoStatus::Success && partitionCount == 2 &&
					partitions[0].Scheme == PartitionScheme::MBR && partitions[0].StartingLba == 1 &&
					partitions[0].SectorCount == 3 && partitions[0].MbrType == 0x0C &&
					partitions[1].StartingLba == 4 && partitions[1].SectorCount == 2;

				PartitionInfo unchanged{};
				unchanged.Scheme = PartitionScheme::GPT;
				unchanged.StartingLba = 0x1234;
				UINTN requiredCount = 0;
				const BlockIoStatus capacityStatus = PartitionParser::QueryMap(parent, &unchanged, 1, &requiredCount);
				const BOOLEAN capacityReported = capacityStatus == BlockIoStatus::BufferTooSmall &&
					requiredCount == 2 && unchanged.Scheme == PartitionScheme::GPT && unchanged.StartingLba == 0x1234;

				PartitionBlockDevice partitionDevice;
				const BlockIoStatus createStatus = PartitionBlockDevice::Create(parent, partitions[0], &partitionDevice);
				UINT8 readBuffer[512]{};
				const UINTN readsBefore = g_partitionDiagnosticDisk.ReadCount;
				const BlockIoStatus inRangeStatus = createStatus == BlockIoStatus::Success
					? partitionDevice.Device.ReadBlocks(1, 1, readBuffer) : BlockIoStatus::NotReady;
				const BOOLEAN translated = inRangeStatus == BlockIoStatus::Success && readBuffer[0] == 0xA5;
				const UINTN readsAfterTranslated = g_partitionDiagnosticDisk.ReadCount;
				const BlockIoStatus outOfRangeStatus = createStatus == BlockIoStatus::Success
					? partitionDevice.Device.ReadBlocks(3, 1, readBuffer) : BlockIoStatus::NotReady;
				const BOOLEAN bounded = outOfRangeStatus == BlockIoStatus::OutOfRange &&
					readsAfterTranslated == readsBefore + 1 && g_partitionDiagnosticDisk.ReadCount == readsAfterTranslated;

				Kernel::System::KTest::WriteResult(console, u8"partition parser validates MBR entries and capacity",
					parsed && capacityReported ? u8"PASS" : u8"FAIL");
				Kernel::System::KTest::WriteResult(console, u8"partition block device translates and bounds reads",
					translated && bounded ? u8"PASS" : u8"FAIL");

				WriteDiagnosticUInt32LE(mbr + 446 + 8, 7);
				WriteDiagnosticUInt32LE(mbr + 446 + 12, 3);
				partitionCount = 0;
				const BlockIoStatus invalidRangeStatus = PartitionParser::QueryMap(parent, partitions, 2, &partitionCount);
				const BOOLEAN invalidRangeRejected = invalidRangeStatus == BlockIoStatus::IoError && partitionCount == 0;
				Kernel::System::KTest::WriteResult(console, u8"partition parser rejects out-of-device extents",
					invalidRangeRejected ? u8"PASS" : u8"FAIL");

				return parsed && capacityReported && translated && bounded && invalidRangeRejected;
			}
		}
	}
}
#endif
