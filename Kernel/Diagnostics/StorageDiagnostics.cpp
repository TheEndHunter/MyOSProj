#include "StorageDiagnostics.h"

#if defined(_DEBUG)
#include <KTest/KTest.h>
#include <Graphics/MonitorContext.h>
#include <LibCommon/BootProtocol/BootInformation.h>
#include <System/IO/Drivers/Ahci.h>
#include <System/IO/Drivers/VirtioBlock.h>
#include <System/IO/PciEcam.h>
#include <System/IO/BlockCacheDevice.h>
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
				constexpr UINTN PartitionDiagnosticBlockSize = 512;
				constexpr UINTN PartitionDiagnosticBlockCount = 32;
				constexpr UINTN F01BlockSize = 512;
				constexpr UINTN F01BlockCount = 128;
				constexpr UINTN F01FirstReadBlockCount = 65;
				UINT8 g_f01ReadBuffer[F01FirstReadBlockCount * F01BlockSize]{};

				struct PartitionDiagnosticDisk
				{
					UINT8 Bytes[PartitionDiagnosticBlockCount * PartitionDiagnosticBlockSize]{};
					UINTN ReadCount = 0;
					UINTN WriteCount = 0;
					UINTN BytesRead = 0;
					UINTN BytesWritten = 0;
				};

				PartitionDiagnosticDisk g_partitionDiagnosticDisk{};

				Kernel::IO::BlockIoStatus ReadPartitionDiagnosticDisk(void* context, UINT64 firstBlock,
					UINTN blockCount, void* buffer)
				{
					auto* disk = static_cast<PartitionDiagnosticDisk*>(context);
					if (disk == nullptr || buffer == nullptr || firstBlock >= PartitionDiagnosticBlockCount ||
						blockCount > PartitionDiagnosticBlockCount - firstBlock)
						return Kernel::IO::BlockIoStatus::OutOfRange;
					const UINTN offset = static_cast<UINTN>(firstBlock) * PartitionDiagnosticBlockSize;
					const UINTN byteCount = blockCount * PartitionDiagnosticBlockSize;
					auto* destination = static_cast<UINT8*>(buffer);
					for (UINTN index = 0; index < byteCount; ++index)
						destination[index] = disk->Bytes[offset + index];
					++disk->ReadCount;
					disk->BytesRead += byteCount;
					return Kernel::IO::BlockIoStatus::Success;
				}

				Kernel::IO::BlockIoStatus WritePartitionDiagnosticDisk(void* context, UINT64 firstBlock,
					UINTN blockCount, const void* buffer)
				{
					auto* disk = static_cast<PartitionDiagnosticDisk*>(context);
					if (disk == nullptr || buffer == nullptr || firstBlock >= PartitionDiagnosticBlockCount ||
						blockCount > PartitionDiagnosticBlockCount - firstBlock)
						return Kernel::IO::BlockIoStatus::OutOfRange;
					const UINTN offset = static_cast<UINTN>(firstBlock) * PartitionDiagnosticBlockSize;
					const UINTN byteCount = blockCount * PartitionDiagnosticBlockSize;
					const auto* source = static_cast<const UINT8*>(buffer);
					for (UINTN index = 0; index < byteCount; ++index)
						disk->Bytes[offset + index] = source[index];
					++disk->WriteCount;
					disk->BytesWritten += byteCount;
					return Kernel::IO::BlockIoStatus::Success;
				}

				const Kernel::IO::BlockDeviceOperations PartitionDiagnosticOperations = {
					&ReadPartitionDiagnosticDisk, &WritePartitionDiagnosticDisk, nullptr
				};

				void ResetPartitionDiagnosticDisk()
				{
					for (UINTN index = 0; index < sizeof(g_partitionDiagnosticDisk.Bytes); ++index)
						g_partitionDiagnosticDisk.Bytes[index] = 0;
					g_partitionDiagnosticDisk.ReadCount = 0;
					g_partitionDiagnosticDisk.WriteCount = 0;
					g_partitionDiagnosticDisk.BytesRead = 0;
					g_partitionDiagnosticDisk.BytesWritten = 0;
				}

				void WriteDiagnosticUInt32LE(UINT8* bytes, UINT32 value)
				{
					bytes[0] = static_cast<UINT8>(value);
					bytes[1] = static_cast<UINT8>(value >> 8);
					bytes[2] = static_cast<UINT8>(value >> 16);
					bytes[3] = static_cast<UINT8>(value >> 24);
				}

				void WriteDiagnosticUInt64LE(UINT8* bytes, UINT64 value)
				{
					for (UINTN index = 0; index < sizeof(value); ++index)
						bytes[index] = static_cast<UINT8>(value >> (index * 8));
				}

				void WriteDiagnosticUInt16LE(UINT8* bytes, UINT16 value)
				{
					bytes[0] = static_cast<UINT8>(value);
					bytes[1] = static_cast<UINT8>(value >> 8);
				}

				void WriteDiagnosticAcpiChecksum(UINT8* bytes, UINTN size, UINTN checksumOffset)
				{
					bytes[checksumOffset] = 0;
					UINT8 checksum = 0;
					for (UINTN index = 0; index < size; ++index)
						checksum = static_cast<UINT8>(checksum + bytes[index]);
					bytes[checksumOffset] = static_cast<UINT8>(0u - checksum);
				}

				void WriteDiagnosticSignature(UINT8* bytes, const CHAR* signature, UINTN size)
				{
					for (UINTN index = 0; index < size; ++index)
						bytes[index] = static_cast<UINT8>(signature[index]);
				}

				BOOLEAN RunPciEcamFirmwareDiagnostics(Console& console)
				{
					alignas(8) UINT8 rsdp[36]{};
					alignas(8) UINT8 xsdt[44]{};
					alignas(8) UINT8 mcfg[76]{};
					alignas(8) MyOS::BootProtocol::MemoryRegion memoryMap[1]{};
					alignas(8) MyOS::BootProtocol::BootInformation bootInformation{};

					WriteDiagnosticSignature(rsdp, "RSD PTR ", 8);
					rsdp[15] = 2;
					WriteDiagnosticUInt32LE(rsdp + 20, sizeof(rsdp));
					WriteDiagnosticUInt64LE(rsdp + 24, reinterpret_cast<UINT64>(xsdt));
					WriteDiagnosticAcpiChecksum(rsdp, 20, 8);
					WriteDiagnosticAcpiChecksum(rsdp, sizeof(rsdp), 32);

					WriteDiagnosticSignature(xsdt, "XSDT", 4);
					WriteDiagnosticUInt32LE(xsdt + 4, sizeof(xsdt));
					WriteDiagnosticUInt64LE(xsdt + 36, reinterpret_cast<UINT64>(mcfg));
					WriteDiagnosticAcpiChecksum(xsdt, sizeof(xsdt), 9);

					WriteDiagnosticSignature(mcfg, "MCFG", 4);
					WriteDiagnosticUInt32LE(mcfg + 4, 60);
					WriteDiagnosticUInt64LE(mcfg + 44, 0x80000000ull);
					WriteDiagnosticUInt16LE(mcfg + 52, 0);
					mcfg[54] = 0x40;
					mcfg[55] = 0x41;
					WriteDiagnosticAcpiChecksum(mcfg, 60, 9);

					bootInformation.Magic = MyOS::BootProtocol::BootInformationMagic;
					bootInformation.Version = MyOS::BootProtocol::BootInformationVersion;
					bootInformation.StructureSize = sizeof(bootInformation);
					bootInformation.CpuArchitecture = MyOS::BootProtocol::Architecture::Arm64;
					bootInformation.Flags = MyOS::BootProtocol::BootInformationFlags::AddressValuesArePhysical |
						MyOS::BootProtocol::BootInformationFlags::MemoryRegionsAreNormalized |
						MyOS::BootProtocol::BootInformationFlags::HasCurrentStackPointer;
					bootInformation.KernelImageBase = 0x100000;
					bootInformation.KernelImageSize = 0x1000;
					bootInformation.KernelEntryPoint = 0x100000;
					bootInformation.CurrentStackPointer = 0x8000;
					bootInformation.MemoryMapAddress = reinterpret_cast<UINT64>(memoryMap);
					bootInformation.MemoryRegionCount = 1;
					bootInformation.MemoryMapSize = sizeof(memoryMap);
					bootInformation.AcpiRootPointer = reinterpret_cast<UINT64>(rsdp);

					Kernel::IO::Pci::PciEcamRegion regions[2]{};
					UINTN regionCount = 0;
					const auto normalizedStatus = Kernel::IO::Pci::PciEcam::DiscoverRegions(
						&bootInformation, regions, 2, &regionCount);
					const BOOLEAN normalized = normalizedStatus == Kernel::IO::Pci::PciEcamStatus::Success &&
						regionCount == 1 && regions[0].BaseAddress == 0x84000000ull &&
						regions[0].Size == 0x200000ull && regions[0].StartBus == 0x40 &&
						regions[0].EndBus == 0x41;
					Kernel::System::KTest::WriteResult(console,
						u8"ACPI MCFG nonzero StartBus normalizes base to first bus",
						normalized ? u8"PASS" : u8"FAIL");

					WriteDiagnosticUInt32LE(mcfg + 4, sizeof(mcfg));
					WriteDiagnosticUInt64LE(mcfg + 60, 0x90000000ull);
					WriteDiagnosticUInt16LE(mcfg + 68, 0);
					mcfg[70] = 0x41;
					mcfg[71] = 0x42;
					WriteDiagnosticAcpiChecksum(mcfg, sizeof(mcfg), 9);
					regionCount = 0;
					const auto overlapStatus = Kernel::IO::Pci::PciEcam::DiscoverRegions(
						&bootInformation, regions, 2, &regionCount);
					const BOOLEAN overlapRejected = overlapStatus == Kernel::IO::Pci::PciEcamStatus::InvalidAddress &&
						regionCount == 0;
					Kernel::System::KTest::WriteResult(console,
						u8"PCI ECAM rejects overlapping or contradictory firmware regions",
						overlapRejected ? u8"PASS" : u8"FAIL");
					return normalized && overlapRejected;
				}

				UINT32 CalculateDiagnosticCrc32(const UINT8* bytes, UINTN size)
				{
					UINT32 crc = 0xFFFFFFFFU;
					for (UINTN index = 0; index < size; ++index)
					{
						crc ^= bytes[index];
						for (UINTN bit = 0; bit < 8; ++bit)
							crc = (crc >> 1) ^ ((crc & 1) != 0 ? 0xEDB88320U : 0U);
					}
					return crc ^ 0xFFFFFFFFU;
				}

				void FinalizeDiagnosticGptCrcs(PartitionDiagnosticDisk& disk)
				{
					UINT8* const header = disk.Bytes + PartitionDiagnosticBlockSize;
					UINT8* const entries = disk.Bytes + 2 * PartitionDiagnosticBlockSize;
					WriteDiagnosticUInt32LE(header + 88, CalculateDiagnosticCrc32(entries, PartitionDiagnosticBlockSize));
					WriteDiagnosticUInt32LE(header + 16, 0);
					WriteDiagnosticUInt32LE(header + 16, CalculateDiagnosticCrc32(header, 92));
				}

				void BuildDiagnosticGpt(PartitionDiagnosticDisk& disk, UINT32 entryCount = 4)
				{
					for (UINTN index = 0; index < sizeof(disk.Bytes); ++index)
						disk.Bytes[index] = 0;
					UINT8* const mbr = disk.Bytes;
					mbr[446 + 4] = 0xEE;
					WriteDiagnosticUInt32LE(mbr + 446 + 8, 1);
					WriteDiagnosticUInt32LE(mbr + 446 + 12, PartitionDiagnosticBlockCount - 1);
					mbr[510] = 0x55;
					mbr[511] = 0xAA;

					UINT8* const header = disk.Bytes + PartitionDiagnosticBlockSize;
					constexpr UINT8 signature[] = { 'E', 'F', 'I', ' ', 'P', 'A', 'R', 'T' };
					for (UINTN index = 0; index < sizeof(signature); ++index)
						header[index] = signature[index];
					WriteDiagnosticUInt32LE(header + 8, 0x00010000U);
					WriteDiagnosticUInt32LE(header + 12, 92);
					WriteDiagnosticUInt64LE(header + 24, 1);
					WriteDiagnosticUInt64LE(header + 32, PartitionDiagnosticBlockCount - 1);
					WriteDiagnosticUInt64LE(header + 40, 3);
					WriteDiagnosticUInt64LE(header + 48, PartitionDiagnosticBlockCount - 2);
					WriteDiagnosticUInt64LE(header + 72, 2);
					WriteDiagnosticUInt32LE(header + 80, entryCount);
					WriteDiagnosticUInt32LE(header + 84, 128);

					UINT8* const entries = disk.Bytes + 2 * PartitionDiagnosticBlockSize;
					entries[0] = 1;
					WriteDiagnosticUInt64LE(entries + 32, 3);
					WriteDiagnosticUInt64LE(entries + 40, 4);
					entries[128] = 1;
					WriteDiagnosticUInt64LE(entries + 128 + 32, 6);
					WriteDiagnosticUInt64LE(entries + 128 + 40, 7);
					FinalizeDiagnosticGptCrcs(disk);
				}

				void SetDiagnosticMbrEntry(UINT8* mbr, UINTN index, UINT8 type, UINT32 start, UINT32 count)
				{
					UINT8* const entry = mbr + 446 + index * 16;
					entry[4] = type;
					WriteDiagnosticUInt32LE(entry + 8, start);
					WriteDiagnosticUInt32LE(entry + 12, count);
				}

				void SetDiagnosticMbrSignature(UINT8* mbr)
				{
					mbr[510] = 0x55;
					mbr[511] = 0xAA;
				}

				void BuildExpectedF01Sector(UINT64 lba, UINT8 sector[F01BlockSize])
				{
					for (UINTN index = 0; index < F01BlockSize; ++index)
						sector[index] = 0;

					if (lba == 0)
					{
						sector[446 + 4] = 0xEE;
						WriteDiagnosticUInt32LE(sector + 446 + 8, 1);
						WriteDiagnosticUInt32LE(sector + 446 + 12,
							static_cast<UINT32>(F01BlockCount - 1));
						sector[510] = 0x55;
						sector[511] = 0xAA;
						return;
					}

					if (lba == 1 || lba == F01BlockCount - 1)
					{
						constexpr UINT8 signature[] = { 'E', 'F', 'I', ' ', 'P', 'A', 'R', 'T' };
						constexpr UINT8 diskGuid[16] = {
							0x14, 0x6C, 0xA1, 0x39, 0x52, 0x07, 0x4B, 0xD8,
							0x91, 0x2F, 0xE0, 0x5A, 0x73, 0xC4, 0x08, 0x66
						};
						UINT8 emptyEntries[F01BlockSize]{};
						for (UINTN index = 0; index < sizeof(signature); ++index)
							sector[index] = signature[index];
						WriteDiagnosticUInt32LE(sector + 8, 0x00010000U);
						WriteDiagnosticUInt32LE(sector + 12, 92);
						WriteDiagnosticUInt64LE(sector + 24, lba);
						WriteDiagnosticUInt64LE(sector + 32, lba == 1 ? F01BlockCount - 1 : 1);
						WriteDiagnosticUInt64LE(sector + 40, 34);
						WriteDiagnosticUInt64LE(sector + 48, F01BlockCount - 3);
						for (UINTN index = 0; index < sizeof(diskGuid); ++index)
							sector[56 + index] = diskGuid[index];
						WriteDiagnosticUInt64LE(sector + 72, lba == 1 ? 2 : F01BlockCount - 2);
						WriteDiagnosticUInt32LE(sector + 80, 4);
						WriteDiagnosticUInt32LE(sector + 84, 128);
						WriteDiagnosticUInt32LE(sector + 88, CalculateDiagnosticCrc32(emptyEntries, sizeof(emptyEntries)));
						WriteDiagnosticUInt32LE(sector + 16, CalculateDiagnosticCrc32(sector, 92));
						return;
					}

					if (lba == 2 || lba == F01BlockCount - 2)
						return;

					for (UINTN index = 0; index < F01BlockSize; ++index)
						sector[index] = static_cast<UINT8>((lba * 37 + index * 13 + 0x5D) & 0xFF);
					if (lba == 34)
					{
						constexpr UINT8 fixtureMarker[] = { 'M', 'Y', 'O', 'S', 'F', '0', '1', '!' };
						for (UINTN index = 0; index < sizeof(fixtureMarker); ++index)
							sector[index] = fixtureMarker[index];
					}
				}

				BOOLEAN IsExpectedF01Payload(const UINT8* actual, UINT64 firstLba, UINTN blockCount)
				{
					UINT8 expected[F01BlockSize]{};
					for (UINTN block = 0; block < blockCount; ++block)
					{
						BuildExpectedF01Sector(firstLba + block, expected);
						for (UINTN offset = 0; offset < F01BlockSize; ++offset)
							if (actual[block * F01BlockSize + offset] != expected[offset])
								return FALSE;
					}
					return TRUE;
				}

				BOOLEAN RunF01RawImageDiagnostics(Kernel::System::Console& console)
				{
#if defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
					using Kernel::IO::BlockDevice;
					using Kernel::IO::BlockIoStatus;

					BlockDevice* fixture = nullptr;
					UINT8 probe[F01BlockSize]{};
#if defined(KERNEL_ARCH_X64)
					using Kernel::IO::Drivers::AhciController;
					for (UINTN deviceIndex = 0; deviceIndex < AhciController::GetDeviceCount(); ++deviceIndex)
					{
						BlockDevice* device = AhciController::GetDevice(deviceIndex);
						if (device == nullptr || device->BlockSize != F01BlockSize || device->BlockCount != F01BlockCount ||
							device->ReadBlocks(34, 1, probe) != BlockIoStatus::Success)
							continue;
						constexpr UINT8 fixtureMarker[] = { 'M', 'Y', 'O', 'S', 'F', '0', '1', '!' };
						BOOLEAN markerMatches = TRUE;
						for (UINTN index = 0; index < sizeof(fixtureMarker); ++index)
							if (probe[index] != fixtureMarker[index]) markerMatches = FALSE;
						if (markerMatches)
						{
							fixture = device;
							break;
						}
					}
#else
					using Kernel::IO::Drivers::VirtioBlockController;
					for (UINTN deviceIndex = 0; deviceIndex < VirtioBlockController::GetDeviceCount(); ++deviceIndex)
					{
						BlockDevice* device = VirtioBlockController::GetDevice(deviceIndex);
						if (device == nullptr || device->BlockSize != F01BlockSize || device->BlockCount != F01BlockCount ||
							device->ReadBlocks(34, 1, probe) != BlockIoStatus::Success)
							continue;
						constexpr UINT8 fixtureMarker[] = { 'M', 'Y', 'O', 'S', 'F', '0', '1', '!' };
						BOOLEAN markerMatches = TRUE;
						for (UINTN index = 0; index < sizeof(fixtureMarker); ++index)
							if (probe[index] != fixtureMarker[index]) markerMatches = FALSE;
						if (markerMatches)
						{
							fixture = device;
							break;
						}
					}
#endif
					if (fixture == nullptr)
					{
						Kernel::System::KTest::WriteResult(console, u8"optional F01 storage fixture",
							u8"SKIP (not attached; fixture-backed checks not run)");
						return TRUE;
					}

					const BlockIoStatus firstReadStatus = fixture->ReadBlocks(0, F01FirstReadBlockCount, g_f01ReadBuffer);
					const BOOLEAN firstReadMatches = firstReadStatus == BlockIoStatus::Success &&
						IsExpectedF01Payload(g_f01ReadBuffer, 0, F01FirstReadBlockCount);
					const UINTN remainingBlockCount = F01BlockCount - F01FirstReadBlockCount;
					const BlockIoStatus finalReadStatus = firstReadMatches
						? fixture->ReadBlocks(F01FirstReadBlockCount, remainingBlockCount, g_f01ReadBuffer)
						: BlockIoStatus::IoError;
					const BOOLEAN finalReadMatches = finalReadStatus == BlockIoStatus::Success &&
						IsExpectedF01Payload(g_f01ReadBuffer, F01FirstReadBlockCount, remainingBlockCount);
					const BOOLEAN payloadMatches = firstReadMatches && finalReadMatches;
#if defined(KERNEL_ARCH_ARM64)
					const BOOLEAN readOnlyPassed = fixture->IsReadOnly &&
						fixture->WriteBlocks(0, 1, probe) == BlockIoStatus::ReadOnly;
#endif
					Kernel::System::KTest::WriteResult(console,
#if defined(KERNEL_ARCH_X64)
						u8"deterministic AHCI raw-image payload and partial reads",
#else
						u8"deterministic VirtIO raw-image payload and partial reads",
#endif
						payloadMatches ? u8"PASS" : u8"FAIL");

					Kernel::IO::Partitions::PartitionInfo partitions[1]{};
					UINTN partitionCount = 0;
					const BlockIoStatus partitionStatus = Kernel::IO::Partitions::PartitionParser::QueryMap(
						*fixture, partitions, 1, &partitionCount);
					const BOOLEAN gptValid = partitionStatus == BlockIoStatus::Success && partitionCount == 0;
					Kernel::System::KTest::WriteResult(console,
#if defined(KERNEL_ARCH_X64)
						u8"deterministic AHCI raw-image GPT metadata",
#else
						u8"deterministic VirtIO raw-image GPT metadata",
#endif
						gptValid ? u8"PASS" : u8"FAIL");

#if defined(KERNEL_ARCH_X64)
					const BOOLEAN dmaLimitPassed = AhciController::VerifyDma32AddressCeilingForTesting();
					Kernel::System::KTest::WriteResult(console,
						u8"AHCI DMA allocation enforces the 32-bit address ceiling",
						dmaLimitPassed ? u8"PASS" : u8"FAIL");

					const BOOLEAN timeoutBounded = AhciController::VerifyCommandTimeoutForTesting();
					Kernel::System::KTest::WriteResult(console,
						u8"AHCI command timeout returns failure",
						timeoutBounded ? u8"PASS" : u8"FAIL");
					return payloadMatches && gptValid && dmaLimitPassed && timeoutBounded;
#else
					Kernel::System::KTest::WriteResult(console, u8"VirtIO block device rejects writes",
						readOnlyPassed ? u8"PASS" : u8"FAIL");
					return payloadMatches && gptValid && readOnlyPassed;
#endif
#else
					(void)console;
					return TRUE;
#endif
                                }

								void FillPartitionDiagnosticDiskPattern()
								{
									ResetPartitionDiagnosticDisk();
									for (UINTN block = 0; block < PartitionDiagnosticBlockCount; ++block)
										for (UINTN offset = 0; offset < PartitionDiagnosticBlockSize; ++offset)
											g_partitionDiagnosticDisk.Bytes[block * PartitionDiagnosticBlockSize + offset] = static_cast<UINT8>(block * 7 + offset);
								}

								BOOLEAN RunF02PartitionAndCacheDiagnostics(Kernel::System::Console& console, const Kernel::IO::BlockDevice& parent)
								{
									using Kernel::IO::BlockIoStatus;
									using Kernel::IO::Partitions::PartitionBlockDevice;
									using Kernel::IO::Partitions::PartitionInfo;
									using Kernel::IO::Partitions::PartitionParser;

									PartitionInfo partitions[2]{};
									UINTN partitionCount = 0;

									BuildDiagnosticGpt(g_partitionDiagnosticDisk);
									g_partitionDiagnosticDisk.Bytes[PartitionDiagnosticBlockSize + 16] ^= 1;
									BlockIoStatus status = PartitionParser::QueryMap(parent, partitions, 2, &partitionCount);
									const BOOLEAN badHeaderCrcRejected = status == BlockIoStatus::IoError && partitionCount == 0;
									Kernel::System::KTest::WriteResult(console, u8"GPT header CRC rejection", badHeaderCrcRejected ? u8"PASS" : u8"FAIL");

									BuildDiagnosticGpt(g_partitionDiagnosticDisk);
									g_partitionDiagnosticDisk.Bytes[2 * PartitionDiagnosticBlockSize + 100] ^= 1;
									partitionCount = 0;
									status = PartitionParser::QueryMap(parent, partitions, 2, &partitionCount);
									const BOOLEAN badArrayCrcRejected = status == BlockIoStatus::IoError && partitionCount == 0;
									Kernel::System::KTest::WriteResult(console, u8"GPT entry-array CRC rejection", badArrayCrcRejected ? u8"PASS" : u8"FAIL");

									BuildDiagnosticGpt(g_partitionDiagnosticDisk, 4097);
									partitionCount = 0;
									status = PartitionParser::QueryMap(parent, partitions, 2, &partitionCount);
									const BOOLEAN oversizedArrayRejected = status == BlockIoStatus::IoError && partitionCount == 0;
									Kernel::System::KTest::WriteResult(console, u8"GPT oversized entry-array rejection", oversizedArrayRejected ? u8"PASS" : u8"FAIL");

									BuildDiagnosticGpt(g_partitionDiagnosticDisk);
									UINT8* const gptEntries = g_partitionDiagnosticDisk.Bytes + 2 * PartitionDiagnosticBlockSize;
									WriteDiagnosticUInt64LE(gptEntries + 128 + 32, 4);
									WriteDiagnosticUInt64LE(gptEntries + 128 + 40, 5);
									FinalizeDiagnosticGptCrcs(g_partitionDiagnosticDisk);
									partitionCount = 0;
									status = PartitionParser::QueryMap(parent, partitions, 2, &partitionCount);
									const BOOLEAN gptOverlapRejected = status == BlockIoStatus::IoError && partitionCount == 0;
									Kernel::System::KTest::WriteResult(console, u8"GPT overlapping partition rejection", gptOverlapRejected ? u8"PASS" : u8"FAIL");

									BuildDiagnosticGpt(g_partitionDiagnosticDisk);
									PartitionInfo unchanged{};
									unchanged.Scheme = Kernel::IO::Partitions::PartitionScheme::MBR;
									unchanged.StartingLba = 0x1234;
									partitionCount = 0;
									status = PartitionParser::QueryMap(parent, &unchanged, 1, &partitionCount);
									const BOOLEAN gptCapacityRejected = status == BlockIoStatus::BufferTooSmall && partitionCount == 2 &&
																		unchanged.Scheme == Kernel::IO::Partitions::PartitionScheme::MBR && unchanged.StartingLba == 0x1234;
									Kernel::System::KTest::WriteResult(console,
																	   u8"GPT insufficient output capacity "
																	   u8"preserves buffer",
																	   gptCapacityRejected ? u8"PASS" : u8"FAIL");

									BuildDiagnosticGpt(g_partitionDiagnosticDisk);
									WriteDiagnosticUInt64LE(gptEntries + 40, PartitionDiagnosticBlockCount - 1);
									FinalizeDiagnosticGptCrcs(g_partitionDiagnosticDisk);
									partitionCount = 0;
									status = PartitionParser::QueryMap(parent, partitions, 2, &partitionCount);
									const BOOLEAN gptOutOfRangeRejected = status == BlockIoStatus::IoError && partitionCount == 0;
									Kernel::System::KTest::WriteResult(console, u8"GPT out-of-range partition rejection", gptOutOfRangeRejected ? u8"PASS" : u8"FAIL");

									ResetPartitionDiagnosticDisk();
									UINT8* mbr = g_partitionDiagnosticDisk.Bytes;
									SetDiagnosticMbrEntry(mbr, 0, 0x83, 1, 4);
									SetDiagnosticMbrEntry(mbr, 1, 0x0C, 3, 2);
									SetDiagnosticMbrSignature(mbr);
									partitionCount = 0;
									status = PartitionParser::QueryMap(parent, partitions, 2, &partitionCount);
									const BOOLEAN mbrOverlapRejected = status == BlockIoStatus::IoError && partitionCount == 0;
									Kernel::System::KTest::WriteResult(console, u8"MBR overlapping partition rejection", mbrOverlapRejected ? u8"PASS" : u8"FAIL");

									ResetPartitionDiagnosticDisk();
									mbr = g_partitionDiagnosticDisk.Bytes;
									SetDiagnosticMbrEntry(mbr, 0, 0x0F, 1, 20);
									SetDiagnosticMbrSignature(mbr);
									UINT8* const firstEbr = mbr + PartitionDiagnosticBlockSize;
									UINT8* const secondEbr = mbr + 6 * PartitionDiagnosticBlockSize;
									SetDiagnosticMbrEntry(firstEbr, 0, 0x83, 1, 2);
									SetDiagnosticMbrEntry(firstEbr, 1, 0x0F, 5, 15);
									SetDiagnosticMbrSignature(firstEbr);
									SetDiagnosticMbrEntry(secondEbr, 1, 0x0F, 5, 15);
									SetDiagnosticMbrSignature(secondEbr);
									partitionCount = 0;
									status = PartitionParser::QueryMap(parent, partitions, 2, &partitionCount);
									const BOOLEAN ebrLoopRejected = status == BlockIoStatus::IoError && partitionCount == 0;
									Kernel::System::KTest::WriteResult(console, u8"extended-MBR loop rejection", ebrLoopRejected ? u8"PASS" : u8"FAIL");

									PartitionInfo outsideParent{};
									outsideParent.StartingLba = PartitionDiagnosticBlockCount - 1;
									outsideParent.SectorCount = 2;
									PartitionBlockDevice invalidPartition;
									const BlockIoStatus parentBoundsStatus = PartitionBlockDevice::Create(parent, outsideParent, &invalidPartition);
									const BOOLEAN parentBoundsRejected = parentBoundsStatus == BlockIoStatus::OutOfRange;
									Kernel::System::KTest::WriteResult(console,
																	   u8"partition device rejects parent-bound "
																	   u8"extent",
																	   parentBoundsRejected ? u8"PASS" : u8"FAIL");

									const BOOLEAN partitionDiagnosticsPassed = badHeaderCrcRejected && badArrayCrcRejected && oversizedArrayRejected && gptOverlapRejected &&
																			   gptCapacityRejected && gptOutOfRangeRejected && mbrOverlapRejected && ebrLoopRejected &&
																			   parentBoundsRejected;

									const Kernel::IO::BlockDevice writableParent = {&g_partitionDiagnosticDisk, &PartitionDiagnosticOperations, PartitionDiagnosticBlockCount,
																					PartitionDiagnosticBlockSize, FALSE};
									UINT8 cacheMemory[2 * PartitionDiagnosticBlockSize]{};
									UINT8 block[PartitionDiagnosticBlockSize]{};
									FillPartitionDiagnosticDiskPattern();
									Kernel::IO::BlockCacheDevice hitCache;
									BlockIoStatus cacheStatus = hitCache.Initialize(writableParent, cacheMemory, sizeof(cacheMemory));
									Kernel::IO::BlockDevice* cacheDevice = hitCache.GetDevice();
									const BlockIoStatus firstHitRead =
										cacheStatus == BlockIoStatus::Success && cacheDevice != nullptr ? cacheDevice->ReadBlocks(3, 1, block) : BlockIoStatus::NotReady;
									const BlockIoStatus secondHitRead = cacheDevice != nullptr ? cacheDevice->ReadBlocks(3, 1, block) : BlockIoStatus::NotReady;
									const BOOLEAN cacheHitPassed = firstHitRead == BlockIoStatus::Success && secondHitRead == BlockIoStatus::Success &&
																   g_partitionDiagnosticDisk.ReadCount == 1 &&
																   g_partitionDiagnosticDisk.BytesRead == PartitionDiagnosticBlockSize && block[0] == static_cast<UINT8>(3 * 7);
									Kernel::System::KTest::WriteResult(console, u8"block cache hit avoids backing I/O", cacheHitPassed ? u8"PASS" : u8"FAIL");

									FillPartitionDiagnosticDiskPattern();
									Kernel::IO::BlockCacheDevice evictionCache;
									cacheStatus = evictionCache.Initialize(writableParent, cacheMemory, sizeof(cacheMemory));
									cacheDevice = evictionCache.GetDevice();
									BOOLEAN evictionReadsPassed = cacheStatus == BlockIoStatus::Success && cacheDevice != nullptr;
									for (UINT64 lba = 0; evictionReadsPassed && lba < 3; ++lba)
										evictionReadsPassed = cacheDevice->ReadBlocks(lba, 1, block) == BlockIoStatus::Success;
									if (evictionReadsPassed)
										evictionReadsPassed = cacheDevice->ReadBlocks(0, 1, block) == BlockIoStatus::Success;
									evictionReadsPassed = evictionReadsPassed && g_partitionDiagnosticDisk.ReadCount == 4 &&
														  g_partitionDiagnosticDisk.BytesRead == 4 * PartitionDiagnosticBlockSize && block[0] == 0;
									Kernel::System::KTest::WriteResult(console,
																	   u8"block cache eviction reloads evicted "
																	   u8"block",
																	   evictionReadsPassed ? u8"PASS" : u8"FAIL");

									FillPartitionDiagnosticDiskPattern();
									Kernel::IO::BlockCacheDevice bypassCache;
									cacheStatus = bypassCache.Initialize(writableParent, cacheMemory, sizeof(cacheMemory));
									cacheDevice = bypassCache.GetDevice();
									UINT8
									largeRead[3 * PartitionDiagnosticBlockSize]{};
									const BlockIoStatus bypassStatus =
										cacheStatus == BlockIoStatus::Success && cacheDevice != nullptr ? cacheDevice->ReadBlocks(10, 3, largeRead) : BlockIoStatus::NotReady;
									const BlockIoStatus bypassFollowupStatus = cacheDevice != nullptr ? cacheDevice->ReadBlocks(11, 1, block) : BlockIoStatus::NotReady;
									const BOOLEAN bypassPassed =
										bypassStatus == BlockIoStatus::Success && bypassFollowupStatus == BlockIoStatus::Success && g_partitionDiagnosticDisk.ReadCount == 2 &&
										g_partitionDiagnosticDisk.BytesRead == 4 * PartitionDiagnosticBlockSize && largeRead[0] == static_cast<UINT8>(10 * 7) &&
										largeRead[2 * PartitionDiagnosticBlockSize] == static_cast<UINT8>(12 * 7) && block[0] == static_cast<UINT8>(11 * 7);
									Kernel::System::KTest::WriteResult(console,
																	   u8"block cache bypass preserves I/O "
																	   u8"counts and bytes",
																	   bypassPassed ? u8"PASS" : u8"FAIL");

									FillPartitionDiagnosticDiskPattern();
									Kernel::IO::BlockCacheDevice writeCache;
									cacheStatus = writeCache.Initialize(writableParent, cacheMemory, sizeof(cacheMemory));
									cacheDevice = writeCache.GetDevice();
									const BlockIoStatus cachedBeforeWrite =
										cacheStatus == BlockIoStatus::Success && cacheDevice != nullptr ? cacheDevice->ReadBlocks(5, 1, block) : BlockIoStatus::NotReady;
									UINT8 writeBuffer[PartitionDiagnosticBlockSize]{};
									for (UINTN index = 0; index < sizeof(writeBuffer); ++index)
										writeBuffer[index] = 0x6C;
									writeBuffer[0] = 0xE7;
									const BlockIoStatus writeStatus = cacheDevice != nullptr ? cacheDevice->WriteBlocks(5, 1, writeBuffer) : BlockIoStatus::NotReady;
									const BlockIoStatus readAfterWrite = cacheDevice != nullptr ? cacheDevice->ReadBlocks(5, 1, block) : BlockIoStatus::NotReady;
									const BOOLEAN writeInvalidationPassed =
										cachedBeforeWrite == BlockIoStatus::Success && writeStatus == BlockIoStatus::Success && readAfterWrite == BlockIoStatus::Success &&
										g_partitionDiagnosticDisk.ReadCount == 2 && g_partitionDiagnosticDisk.WriteCount == 1 &&
										g_partitionDiagnosticDisk.BytesRead == 2 * PartitionDiagnosticBlockSize &&
										g_partitionDiagnosticDisk.BytesWritten == PartitionDiagnosticBlockSize && block[0] == 0xE7 && block[1] == 0x6C;
									Kernel::System::KTest::WriteResult(console,
																	   u8"block cache write invalidates stale "
																	   u8"data",
																	   writeInvalidationPassed ? u8"PASS" : u8"FAIL");

									return partitionDiagnosticsPassed && cacheHitPassed && evictionReadsPassed && bypassPassed && writeInvalidationPassed;
								}
			}

			BOOLEAN
			RunPartitionDiagnostics(Console& console)
			{
				using Kernel::IO::BlockDevice;
				using Kernel::IO::BlockIoStatus;
				using Kernel::IO::Partitions::PartitionBlockDevice;
				using Kernel::IO::Partitions::PartitionInfo;
				using Kernel::IO::Partitions::PartitionParser;
				using Kernel::IO::Partitions::PartitionScheme;

				const BOOLEAN ecamDiagnosticsPassed = RunPciEcamFirmwareDiagnostics(console);
				ResetPartitionDiagnosticDisk();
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

				const BlockDevice parent = {&g_partitionDiagnosticDisk, &PartitionDiagnosticOperations, PartitionDiagnosticBlockCount, PartitionDiagnosticBlockSize, TRUE};
				PartitionInfo partitions[2]{};
				UINTN partitionCount = 0;
				const BlockIoStatus parseStatus = PartitionParser::QueryMap(parent, partitions, 2, &partitionCount);
				const BOOLEAN parsed = parseStatus == BlockIoStatus::Success && partitionCount == 2 && partitions[0].Scheme == PartitionScheme::MBR &&
									   partitions[0].StartingLba == 1 && partitions[0].SectorCount == 3 && partitions[0].MbrType == 0x0C && partitions[1].StartingLba == 4 &&
									   partitions[1].SectorCount == 2;

				PartitionInfo unchanged{};
				unchanged.Scheme = PartitionScheme::GPT;
				unchanged.StartingLba = 0x1234;
				UINTN requiredCount = 0;
				const BlockIoStatus capacityStatus = PartitionParser::QueryMap(parent, &unchanged, 1, &requiredCount);
				const BOOLEAN capacityReported =
					capacityStatus == BlockIoStatus::BufferTooSmall && requiredCount == 2 && unchanged.Scheme == PartitionScheme::GPT && unchanged.StartingLba == 0x1234;

				PartitionBlockDevice partitionDevice;
				const BlockIoStatus createStatus = PartitionBlockDevice::Create(parent, partitions[0], &partitionDevice);
				UINT8 readBuffer[512]{};
				const UINTN readsBefore = g_partitionDiagnosticDisk.ReadCount;
				const BlockIoStatus inRangeStatus = createStatus == BlockIoStatus::Success ? partitionDevice.Device.ReadBlocks(1, 1, readBuffer) : BlockIoStatus::NotReady;
				const BOOLEAN translated = inRangeStatus == BlockIoStatus::Success && readBuffer[0] == 0xA5;
				const UINTN readsAfterTranslated = g_partitionDiagnosticDisk.ReadCount;
				const BlockIoStatus outOfRangeStatus = createStatus == BlockIoStatus::Success ? partitionDevice.Device.ReadBlocks(3, 1, readBuffer) : BlockIoStatus::NotReady;
				const BOOLEAN bounded =
					outOfRangeStatus == BlockIoStatus::OutOfRange && readsAfterTranslated == readsBefore + 1 && g_partitionDiagnosticDisk.ReadCount == readsAfterTranslated;

				Kernel::System::KTest::WriteResult(console,
												   u8"partition parser validates MBR "
												   u8"entries and capacity",
												   parsed && capacityReported ? u8"PASS" : u8"FAIL");
				Kernel::System::KTest::WriteResult(console,
												   u8"partition block device translates and "
												   u8"bounds reads",
												   translated && bounded ? u8"PASS" : u8"FAIL");

				WriteDiagnosticUInt32LE(mbr + 446 + 8, PartitionDiagnosticBlockCount - 1);
				WriteDiagnosticUInt32LE(mbr + 446 + 12, 3);
				partitionCount = 0;
				const BlockIoStatus invalidRangeStatus = PartitionParser::QueryMap(parent, partitions, 2, &partitionCount);
				const BOOLEAN invalidRangeRejected = invalidRangeStatus == BlockIoStatus::IoError && partitionCount == 0;
				Kernel::System::KTest::WriteResult(console,
												   u8"partition parser rejects "
												   u8"out-of-device extents",
												   invalidRangeRejected ? u8"PASS" : u8"FAIL");

				const BOOLEAN adversarialDiagnosticsPassed = RunF02PartitionAndCacheDiagnostics(console, parent);
				return ecamDiagnosticsPassed && parsed && capacityReported && translated && bounded &&
					invalidRangeRejected && adversarialDiagnosticsPassed;
			}

			BOOLEAN RunF01StorageDiagnostics(Console& console)
			{
				return RunF01RawImageDiagnostics(console);
			}

			BOOLEAN RunMonitorContextDiagnostics(Console& console)
			{
				alignas(8) MyOS::BootProtocol::MemoryRegion memoryMap[1]{};
				alignas(8) MyOS::BootProtocol::BootInformation bootInformation{};
				UINT32 pixels[4]{};
				bootInformation.Magic = MyOS::BootProtocol::BootInformationMagic;
				bootInformation.Version = MyOS::BootProtocol::BootInformationVersion;
				bootInformation.StructureSize = sizeof(bootInformation);
				bootInformation.CpuArchitecture = MyOS::BootProtocol::Architecture::X64;
				bootInformation.Flags = MyOS::BootProtocol::BootInformationFlags::AddressValuesArePhysical |
					MyOS::BootProtocol::BootInformationFlags::MemoryRegionsAreNormalized |
					MyOS::BootProtocol::BootInformationFlags::HasCurrentStackPointer |
					MyOS::BootProtocol::BootInformationFlags::HasFramebuffer;
				bootInformation.KernelImageBase = 0x100000;
				bootInformation.KernelImageSize = 0x1000;
				bootInformation.KernelEntryPoint = 0x100000;
				bootInformation.CurrentStackPointer = 0x8000;
				bootInformation.MemoryMapAddress = reinterpret_cast<UINT64>(memoryMap);
				bootInformation.MemoryRegionCount = 1;
				bootInformation.MemoryMapSize = sizeof(memoryMap);
				bootInformation.Framebuffer.BaseAddress = reinterpret_cast<UINT64>(pixels);
				bootInformation.Framebuffer.Size = sizeof(pixels);
				bootInformation.Framebuffer.Width = 2;
				bootInformation.Framebuffer.Height = 2;
				bootInformation.Framebuffer.PixelsPerScanLine = 2;
				bootInformation.Framebuffer.PixelFormat = Kernel::Graphics::PixelFormat::RedGreenBlueReserved8BitPerColor;

				Kernel::Graphics::MonitorContext monitor;
				const BOOLEAN initialAndRepeatedInitialization = monitor.Initialize(&bootInformation) &&
					monitor.Initialize(&bootInformation) && monitor.IsInitialized() &&
					monitor.GetFrameBuffer() == pixels && monitor.GetHorizontalResolution() == 2 &&
					monitor.GetVerticalResolution() == 2 && monitor.GetFrameBufferSize() == sizeof(pixels);

				auto invalidFramebuffer = bootInformation;
				invalidFramebuffer.Framebuffer.PixelsPerScanLine = 1;
				const BOOLEAN failedInitializationReset = !monitor.Initialize(&invalidFramebuffer) &&
					!monitor.IsInitialized() && monitor.GetCurrentMode() == nullptr &&
					monitor.GetFrameBuffer() == nullptr && monitor.GetHorizontalResolution() == 0;

				const BOOLEAN retryAfterFailure = monitor.Initialize(&bootInformation) && monitor.IsInitialized() &&
					monitor.GetFrameBuffer() == pixels;

				auto headlessBootInformation = bootInformation;
				headlessBootInformation.Flags = MyOS::BootProtocol::BootInformationFlags::AddressValuesArePhysical |
					MyOS::BootProtocol::BootInformationFlags::MemoryRegionsAreNormalized |
					MyOS::BootProtocol::BootInformationFlags::HasCurrentStackPointer;
				headlessBootInformation.Framebuffer = {};
				const BOOLEAN headlessRejectedWithoutStaleState = !monitor.Initialize(&headlessBootInformation) &&
					!monitor.IsInitialized() && monitor.GetCurrentMode() == nullptr &&
					monitor.GetFrameBuffer() == nullptr && monitor.GetFrameBufferSize() == 0;
				monitor.Terminate();

				const BOOLEAN passed = initialAndRepeatedInitialization && failedInitializationReset &&
					retryAfterFailure && headlessRejectedWithoutStaleState;
				Kernel::System::KTest::WriteResult(console, u8"monitor initialization retry and headless behavior",
					passed ? u8"PASS" : u8"FAIL");
				return passed;
			}
		}
	}
}
#endif
