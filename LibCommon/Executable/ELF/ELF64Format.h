#pragma once

#include <LibCommon/Executable/ELF/ELFCommon.h>

namespace MyOS::Common::Executable::ELF
{
#define ELF64_ST_BIND(i)   ((i)>>4)
#define ELF64_ST_TYPE(i)   ((i)&0xf)
#define ELF64_ST_INFO(b,t) (((b)<<4)+((t)&0xf))
#define ELF64_ST_VISIBILITY(o) ((o)&0x3)
#define ELF64_R_SYM(i)    ((i)>>32)
#define ELF64_R_TYPE(i)   ((i)&0xffffffffL)
#define ELF64_R_INFO(s,t) (((s)<<32)+((t)&0xffffffffL))

	enum class ElfSectionFlags64 : UInt64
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
	struct ElfHeader64
	{
		ElfHeaderCommon Common;
		UInt32 Version;
		UInt64 EntryPoint;
		UInt64 ProgramHdrOffset;
		UInt64 SectionHdrOffset;
		UInt32 Flags;
		UInt16 HdrSize;
		UInt16 ProgramHdrSize;
		UInt16 ProgramHdrEntries;
		UInt16 SectionHdrSize;
		UInt16 SectionHdrEntries;
		UInt16 SectionHdrStringTblIndex;
	};

	struct ElfSectionHeader64
	{
		UInt32 Name;
		ElfSectionType Type;
		ElfSectionFlags64 Flags;
		UInt64 Addr;
		UInt64 Offset;
		UInt64 Size;
		UInt32 Link;
		UInt32 Info;
		UInt64 Addralign;
		UInt64 Entsize;
	};

	struct ElfSymbol64
	{
		UInt32 Name;
		UInt8 Info;
		UInt8 Other;
		UInt16 SectionIndex;
		UInt64 Value;
		UInt64 Size;
	};

	struct ElfRel64
	{
		UInt64 Offset;
		UInt64 Info;
	};

	struct ElfRela64
	{
		UInt64 Offset;
		UInt64 Info;
		Int64 Addend;
	};

	struct ElfProgramHeader64
	{
		ElfProgramType Type;
		ElfProgramFlags ProgramFlags;
		UInt64 ProgramOffset;
		UInt64 ProgramVirtAddr;
		UInt64 ProgramPhysAddr;
		UInt64 ProgramFileSize;
		UInt64 ProgramMemSize;
		UInt64 ProgramAlign;
	};
#pragma pack(pop)

	static_assert(sizeof(ElfHeader64) == 64);
	static_assert(sizeof(ElfSectionHeader64) == 64);
	static_assert(sizeof(ElfSymbol64) == 24);
	static_assert(sizeof(ElfRel64) == 16);
	static_assert(sizeof(ElfRela64) == 24);
	static_assert(sizeof(ElfProgramHeader64) == 56);
}
