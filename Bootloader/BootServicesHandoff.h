#pragma once

#include <System/Boot/BootInformation.h>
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
		const Common::System::Boot::BootInformation& handoffDetails,
		Common::System::Boot::BootInformation** bootInformation)
	{
		constexpr UINTN memoryMapSlackDescriptors = 8;
		constexpr UINTN maximumExitAttempts = 16;

		if (bootInformation == nullptr)
			return Efi::Status::InvalidParameter;
		*bootInformation = nullptr;

		if (systemTable == nullptr || systemTable->BootServices == nullptr || imageHandle == nullptr)
			return Efi::Status::InvalidParameter;

		Efi::Services::BootServices* services = systemTable->BootServices;
		if (services->GetMemoryMap == nullptr || services->ExitBootServices == nullptr || services->AllocatePool == nullptr || services->FreePool == nullptr)
			return Efi::Status::Unsupported;
		if (systemTable->NumberOfTableEntries != 0 && systemTable->ConfigurationTable == nullptr)
			return Efi::Status::InvalidParameter;

		VOID_PTR informationBuffer = nullptr;
		Efi::Status status = services->AllocatePool(Efi::MemoryType::LoaderData, sizeof(Common::System::Boot::BootInformation), &informationBuffer);
		if (status != Efi::Status::Success || informationBuffer == nullptr)
			return status == Efi::Status::Success ? Efi::Status::OutOfResources : status;

		VOID_PTR mapBuffer = nullptr;
		const auto releaseAllocations = [&]
		{
			if (mapBuffer != nullptr) services->FreePool(mapBuffer);
			services->FreePool(informationBuffer);
		};

		auto* info = static_cast<Common::System::Boot::BootInformation*>(informationBuffer);
		*info = handoffDetails;
		info->Version = Common::System::Boot::BootInformationVersion;
		info->Size = sizeof(Common::System::Boot::BootInformation);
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
		if (descriptorSize > static_cast<UINTN>(-1) / memoryMapSlackDescriptors)
		{
			releaseAllocations();
			return Efi::Status::BadBufferSize;
		}

		const UINTN slack = descriptorSize * memoryMapSlackDescriptors;
		if (requiredSize > static_cast<UINTN>(-1) - slack)
		{
			releaseAllocations();
			return Efi::Status::BadBufferSize;
		}
		const UINTN mapCapacity = requiredSize + slack;
		status = services->AllocatePool(Efi::MemoryType::LoaderData, mapCapacity, &mapBuffer);
		if (status != Efi::Status::Success || mapBuffer == nullptr)
		{
			releaseAllocations();
			return status == Efi::Status::Success ? Efi::Status::OutOfResources : status;
		}

		for (UINTN attempt = 0; attempt < maximumExitAttempts; ++attempt)
		{
			UINTN mapSize = mapCapacity;
			status = services->GetMemoryMap(
				&mapSize,
				static_cast<Efi::MemoryDescriptor*>(mapBuffer),
				&mapKey,
				&descriptorSize,
				&descriptorVersion);
			if (status != Efi::Status::Success)
			{
				releaseAllocations();
				return status;
			}
			if (descriptorSize < sizeof(Efi::MemoryDescriptor) || mapSize > mapCapacity || mapSize % descriptorSize != 0)
			{
				releaseAllocations();
				return Efi::Status::CompromisedData;
			}

			const UINTN regionCount = mapSize / descriptorSize;
			const UINT8* descriptorBytes = static_cast<const UINT8*>(mapBuffer);
			auto* regions = static_cast<Common::System::Boot::MemoryRegion*>(mapBuffer);
			for (UINTN index = 0; index < regionCount; ++index)
			{
				const auto* descriptor = reinterpret_cast<const Efi::MemoryDescriptor*>(descriptorBytes + index * descriptorSize);
				const UINT64 baseAddress = reinterpret_cast<UINTN>(descriptor->PhysicalStart);
				const UINT64 pageCount = descriptor->NumberOfPages;
				const BOOLEAN isUsable = descriptor->Type == static_cast<UINT32>(Efi::MemoryType::ConventionalMemory)
					&& (static_cast<UINT64>(descriptor->Attribute) & static_cast<UINT64>(Efi::MemoryAttributes::Runtime)) == 0;
				regions[index] = {
					baseAddress,
					pageCount,
					isUsable ? Common::System::Boot::MemoryRegionType::Usable : Common::System::Boot::MemoryRegionType::Reserved
				};
			}

			info->MemoryMap = regions;
			info->MemoryRegionCount = regionCount;
			status = services->ExitBootServices(imageHandle, mapKey);
			if (status == Efi::Status::Success)
			{
				*bootInformation = info;
				return status;
			}
			if (status != Efi::Status::InvalidParameter)
			{
				releaseAllocations();
				return status;
			}
		}

		releaseAllocations();
		return Efi::Status::NotReady;
	}
}