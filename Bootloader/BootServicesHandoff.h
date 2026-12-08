#pragma once

#include <BootInformation.h>
#include <MemoryType.h>
#include <Protocols/Configuration/ConfigurationTable.h>
#include <SystemTable.h>

namespace Bootloader::Handoff
{
	namespace
	{
		BOOLEAN IsGuidEqual(const Efi::Guid& left, const Efi::Guid& right)
		{
			if (left.Data1 != right.Data1 || left.Data2 != right.Data2 || left.Data3 != right.Data3)
				return FALSE;
			for (UINTN index = 0; index < 8; ++index)
			{
				if (left.Data4[index] != right.Data4[index]) return FALSE;
			}
			return TRUE;
		}

		UINT64 FindAcpiRootPointer(const Efi::SystemTable* systemTable)
		{
			if (systemTable == nullptr || systemTable->ConfigurationTable == nullptr)
				return 0;

			for (UINTN index = 0; index < systemTable->NumberOfTableEntries; ++index)
			{
				const Efi::ConfigurationTable& entry = systemTable->ConfigurationTable[index];
				if (IsGuidEqual(entry.VendorGuid, Efi::AcpiTableGuid))
					return reinterpret_cast<UINT64>(entry.VendorTable);
			}
			for (UINTN index = 0; index < systemTable->NumberOfTableEntries; ++index)
			{
				const Efi::ConfigurationTable& entry = systemTable->ConfigurationTable[index];
				if (IsGuidEqual(entry.VendorGuid, Efi::ACPI_TABLE_GUID))
					return reinterpret_cast<UINT64>(entry.VendorTable);
			}
			return 0;
		}

		UINT64 FindDeviceTreeAddress(const Efi::SystemTable* systemTable)
		{
			if (systemTable == nullptr || systemTable->ConfigurationTable == nullptr)
				return 0;

			for (UINTN index = 0; index < systemTable->NumberOfTableEntries; ++index)
			{
				const Efi::ConfigurationTable& entry = systemTable->ConfigurationTable[index];
				if (IsGuidEqual(entry.VendorGuid, Efi::DtbTableGuid))
					return reinterpret_cast<UINT64>(entry.VendorTable);
			}
			return 0;
		}

		Boot::MemoryRegionType ClassifyMemoryRegion(UINT32 firmwareType, UINT64 attributes)
		{
			if ((attributes & static_cast<UINT64>(Efi::MemoryAttributes::Runtime)) != 0)
				return Boot::MemoryRegionType::FirmwareRuntime;
			if ((attributes & static_cast<UINT64>(Efi::MemoryAttributes::NV)) != 0)
				return Boot::MemoryRegionType::PersistentMemory;
			if ((attributes & static_cast<UINT64>(Efi::MemoryAttributes::SP)) != 0)
				return Boot::MemoryRegionType::Reserved;

			switch (static_cast<Efi::MemoryType>(firmwareType))
			{
			case Efi::MemoryType::LoaderCode:
			case Efi::MemoryType::LoaderData:
				return Boot::MemoryRegionType::Bootloader;
			case Efi::MemoryType::BootServicesCode:
			case Efi::MemoryType::BootServicesData:
				return Boot::MemoryRegionType::FirmwareBootReclaimable;
			case Efi::MemoryType::RuntimeServicesCode:
			case Efi::MemoryType::RuntimeServicesData:
				return Boot::MemoryRegionType::FirmwareRuntime;
			case Efi::MemoryType::ConventionalMemory:
				return Boot::MemoryRegionType::Usable;
			case Efi::MemoryType::ACPIReclaimMemory:
				return Boot::MemoryRegionType::AcpiTables;
			case Efi::MemoryType::ACPIMemoryNVS:
				return Boot::MemoryRegionType::AcpiNonVolatile;
			case Efi::MemoryType::MemoryMappedIO:
			case Efi::MemoryType::MemoryMappedIOPortSpace:
				return Boot::MemoryRegionType::MemoryMappedIO;
			case Efi::MemoryType::PersistentMemory:
				return Boot::MemoryRegionType::PersistentMemory;
			case Efi::MemoryType::UnusableMemory:
				return Boot::MemoryRegionType::Unusable;
			case Efi::MemoryType::UnacceptedMemoryType:
				return Boot::MemoryRegionType::Unaccepted;
			default:
				return Boot::MemoryRegionType::Reserved;
			}
		}

		struct HandoffBuffers
		{
			VOID_PTR MemoryMap = nullptr;
			VOID_PTR Regions = nullptr;
			VOID_PTR ReservedRanges = nullptr;
			UINTN MemoryMapCapacity = 0;
			UINTN RegionCapacity = 0;
			UINTN ReservedRangeCapacity = 0;
		};

		void CopyBootInformation(Boot::BootInformation* destination, const Boot::BootInformation* source)
		{
			auto* destinationBytes = reinterpret_cast<volatile UINT8*>(destination);
			const auto* sourceBytes = reinterpret_cast<const volatile UINT8*>(source);
			for (UINTN index = 0; index < sizeof(Boot::BootInformation); ++index)
				destinationBytes[index] = sourceBytes[index];
		}

		void ReleaseHandoffBuffers(Efi::Services::BootServices* services, HandoffBuffers& buffers)
		{
			if (buffers.ReservedRanges != nullptr) services->FreePool(buffers.ReservedRanges);
			if (buffers.Regions != nullptr) services->FreePool(buffers.Regions);
			if (buffers.MemoryMap != nullptr) services->FreePool(buffers.MemoryMap);
			buffers.MemoryMap = nullptr;
			buffers.Regions = nullptr;
			buffers.ReservedRanges = nullptr;
			buffers.MemoryMapCapacity = 0;
			buffers.RegionCapacity = 0;
			buffers.ReservedRangeCapacity = 0;
		}

		Efi::Status AllocateHandoffBuffers(
			Efi::Services::BootServices* services,
			UINTN requiredMapSize,
			UINTN descriptorSize,
			UINTN inputReservedRangeCount,
			UINTN bootModuleCount,
			HandoffBuffers& buffers)
		{
			constexpr UINTN mapSlackDescriptors = 8;
			const UINTN maximumValue = static_cast<UINTN>(-1);
			if (descriptorSize < sizeof(Efi::MemoryDescriptor) || descriptorSize > maximumValue / mapSlackDescriptors)
				return Efi::Status::BadBufferSize;

			const UINTN slack = descriptorSize * mapSlackDescriptors;
			if (requiredMapSize > maximumValue - slack)
				return Efi::Status::BadBufferSize;

			HandoffBuffers allocated{};
			allocated.MemoryMapCapacity = requiredMapSize + slack;
			allocated.RegionCapacity = allocated.MemoryMapCapacity / descriptorSize;
			if (allocated.RegionCapacity > maximumValue / sizeof(Boot::MemoryRegion) ||
				inputReservedRangeCount > maximumValue - bootModuleCount - 7 ||
				allocated.RegionCapacity > maximumValue - inputReservedRangeCount - bootModuleCount - 7)
				return Efi::Status::BadBufferSize;
			allocated.ReservedRangeCapacity = allocated.RegionCapacity + inputReservedRangeCount + bootModuleCount + 7;
			if (allocated.ReservedRangeCapacity > maximumValue / sizeof(Boot::ReservedRange))
				return Efi::Status::BadBufferSize;

			Efi::Status status = services->AllocatePool(Efi::MemoryType::LoaderData, allocated.MemoryMapCapacity, &allocated.MemoryMap);
			if (status == Efi::Status::Success && allocated.MemoryMap != nullptr)
				status = services->AllocatePool(Efi::MemoryType::LoaderData, allocated.RegionCapacity * sizeof(Boot::MemoryRegion), &allocated.Regions);
			if (status == Efi::Status::Success && allocated.Regions != nullptr)
				status = services->AllocatePool(Efi::MemoryType::LoaderData, allocated.ReservedRangeCapacity * sizeof(Boot::ReservedRange), &allocated.ReservedRanges);

			if (status != Efi::Status::Success || allocated.MemoryMap == nullptr || allocated.Regions == nullptr || allocated.ReservedRanges == nullptr)
			{
				ReleaseHandoffBuffers(services, allocated);
				return status == Efi::Status::Success ? Efi::Status::OutOfResources : status;
			}

			buffers.MemoryMap = allocated.MemoryMap;
			buffers.Regions = allocated.Regions;
			buffers.ReservedRanges = allocated.ReservedRanges;
			buffers.MemoryMapCapacity = allocated.MemoryMapCapacity;
			buffers.RegionCapacity = allocated.RegionCapacity;
			buffers.ReservedRangeCapacity = allocated.ReservedRangeCapacity;
			return Efi::Status::Success;
		}
	}

	inline UINT64 GetAcpiRootPointer(const Efi::SystemTable* systemTable)
	{
		return FindAcpiRootPointer(systemTable);
	}

	inline UINT64 GetDeviceTreeAddress(const Efi::SystemTable* systemTable)
	{
		return FindDeviceTreeAddress(systemTable);
	}

	// Produces a firmware-independent record. Call only when the kernel is ready to
	// stop using Boot Services; this helper itself does not invoke the kernel.
	inline Efi::Status ExitBootServices(
		Efi::Handle imageHandle,
		Efi::SystemTable* systemTable,
		const Boot::BootInformation& handoffDetails,
		BOOLEAN* bootServicesUnavailable,
		Boot::BootInformation** bootInformation)
	{
		constexpr UINTN maximumExitAttempts = 16;

		if (bootInformation == nullptr || bootServicesUnavailable == nullptr)
			return Efi::Status::InvalidParameter;
		*bootInformation = nullptr;
		*bootServicesUnavailable = FALSE;

		if (systemTable == nullptr || systemTable->BootServices == nullptr || imageHandle == nullptr)
			return Efi::Status::InvalidParameter;

		Efi::Services::BootServices* services = systemTable->BootServices;
		if (services->GetMemoryMap == nullptr || services->ExitBootServices == nullptr || services->AllocatePool == nullptr || services->FreePool == nullptr)
			return Efi::Status::Unsupported;
		if (systemTable->NumberOfTableEntries != 0 && systemTable->ConfigurationTable == nullptr)
			return Efi::Status::InvalidParameter;
		const UINTN maximumValue = static_cast<UINTN>(-1);
		if (handoffDetails.CpuArchitecture == Boot::Architecture::Unknown || handoffDetails.KernelImageBase == 0 ||
			handoffDetails.KernelImageSize == 0 || handoffDetails.KernelEntryPoint < handoffDetails.KernelImageBase ||
			handoffDetails.KernelImageSize > static_cast<UINT64>(-1) - handoffDetails.KernelImageBase ||
			handoffDetails.KernelEntryPoint - handoffDetails.KernelImageBase >= handoffDetails.KernelImageSize ||
			handoffDetails.CurrentStackPointer == 0 || handoffDetails.CurrentStackPointer > maximumValue ||
			(handoffDetails.PageTableRoot != 0 && (handoffDetails.PageTableRoot > maximumValue ||
				handoffDetails.PageTableRoot % 4096 != 0)))
			return Efi::Status::InvalidParameter;

		if (handoffDetails.KernelImageBase > maximumValue || handoffDetails.KernelImageSize > maximumValue - handoffDetails.KernelImageBase ||
			handoffDetails.ReservedRangeCount > maximumValue / sizeof(Boot::ReservedRange) ||
			(handoffDetails.ReservedRangeCount != 0 && (handoffDetails.ReservedRangesAddress == 0 ||
				handoffDetails.ReservedRangesAddress > maximumValue ||
				handoffDetails.ReservedRangesAddress % alignof(Boot::ReservedRange) != 0 ||
				handoffDetails.ReservedRangeCount * sizeof(Boot::ReservedRange) > maximumValue - handoffDetails.ReservedRangesAddress)) ||
			handoffDetails.BootModuleCount > maximumValue / sizeof(Boot::BootModule) ||
			(handoffDetails.BootModuleCount != 0 && (handoffDetails.BootModulesAddress == 0 || handoffDetails.BootModulesAddress > maximumValue ||
				handoffDetails.BootModulesAddress % alignof(Boot::BootModule) != 0 ||
				handoffDetails.BootModuleCount * sizeof(Boot::BootModule) > maximumValue - handoffDetails.BootModulesAddress)))
			return Efi::Status::InvalidParameter;

		const auto* requestedRanges = handoffDetails.ReservedRangeCount == 0 ? nullptr :
			reinterpret_cast<const Boot::ReservedRange*>(static_cast<UINTN>(handoffDetails.ReservedRangesAddress));
		for (UINT64 index = 0; index < handoffDetails.ReservedRangeCount; ++index)
		{
			const Boot::ReservedRange& range = requestedRanges[index];
			const UINT32 knownFlags = static_cast<UINT32>(Boot::ReservedRangeFlags::PreserveUntilKernelOwns) |
				static_cast<UINT32>(Boot::ReservedRangeFlags::ReclaimableAfterBootInformationCopied) |
				static_cast<UINT32>(Boot::ReservedRangeFlags::NeverReclaim);
			if (range.Size == 0 || range.BaseAddress > maximumValue || range.Size > maximumValue - range.BaseAddress ||
				static_cast<UINT32>(range.Type) > static_cast<UINT32>(Boot::ReservedRangeType::Other) ||
				(static_cast<UINT32>(range.Flags) & ~knownFlags) != 0)
				return Efi::Status::InvalidParameter;
		}

		const auto* modules = handoffDetails.BootModuleCount == 0 ? nullptr :
			reinterpret_cast<const Boot::BootModule*>(static_cast<UINTN>(handoffDetails.BootModulesAddress));
		for (UINT64 index = 0; index < handoffDetails.BootModuleCount; ++index)
		{
			const Boot::BootModule& module = modules[index];
			const UINT32 moduleFlags = static_cast<UINT32>(module.Flags);
			const UINT32 knownModuleFlags = static_cast<UINT32>(Boot::BootModuleFlags::Required) |
				static_cast<UINT32>(Boot::BootModuleFlags::Optional);
			if (module.PhysicalAddress == 0 || module.FileSize == 0 || module.AllocationSize < module.FileSize ||
				module.PhysicalAddress > maximumValue || module.AllocationSize > maximumValue - module.PhysicalAddress ||
				static_cast<UINT32>(module.Type) > static_cast<UINT32>(Boot::BootModuleType::BinaryData) ||
				(moduleFlags & ~knownModuleFlags) != 0 || moduleFlags == knownModuleFlags)
				return Efi::Status::InvalidParameter;
		}

		const UINT64 reservedRangesSize = handoffDetails.ReservedRangeCount * sizeof(Boot::ReservedRange);
		const UINT64 bootModulesSize = handoffDetails.BootModuleCount * sizeof(Boot::BootModule);
		const auto overlaps = [](UINT64 firstBase, UINT64 firstSize, UINT64 secondBase, UINT64 secondSize)
		{
			return firstBase < secondBase + secondSize && secondBase < firstBase + firstSize;
		};
		const UINT64 handoffDetailsAddress = reinterpret_cast<UINT64>(&handoffDetails);
		if ((handoffDetails.ReservedRangeCount != 0 && overlaps(handoffDetailsAddress, sizeof(handoffDetails),
			handoffDetails.ReservedRangesAddress, reservedRangesSize)) ||
			(handoffDetails.BootModuleCount != 0 && overlaps(handoffDetailsAddress, sizeof(handoffDetails),
				handoffDetails.BootModulesAddress, bootModulesSize)) ||
			(handoffDetails.ReservedRangeCount != 0 && handoffDetails.BootModuleCount != 0 &&
				overlaps(handoffDetails.ReservedRangesAddress, reservedRangesSize,
					handoffDetails.BootModulesAddress, bootModulesSize)))
			return Efi::Status::InvalidParameter;
		for (UINT64 index = 0; index < handoffDetails.BootModuleCount; ++index)
		{
			const Boot::BootModule& module = modules[index];
			if (overlaps(module.PhysicalAddress, module.AllocationSize, handoffDetailsAddress, sizeof(handoffDetails)) ||
				(handoffDetails.ReservedRangeCount != 0 && overlaps(module.PhysicalAddress, module.AllocationSize,
					handoffDetails.ReservedRangesAddress, reservedRangesSize)) ||
				overlaps(module.PhysicalAddress, module.AllocationSize, handoffDetails.BootModulesAddress, bootModulesSize))
				return Efi::Status::InvalidParameter;
		}

		VOID_PTR informationBuffer = nullptr;
		Efi::Status status = services->AllocatePool(Efi::MemoryType::LoaderData, sizeof(Boot::BootInformation), &informationBuffer);
		if (status != Efi::Status::Success || informationBuffer == nullptr)
			return status == Efi::Status::Success ? Efi::Status::OutOfResources : status;

		HandoffBuffers buffers{};
		const auto releaseAllocations = [&]
		{
			ReleaseHandoffBuffers(services, buffers);
			services->FreePool(informationBuffer);
		};
		BOOLEAN exitAttemptFailed = FALSE;
		const auto releaseAllocationsIfSafe = [&]
		{
			// After a failed ExitBootServices call, only GetMemoryMap and ExitBootServices remain safe.
			if (!exitAttemptFailed)
				releaseAllocations();
		};

		auto* info = static_cast<Boot::BootInformation*>(informationBuffer);
		CopyBootInformation(info, &handoffDetails);
		info->Magic = MyOS::BootProtocol::BootInformationMagic;
		info->Version = Boot::BootInformationVersion;
		info->StructureSize = sizeof(Boot::BootInformation);
		info->Flags = info->Flags | Boot::BootInformationFlags::AddressValuesArePhysical |
			Boot::BootInformationFlags::MemoryRegionsAreNormalized;
		if (info->Framebuffer.BaseAddress != 0)
			info->Flags = info->Flags | Boot::BootInformationFlags::HasFramebuffer;
		if (info->AcpiRootPointer == 0)
			info->AcpiRootPointer = FindAcpiRootPointer(systemTable);
		if (info->DeviceTreeAddress == 0)
			info->DeviceTreeAddress = FindDeviceTreeAddress(systemTable);

		UINTN requiredSize = 0;
		UINTN mapKey = 0;
		UINTN descriptorSize = 0;
		UINT32 descriptorVersion = 0;
		status = services->GetMemoryMap(&requiredSize, nullptr, &mapKey, &descriptorSize, &descriptorVersion);
		if (status != Efi::Status::BufferTooSmall || descriptorSize < sizeof(Efi::MemoryDescriptor))
		{
			releaseAllocations();
			return status == Efi::Status::Success ? Efi::Status::CompromisedData : status;
		}
		status = AllocateHandoffBuffers(services, requiredSize, descriptorSize,
			static_cast<UINTN>(handoffDetails.ReservedRangeCount), static_cast<UINTN>(handoffDetails.BootModuleCount), buffers);
		if (status != Efi::Status::Success)
		{
			releaseAllocations();
			return status;
		}

		for (UINTN attempt = 0; attempt < maximumExitAttempts; ++attempt)
		{
			UINTN mapSize = buffers.MemoryMapCapacity;
			status = services->GetMemoryMap(
				&mapSize,
				static_cast<Efi::MemoryDescriptor*>(buffers.MemoryMap),
				&mapKey,
				&descriptorSize,
				&descriptorVersion);
			if (status == Efi::Status::BufferTooSmall)
			{
				if (exitAttemptFailed)
					return status;
				if (descriptorSize < sizeof(Efi::MemoryDescriptor) || mapSize <= buffers.MemoryMapCapacity)
				{
					releaseAllocationsIfSafe();
					return Efi::Status::CompromisedData;
				}
				HandoffBuffers grownBuffers{};
				status = AllocateHandoffBuffers(services, mapSize, descriptorSize,
					static_cast<UINTN>(handoffDetails.ReservedRangeCount), static_cast<UINTN>(handoffDetails.BootModuleCount), grownBuffers);
				if (status != Efi::Status::Success)
				{
					releaseAllocationsIfSafe();
					return status;
				}
				ReleaseHandoffBuffers(services, buffers);
				buffers = grownBuffers;
				continue;
			}
			if (status != Efi::Status::Success)
			{
				releaseAllocationsIfSafe();
				return status;
			}
			if (descriptorSize < sizeof(Efi::MemoryDescriptor) || mapSize > buffers.MemoryMapCapacity || mapSize % descriptorSize != 0)
			{
				releaseAllocationsIfSafe();
				return Efi::Status::CompromisedData;
			}

			const UINTN regionCount = mapSize / descriptorSize;
			if (regionCount > buffers.RegionCapacity)
			{
				releaseAllocationsIfSafe();
				return Efi::Status::BadBufferSize;
			}
			const UINT8* descriptorBytes = static_cast<const UINT8*>(buffers.MemoryMap);
			auto* regions = static_cast<Boot::MemoryRegion*>(buffers.Regions);
			for (UINTN index = 0; index < regionCount; ++index)
			{
				const auto* descriptor = reinterpret_cast<const Efi::MemoryDescriptor*>(descriptorBytes + index * descriptorSize);
				const UINT64 baseAddress = reinterpret_cast<UINT64>(descriptor->PhysicalStart);
				const UINT64 pageCount = descriptor->NumberOfPages;
				const UINT64 attributes = static_cast<UINT64>(descriptor->Attribute);
				if (pageCount > static_cast<UINT64>(-1) / 4096 || baseAddress > static_cast<UINT64>(-1) - pageCount * 4096)
				{
					releaseAllocationsIfSafe();
					return Efi::Status::CompromisedData;
				}
				regions[index].BaseAddress = baseAddress;
				regions[index].PageCount = pageCount;
				regions[index].VirtualAddress = reinterpret_cast<UINT64>(descriptor->VirtualStart);
				regions[index].Attributes = attributes;
				regions[index].Type = ClassifyMemoryRegion(descriptor->Type, attributes);
				regions[index].FirmwareType = descriptor->Type;
			}

			auto* reservedRanges = static_cast<Boot::ReservedRange*>(buffers.ReservedRanges);
			UINTN reservedRangeCount = 0;
			const auto appendReservedRange = [&](UINT64 baseAddress, UINT64 size, Boot::ReservedRangeType type, Boot::ReservedRangeFlags flags)
			{
				if (size == 0 || baseAddress > static_cast<UINT64>(-1) - size || reservedRangeCount >= buffers.ReservedRangeCapacity)
					return FALSE;
				reservedRanges[reservedRangeCount].BaseAddress = baseAddress;
				reservedRanges[reservedRangeCount].Size = size;
				reservedRanges[reservedRangeCount].Type = type;
				reservedRanges[reservedRangeCount].Flags = flags;
				++reservedRangeCount;
				return TRUE;
			};

			for (UINT64 index = 0; index < handoffDetails.ReservedRangeCount; ++index)
			{
				if (!appendReservedRange(requestedRanges[index].BaseAddress, requestedRanges[index].Size,
					requestedRanges[index].Type, requestedRanges[index].Flags))
				{
					releaseAllocationsIfSafe();
					return Efi::Status::BadBufferSize;
				}
			}
			if (handoffDetails.BootModuleCount != 0 &&
				!appendReservedRange(handoffDetails.BootModulesAddress,
					handoffDetails.BootModuleCount * sizeof(Boot::BootModule), Boot::ReservedRangeType::BootModuleDescriptors,
					Boot::ReservedRangeFlags::PreserveUntilKernelOwns))
			{
				releaseAllocationsIfSafe();
				return Efi::Status::BadBufferSize;
			}
			for (UINT64 index = 0; index < handoffDetails.BootModuleCount; ++index)
			{
				if (!appendReservedRange(modules[index].PhysicalAddress, modules[index].AllocationSize,
					Boot::ReservedRangeType::BootModuleData, Boot::ReservedRangeFlags::PreserveUntilKernelOwns))
				{
					releaseAllocationsIfSafe();
					return Efi::Status::BadBufferSize;
				}
			}

			if (!appendReservedRange(reinterpret_cast<UINT64>(informationBuffer), sizeof(Boot::BootInformation),
				Boot::ReservedRangeType::BootInformation, Boot::ReservedRangeFlags::ReclaimableAfterBootInformationCopied) ||
				!appendReservedRange(reinterpret_cast<UINT64>(buffers.MemoryMap), buffers.MemoryMapCapacity,
					Boot::ReservedRangeType::FirmwareData, Boot::ReservedRangeFlags::ReclaimableAfterBootInformationCopied) ||
				!appendReservedRange(reinterpret_cast<UINT64>(buffers.Regions), regionCount * sizeof(Boot::MemoryRegion),
					Boot::ReservedRangeType::MemoryMap, Boot::ReservedRangeFlags::ReclaimableAfterBootInformationCopied) ||
				!appendReservedRange(reinterpret_cast<UINT64>(buffers.ReservedRanges), buffers.ReservedRangeCapacity * sizeof(Boot::ReservedRange),
					Boot::ReservedRangeType::ReservedRangeDescriptors, Boot::ReservedRangeFlags::ReclaimableAfterBootInformationCopied))
			{
				releaseAllocationsIfSafe();
				return Efi::Status::BadBufferSize;
			}

			BOOLEAN foundStack = FALSE;
			BOOLEAN foundPageTables = info->PageTableRoot == 0;
			for (UINTN index = 0; index < regionCount; ++index)
			{
				const Boot::MemoryRegion& region = regions[index];
				const UINT64 regionSize = region.PageCount * 4096;
				if (!foundStack && info->CurrentStackPointer >= region.BaseAddress &&
					info->CurrentStackPointer - region.BaseAddress < regionSize)
				{
					foundStack = appendReservedRange(region.BaseAddress, regionSize, Boot::ReservedRangeType::CurrentStack,
						Boot::ReservedRangeFlags::PreserveUntilKernelOwns);
				}
				if (!foundPageTables && info->PageTableRoot >= region.BaseAddress &&
					info->PageTableRoot - region.BaseAddress < regionSize)
				{
					foundPageTables = appendReservedRange(region.BaseAddress, regionSize, Boot::ReservedRangeType::PageTables,
						Boot::ReservedRangeFlags::PreserveUntilKernelOwns);
				}
			}
			if (!foundStack || !foundPageTables)
			{
				releaseAllocationsIfSafe();
				return Efi::Status::CompromisedData;
			}

			info->MemoryMapAddress = reinterpret_cast<UINT64>(buffers.Regions);
			info->MemoryRegionCount = regionCount;
			info->MemoryMapSize = regionCount * sizeof(Boot::MemoryRegion);
			info->ReservedRangesAddress = reinterpret_cast<UINT64>(buffers.ReservedRanges);
			info->ReservedRangeCount = reservedRangeCount;
			info->FirmwareMemoryMapVersion = descriptorVersion;
			if (!MyOS::BootProtocol::IsValidBootInformation(info))
			{
				releaseAllocationsIfSafe();
				return Efi::Status::CompromisedData;
			}
			status = services->ExitBootServices(imageHandle, mapKey);
			if (status == Efi::Status::Success)
			{
				*bootInformation = info;
				return status;
			}
			exitAttemptFailed = TRUE;
			*bootServicesUnavailable = TRUE;
			if (status != Efi::Status::InvalidParameter)
			{
				return status;
			}
		}

		releaseAllocationsIfSafe();
		return Efi::Status::NotReady;
	}
}