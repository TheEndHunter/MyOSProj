#pragma once
#include <TypeDefs.h>
#include <FileSystem/FileHandle.h>
#include <LibCommon/Executable/ELF/ELFCommon.h>
#include <FileTypes/ELF/ELF32.h>
#include <FileTypes/ELF/ELF64.h>

namespace Kernel::FileTypes::ELF
{
	using namespace MyOS::Common::Executable::ELF;
#pragma pack(push, 1)
	struct ELF
	{
	public:
		ELF(Kernel::FileSystem::FileHandle* handle);
		~ELF();
		ELF(const ELF&) = delete;
		ELF& operator=(const ELF&) = delete;

		BOOLEAN IsValidElf();

		ElfHeaderCommon CommonHeader;
		union
		{
			ELF32* Elf32;
			ELF64* Elf64;
		}Hdrs;

	private:
		BOOLEAN _isValidElf;

	};
#pragma pack(pop)

	
}

