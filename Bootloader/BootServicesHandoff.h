#pragma once

#include <BootInformation.h>
#include <SystemTable.h>

namespace Bootloader::Handoff
{
	// On success, Boot Services have ended. The returned record and memory map are
	// allocated as LoaderData and remain owned by the kernel handoff. Do not call
	// from the current boot path until the kernel no longer depends on Boot Services.
	inline Efi::Status ExitBootServices(
		Efi::Handle imageHandle,
		Efi::SystemTable* systemTable,
		const Efi::BootInformation& handoffDetails,
		Efi::BootInformation** bootInformation)
	{
		constexpr UINTN memoryMapSlackDescriptors = 8;
		constexpr UINTN maximumExitAttempts = 16;

		if (bootInformation == nullptr)
		{
			return Efi::Status::InvalidParameter;
		}
		*bootInformation = nullptr;

		if (systemTable == nullptr || systemTable->BootServices == nullptr || imageHandle == nullptr)
		{
			return Efi::Status::InvalidParameter;
		}

		Efi::Services::BootServices* services = systemTable->BootServices;
		if (services->GetMemoryMap == nullptr || services->ExitBootServices == nullptr ||
			services->AllocatePool == nullptr || services->FreePool == nullptr)
		{
			return Efi::Status::Unsupported;
		}

		if (systemTable->NumberOfTableEntries != 0 && systemTable->ConfigurationTable == nullptr)
		{
			return Efi::Status::InvalidParameter;
		}
		if (systemTable->NumberOfTableEntries > static_cast<UINTN>(-1) / sizeof(Efi::ConfigurationTable))
		{
			return Efi::Status::BadBufferSize;
		}

		VOID_PTR informationBuffer = nullptr;
		Efi::Status status = services->AllocatePool(Efi::MemoryType::LoaderData, sizeof(Efi::BootInformation), &informationBuffer);
		if (status != Efi::Status::Success)
		{
			return status;
		}
		if (informationBuffer == nullptr)
		{
			return Efi::Status::OutOfResources;
		}

		Efi::BootInformation* info = static_cast<Efi::BootInformation*>(informationBuffer);
		*info = {};
		info->Version = Efi::BootInformationVersion;
		info->Size = sizeof(Efi::BootInformation);
		info->Framebuffer = handoffDetails.Framebuffer;
		info->KernelImageBase = handoffDetails.KernelImageBase;
		info->KernelImageSize = handoffDetails.KernelImageSize;
		info->KernelEntryPoint = handoffDetails.KernelEntryPoint;
		info->RuntimeServices = systemTable->RuntimeServices;
		info->ConfigurationTableCount = systemTable->NumberOfTableEntries;

		if (info->ConfigurationTableCount != 0)
		{
			const UINTN tableBytes = info->ConfigurationTableCount * sizeof(Efi::ConfigurationTable);
			VOID_PTR tableBuffer = nullptr;
			status = services->AllocatePool(Efi::MemoryType::LoaderData, tableBytes, &tableBuffer);
			if (status != Efi::Status::Success || tableBuffer == nullptr)
			{
				services->FreePool(informationBuffer);
				return status == Efi::Status::Success ? Efi::Status::OutOfResources : status;
			}

			info->ConfigurationTables = static_cast<Efi::ConfigurationTable*>(tableBuffer);
			for (UINTN index = 0; index < info->ConfigurationTableCount; ++index)
			{
				info->ConfigurationTables[index] = systemTable->ConfigurationTable[index];
			}
		}

		UINTN requiredSize = 0;
		UINTN mapKey = 0;
		UINTN descriptorSize = 0;
		UINT32 descriptorVersion = 0;
		status = services->GetMemoryMap(&requiredSize, nullptr, &mapKey, &descriptorSize, &descriptorVersion);
		if (status != Efi::Status::BufferTooSmall || descriptorSize < sizeof(Efi::MemoryDescriptor))
		{
			if (info->ConfigurationTables != nullptr)
			{
				services->FreePool(info->ConfigurationTables);
			}
			services->FreePool(informationBuffer);
			if (status == Efi::Status::Success)
			{
				return Efi::Status::CompromisedData;
			}
			return status == Efi::Status::BufferTooSmall ? Efi::Status::IncompatibleVersion : status;
		}

		if (descriptorSize > static_cast<UINTN>(-1) / memoryMapSlackDescriptors)
		{
			if (info->ConfigurationTables != nullptr)
			{
				services->FreePool(info->ConfigurationTables);
			}
			services->FreePool(informationBuffer);
			return Efi::Status::BadBufferSize;
		}
		const UINTN slack = descriptorSize * memoryMapSlackDescriptors;
		if (requiredSize > static_cast<UINTN>(-1) - slack)
		{
			if (info->ConfigurationTables != nullptr)
			{
				services->FreePool(info->ConfigurationTables);
			}
			services->FreePool(informationBuffer);
			return Efi::Status::BadBufferSize;
		}

		UINTN mapCapacity = requiredSize + slack;
		VOID_PTR mapBuffer = nullptr;
		status = services->AllocatePool(Efi::MemoryType::LoaderData, mapCapacity, &mapBuffer);
		if (status != Efi::Status::Success || mapBuffer == nullptr)
		{
			if (info->ConfigurationTables != nullptr)
			{
				services->FreePool(info->ConfigurationTables);
			}
			services->FreePool(informationBuffer);
			return status == Efi::Status::Success ? Efi::Status::OutOfResources : status;
		}

		BOOLEAN exitAttempted = FALSE;
		UINTN exitAttempts = 0;
		while (exitAttempts < maximumExitAttempts)
		{
			UINTN mapSize = mapCapacity;
			status = services->GetMemoryMap(
				&mapSize,
				static_cast<Efi::MemoryDescriptor*>(mapBuffer),
				&mapKey,
				&descriptorSize,
				&descriptorVersion);

			if (status == Efi::Status::BufferTooSmall)
			{
				if (exitAttempted)
				{
					return status;
				}
				if (descriptorSize < sizeof(Efi::MemoryDescriptor) ||
					descriptorSize > static_cast<UINTN>(-1) / memoryMapSlackDescriptors)
				{
					services->FreePool(mapBuffer);
					if (info->ConfigurationTables != nullptr)
					{
						services->FreePool(info->ConfigurationTables);
					}
					services->FreePool(informationBuffer);
					return Efi::Status::CompromisedData;
				}

				const UINTN largerSlack = descriptorSize * memoryMapSlackDescriptors;
				if (mapSize > static_cast<UINTN>(-1) - largerSlack)
				{
					services->FreePool(mapBuffer);
					if (info->ConfigurationTables != nullptr)
					{
						services->FreePool(info->ConfigurationTables);
					}
					services->FreePool(informationBuffer);
					return Efi::Status::BadBufferSize;
				}

				services->FreePool(mapBuffer);
				mapBuffer = nullptr;
				mapCapacity = mapSize + largerSlack;
				status = services->AllocatePool(Efi::MemoryType::LoaderData, mapCapacity, &mapBuffer);
				if (status != Efi::Status::Success || mapBuffer == nullptr)
				{
					if (info->ConfigurationTables != nullptr)
					{
						services->FreePool(info->ConfigurationTables);
					}
					services->FreePool(informationBuffer);
					return status == Efi::Status::Success ? Efi::Status::OutOfResources : status;
				}
				continue;
			}

			if (status != Efi::Status::Success)
			{
				if (!exitAttempted)
				{
					services->FreePool(mapBuffer);
					if (info->ConfigurationTables != nullptr)
					{
						services->FreePool(info->ConfigurationTables);
					}
					services->FreePool(informationBuffer);
				}
				return status;
			}
			if (descriptorSize < sizeof(Efi::MemoryDescriptor) || mapSize > mapCapacity || mapSize % descriptorSize != 0)
			{
				if (!exitAttempted)
				{
					services->FreePool(mapBuffer);
					if (info->ConfigurationTables != nullptr)
					{
					services->FreePool(info->ConfigurationTables);
					}
					services->FreePool(informationBuffer);
				}
				return Efi::Status::CompromisedData;
			}

			info->MemoryMap = static_cast<Efi::MemoryDescriptor*>(mapBuffer);
			info->MemoryMapSize = mapSize;
			info->MemoryDescriptorSize = descriptorSize;
			info->MemoryDescriptorVersion = descriptorVersion;
			info->MemoryMapKey = mapKey;

			exitAttempted = TRUE;
			++exitAttempts;
			status = services->ExitBootServices(imageHandle, mapKey);
			if (status == Efi::Status::Success)
			{
				*bootInformation = info;
				return Efi::Status::Success;
			}
			if (status != Efi::Status::InvalidParameter)
			{
				return status;
			}
		}

		return Efi::Status::NotReady;
	}
}