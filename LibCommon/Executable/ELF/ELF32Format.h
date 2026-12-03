#pragma once

#include <LibCommon/Executable/ELF/ELFCommon.h>

namespace MyOS::Common::Executable::ELF
{
#define ELF32_ST_BIND(i)   ((i)>>4)
#define ELF32_ST_TYPE(i)   ((i)&0xf)
#define ELF32_ST_INFO(b,t) (((b)<<4)+((t)&0xf))
#define ELF32_ST_VISIBILITY(o) ((o)&0x3)
#define ELF32_R_SYM(i)    ((i)>>8)
#define ELF32_R_TYPE(i)   ((unsigned char)(i))
#define ELF32_R_INFO(s,t) (((s)<<8)+(unsigned char)(t))

	enum class ElfSectionFlags32 : UInt32
	{
		WRITE = 0x1,
		ALLOC = 0x2,
		EXECINSTR = 0x4,
		MERGE = 0x10,
		STRINGS = 0x20,
		INFO_LINK = 0x40,
		LINK_ORDER = 0x80,
		OS_NONCONFORMING = 0x100,
		GROUP = 0x200,
		TLS = 0x400,
		MASKOS = 0x0ff00000,
		MASKPROC = 0xf0000000
	};

#pragma pack(push, 1)
	struct ElfHeader32
	{
		ElfHeaderCommon Common;
		UInt32 Version;
		UInt32 EntryPoint;
		UInt32 ProgramHdrOffset;
		UInt32 SectionHdrOffset;
		UInt32 Flags;
		UInt16 HdrSize;
		UInt16 ProgramHdrSize;
		UInt16 ProgramHdrEntries;
		UInt16 SectionHdrSize;
		UInt16 SectionHdrEntries;
		UInt16 SectionHdrStringTblIndex;
	};

	struct ElfSectionHeader32
	{
		UInt32 Name;
		ElfSectionType Type;
		ElfSectionFlags32 Flags;
		UInt32 Addr;
		UInt32 Offset;
		UInt32 Size;
		UInt32 Link;
		UInt32 Info;
		UInt32 Addralign;
		UInt32 Entsize;
	};

	struct ElfSymbol32
	{
		UInt32 Name;
		UInt32 Value;
		UInt32 Size;
		UInt8 Info;
		UInt8 Other;
		UInt16 SectionIndex;
	};

	struct ElfRel32
	{
		UInt32 Offset;
		UInt32 Info;
	};

	struct ElfRela32
	{
		UInt32 Offset;
		UInt32 Info;
		Int32 Addend;
	};

	struct ElfProgramHeader32
	{
		ElfProgramType Type;
		UInt32 ProgramOffset;
		UInt32 ProgramVirtAddr;
		UInt32 ProgramPhysAddr;
		UInt32 ProgramFileSize;
		UInt32 ProgramMemSize;
		ElfProgramFlags ProgramFlags;
		UInt32 ProgramAlign;
	};
#pragma pack(pop)

	static_assert(sizeof(ElfHeader32) == 52);
	static_assert(sizeof(ElfSectionHeader32) == 40);
	static_assert(sizeof(ElfSymbol32) == 16);
	static_assert(sizeof(ElfRel32) == 8);
	static_assert(sizeof(ElfRela32) == 12);
	static_assert(sizeof(ElfProgramHeader32) == 32);
}
