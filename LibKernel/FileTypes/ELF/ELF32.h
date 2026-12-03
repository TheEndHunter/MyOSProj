#pragma once
#include <TypeDefs.h>
#include <LibCommon/Executable/ELF/ELF32Format.h>
#include <FileSystem/FileHandle.h>

namespace Kernel::FileTypes::ELF
{
	using namespace MyOS::Common::Executable::ELF;

#pragma pack(push, 1)
	struct ELF32
	{
	public:
		ELF32(Kernel::FileSystem::FileHandle* handle);
		~ELF32();
		bool Valid{false};
		ElfHeader32 EntryHeader;
		ElfProgramHeader32* ProgHeader{nullptr};
		ElfSectionHeader32* SectHeader{nullptr};
	};
#pragma pack(pop)
}
