#include <System\MemoryManagement\EfiAllocator.h>
#include <System\MemoryManagement\Allocator.h>
#include <System\MemoryManagement\AllocatorStatus.h>

#include <SystemTable.h>
#include <Protocols/MemoryAttributeProtocol.h>


namespace Boot::System::MemoryManagement
{
#pragma region EfiAllocator
	AllocatorStatus Allocator::SetEfiAllocator(Efi::SystemTable* systemTable)
	{
		Allocator* currentAllocator = _allocatorInstance;
		if (_init && currentAllocator != nullptr)
		{
			AllocatorStatus* currentStatus = currentAllocator->_lastStatus;
			if (currentStatus == nullptr)
			{
				return AllocatorStatus::NotInitialized;
			}

			*currentStatus = AllocatorStatus::Success;
			return *currentStatus;
		}

		if (systemTable == nullptr || systemTable->BootServices == nullptr)
		{
			return AllocatorStatus::InvalidParameters;
		}

		EfiAllocator::_efiSystemTable = systemTable;
		VOID_PTR allocatorStorage = EfiAllocator::Allocate(sizeof(Allocator));
		if (allocatorStorage == nullptr)
		{
			return EfiAllocator::_lastStatus;
		}

		_allocatorInstance = new(allocatorStorage) Allocator(
			&EfiAllocator::_lastStatus,
			EfiAllocator::Allocate,
			EfiAllocator::AllocateZeroed,
			EfiAllocator::AllocatePage,
			EfiAllocator::AllocatePageZeroed,
			EfiAllocator::Free,
			EfiAllocator::FreePage);
		_init = TRUE;
		return *_allocatorInstance->_lastStatus;
	}

	Efi::SystemTable* EfiAllocator::_efiSystemTable = nullptr; // Definition for the SystemTable pointer
	AllocatorStatus EfiAllocator::_lastStatus = AllocatorStatus::NotInitialized; // Definition for the AllocatorStatus

	VOID_PTR EfiAllocator::Allocate(UINTN length)
	{
		if (EfiAllocator::_efiSystemTable == nullptr)
		{
			return nullptr;
		}

		Efi::Status status;
		VOID* buffer;
		status = EfiAllocator::_efiSystemTable->BootServices->AllocatePool(Efi::MemoryType::LoaderData, length, &buffer);
		if (status != Efi::Status::Success)
		{
			switch (status)
			{
			case Efi::Status::OutOfResources:
				_lastStatus = AllocatorStatus::NotEnoughMemory;
				break;
			case Efi::Status::InvalidParameter:
				_lastStatus = AllocatorStatus::InvalidParameters;
				break;
			}
			return nullptr;
		}

		_lastStatus = AllocatorStatus::Success;
		return buffer;
	}

	VOID_PTR EfiAllocator::AllocateZeroed(UINTN length)
	{
		if (EfiAllocator::_efiSystemTable == nullptr)
		{
			return nullptr;
		}

		Efi::Status status;
		VOID* buffer;
		status = EfiAllocator::_efiSystemTable->BootServices->AllocatePool(Efi::MemoryType::LoaderData, length, &buffer);
		if (status != Efi::Status::Success)
		{
			switch (status)
			{
			case Efi::Status::OutOfResources:
				_lastStatus = AllocatorStatus::NotEnoughMemory;
				break;
			case Efi::Status::InvalidParameter:
				_lastStatus = AllocatorStatus::InvalidParameters;
				break;
			}
			return nullptr;
		}

		status = EfiAllocator::_efiSystemTable->BootServices->SetMem(buffer, length, 0);

		_lastStatus = AllocatorStatus::Success;
		return buffer;
	}
	VOID_PTR EfiAllocator::AllocatePage(UINTN pageCount)
	{
		if (EfiAllocator::_efiSystemTable == nullptr)
		{
			return nullptr;
		}

		Efi::Status status;
		VOID* buffer;
		status = EfiAllocator::_efiSystemTable->BootServices->AllocatePages(Efi::AllocateType::AllocateAnyPages, Efi::MemoryType::LoaderData, pageCount, &buffer);
		if (status != Efi::Status::Success)
		{
			switch (status)
			{
			case Efi::Status::OutOfResources:
				_lastStatus = AllocatorStatus::NotEnoughMemory;
				break;
			case Efi::Status::InvalidParameter:
				_lastStatus = AllocatorStatus::InvalidParameters;
				break;
			}
			return nullptr;
		}

		_lastStatus = AllocatorStatus::Success;
		return buffer;
	}
	VOID_PTR EfiAllocator::AllocatePageZeroed(UINTN pageCount)
	{
		if (_efiSystemTable == nullptr)
		{
			return nullptr;
		}

		Efi::Status status;
		VOID* buffer;
		status = EfiAllocator::_efiSystemTable->BootServices->AllocatePages(Efi::AllocateType::AllocateAnyPages, Efi::MemoryType::LoaderData, pageCount, &buffer);
		if (status != Efi::Status::Success)
		{
			switch (status)
			{
			case Efi::Status::OutOfResources:
				_lastStatus = AllocatorStatus::NotEnoughMemory;
				break;
			case Efi::Status::InvalidParameter:
				_lastStatus = AllocatorStatus::InvalidParameters;
				break;
			}
			return nullptr;
		}

		status = EfiAllocator::_efiSystemTable->BootServices->SetMem(buffer, (pageCount * 4096), 0);

		_lastStatus = AllocatorStatus::Success;
		return buffer;
	}

	AllocatorStatus EfiAllocator::ProtectExecutableReadOnlyPages(VOID_PTR baseAddress, UINTN pageCount)
	{
		constexpr UINTN pageSize = 4096;
		if (baseAddress == nullptr || pageCount == 0 || pageCount > static_cast<UINTN>(-1) / pageSize ||
			(reinterpret_cast<UINTN>(baseAddress) & (pageSize - 1)) != 0)
		{
			return AllocatorStatus::InvalidParameters;
		}
		if (_efiSystemTable == nullptr || _efiSystemTable->BootServices == nullptr)
		{
			return AllocatorStatus::NotInitialized;
		}

		VOID_PTR protocolInterface = nullptr;
		Efi::Status status = _efiSystemTable->BootServices->LocateProtocol(
			&Efi::MemoryAttributeProtocolGuid, nullptr, &protocolInterface);
		Efi::MemoryAttributeProtocol* protocol = static_cast<Efi::MemoryAttributeProtocol*>(protocolInterface);
		if (status != Efi::Status::Success || protocol == nullptr ||
			protocol->SetMemoryAttributes == nullptr || protocol->ClearMemoryAttributes == nullptr)
		{
			return status == Efi::Status::Success ? AllocatorStatus::Unknown : FromEfiStatus(status);
		}

		const UINT64 length = static_cast<UINT64>(pageCount) * pageSize;
		const UINT64 readOnly = static_cast<UINT64>(Efi::MemoryAttributes::RO);
		const UINT64 executeProtect = static_cast<UINT64>(Efi::MemoryAttributes::XP);
		status = protocol->SetMemoryAttributes(protocol, baseAddress, length, readOnly);
		if (status != Efi::Status::Success)
		{
			return FromEfiStatus(status);
		}

		status = protocol->ClearMemoryAttributes(protocol, baseAddress, length, executeProtect);
		if (status != Efi::Status::Success)
		{
			const Efi::Status rollbackStatus = protocol->ClearMemoryAttributes(protocol, baseAddress, length, readOnly);
			return rollbackStatus == Efi::Status::Success ? FromEfiStatus(status) : AllocatorStatus::Unknown;
		}

		return AllocatorStatus::Success;
	}

	VOID EfiAllocator::Free(VOID_PTR ptr)
	{
		if (EfiAllocator::_efiSystemTable == nullptr)
		{
			return;
		}
		EfiAllocator::_efiSystemTable->BootServices->FreePool(ptr);
	}
	VOID EfiAllocator::FreePage(VOID_PTR ptr, UINTN pageCount)
	{
		if (EfiAllocator::_efiSystemTable == nullptr)
		{
			return;
		}
		EfiAllocator::_efiSystemTable->BootServices->FreePages(ptr, pageCount);
	}
#pragma endregion
}