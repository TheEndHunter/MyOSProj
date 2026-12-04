#include "ELF.h"
#include <LibCommon/BinaryReader.h>

namespace Kernel::FileTypes::ELF
{
	struct ELFReadContext
	{
		Kernel::FileSystem::FileHandle* Handle;
	};

	static bool ReadELFFileAt(void* context, MyOS::Common::UInt64 offset, void* destination, MyOS::Common::Size size)
	{
		auto* readContext = static_cast<ELFReadContext*>(context);
		if (readContext == nullptr || readContext->Handle == nullptr || !readContext->Handle->IsValid() || size > MAX_UINTN)
			return false;

		auto* handle = readContext->Handle;
		if (handle->SetPosition(offset) != FileSystem::FileStatus::Success)
			return false;
		UINTN bytesRead = static_cast<UINTN>(size);
		return handle->Read(&bytesRead, destination) == FileSystem::FileStatus::Success && bytesRead == size;
	}

	ELF::ELF(Kernel::FileSystem::FileHandle* handle)
	{
		Hdrs.Elf32 = nullptr;
		Hdrs.Elf64 = nullptr;
		CommonHeader = {};
		_isValidElf = false;
		if (handle == nullptr || !handle->IsValid())
			return;

		ELFReadContext context{ handle };
		const MyOS::Common::BinaryReader reader(&context, ReadELFFileAt, handle->Size);
		if (!reader.ReadAt(0, &CommonHeader, sizeof(CommonHeader)))
			return;

		if (CommonHeader.Identity.Magic.Char[0] != 0x7F || CommonHeader.Identity.Magic.Char[1] != 0x45 || CommonHeader.Identity.Magic.Char[2] != 0x4C || CommonHeader.Identity.Magic.Char[3] != 0x46)
		{
			_isValidElf = false;
			return;
		}


		if (CommonHeader.Identity.Class == ELFClass::ELF32)
		{
			Hdrs.Elf32 = new ELF32(handle);
			if (Hdrs.Elf32 != nullptr && Hdrs.Elf32->Valid)
				_isValidElf = true;
			else
			{
				delete Hdrs.Elf32;
				Hdrs.Elf32 = nullptr;
			}
		}
		else if (CommonHeader.Identity.Class == ELFClass::ELF64)
		{
			Hdrs.Elf64 = new ELF64(handle);
			if (Hdrs.Elf64 != nullptr && Hdrs.Elf64->Valid)
				_isValidElf = true;
			else
			{
				delete Hdrs.Elf64;
				Hdrs.Elf64 = nullptr;
			}
		}
		else
		{
			return;
		}
	}

	ELF::~ELF()
	{
		if (CommonHeader.Identity.Class == ELFClass::ELF32)
			delete Hdrs.Elf32;
		else if (CommonHeader.Identity.Class == ELFClass::ELF64)
			delete Hdrs.Elf64;
	}

	BOOLEAN ELF::IsValidElf()
	{
		return _isValidElf;
	}
}