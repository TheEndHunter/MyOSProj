#pragma once

#include <LibCommon/FixedWidth.h>

namespace MyOS::Common::Executable::PE
{
	using Char = char;

	enum MachineTypes : UINT16
	{
		Unknown = 0x0,
		Alpha = 0x184,
		Alpha64 = 0x284,
		Am33 = 0x1d3,
		Amd64 = 0x8664,
		Arm = 0x1c0,
		Arm64 = 0xaa64,
		Armnt = 0x1c4,
		Axp64 = 0x284,
		Ebc = 0xebc,
		I386 = 0x14c,
		Ia64 = 0x200,
		Loongarch32 = 0x6232,
		Loongarch64 = 0x6264,
		M32r = 0x9041,
		Mips16 = 0x266,
		Mipsfpu = 0x366,
		Mipsfpu16 = 0x466,
		Powerpc = 0x1f0,
		Powerpcfp = 0x1f1,
		R4000 = 0x166,
		Riscv32 = 0x5032,
		Riscv64 = 0x5064,
		Riscv128 = 0x5128,
		Sh3 = 0x1a2,
		Sh3dsp = 0x1a3,
		Sh4 = 0x1a6,
		Sh5 = 0x1a8,
		Thumb = 0x1c2,
		Wcemipsv2 = 0x169
	};

	enum PECharacteristics : UINT16
	{
		RelocsStripped = 0x0001,
		ExecutableImage = 0x0002,
		LineNumsStripped = 0x0004,
		LocalSymsStripped = 0x0008,
		AggressiveWsTrim = 0x0010,
		LargeAddressAware = 0x0020,
		BytesReversedLo = 0x0080,
		_32bitmachine = 0x0100,
		DebugStripped = 0x0200,
		RemovableRunFromSwap = 0x0400,
		NetRunFromSwap = 0x0800,
		System = 0x1000,
		Dll = 0x2000,
		UpSystemOnly = 0x4000,
		BytesReversedHi = 0x8000
	};

	enum PE32DLLCharacteristics : UINT16
	{
		HighEntropyVA = 0x0020,
		DynamicBase = 0x0040,
		ForceIntegrity = 0x0080,
		NxCompat = 0x0100,
		NoIsolation = 0x0200,
		NoSEH = 0x0400,
		NoBind = 0x0800,
		AppContainer = 0x1000,
		WDMDriver = 0x2000,
		GuardCF = 0x4000,
		TerminalServerAware = 0x8000
	};

	enum PE32SectionFlags : UINT32
	{
		SectionFlagReserved1 = 0x00000000,
		SectionFlagReserved2 = 0x00000001,
		SectionFlagReserved3 = 0x00000002,
		SectionFlagReserved4 = 0x00000004,
		TypeNoPad = 0x00000008,
		SectionFlagReserved5 = 0x00000010,
		ContainsCode = 0x00000020,
		ContainsInitializedData = 0x00000040,
		ContainsUninitializedData = 0x00000080,
		LinkOther = 0x00000100,
		LinkInfo = 0x00000200,
		SectionFlagReserved6 = 0x00000400,
		LnkRemove = 0x00000800,
		LnkComDat = 0x00001000,
		GPRel = 0x00008000,
		MemPurgeable = 0x00020000,
		Mem16bit = 0x00020000,
		MemLocked = 0x00040000,
		MemPreload = 0x00080000,
		Align_1bytes = 0x00100000,
		Align_2bytes = 0x00200000,
		Align_4bytes = 0x00300000,
		Align_8bytes = 0x00400000,
		Align_16bytes = 0x00500000,
		Align_32bytes = 0x00600000,
		Align_64bytes = 0x00700000,
		Align_128bytes = 0x00800000,
		Align_256bytes = 0x00900000,
		Align_512bytes = 0x00a00000,
		Align_1024bytes = 0x00b00000,
		Align_2048bytes = 0x00c00000,
		Align_4096bytes = 0x00d00000,
		Align_8192bytes = 0x00e00000,
		LinkNRelocOvfl = 0x01000000,
		MemDiscardable = 0x02000000,
		MemNotCached = 0x04000000,
		MemNotPaged = 0x08000000,
		MemShared = 0x10000000,
		MemExecute = 0x20000000,
		MemRead = 0x40000000,
		MemWrite = 0x80000000
	};

	inline constexpr UINTN MAX_PE32_DATA_DIRECTORIES = 16;
	inline constexpr UINTN PE32_DATA_DIRECTORY_EXPORT = 0;
	inline constexpr UINTN PE32_DATA_DIRECTORY_IMPORT = 1;
	inline constexpr UINTN PE32_DATA_DIRECTORY_RESOURCE = 2;
	inline constexpr UINTN PE32_DATA_DIRECTORY_EXCEPTION = 3;
	inline constexpr UINTN PE32_DATA_DIRECTORY_SECURITY = 4;
	inline constexpr UINTN PE32_DATA_DIRECTORY_BASERELOC = 5;
	inline constexpr UINTN PE32_DATA_DIRECTORY_DEBUG = 6;
	inline constexpr UINTN PE32_DATA_DIRECTORY_ARCHITECTURE = 7;
	inline constexpr UINTN PE32_DATA_DIRECTORY_GLOBALPTR = 8;
	inline constexpr UINTN PE32_DATA_DIRECTORY_TLS = 9;
	inline constexpr UINTN PE32_DATA_DIRECTORY_LOAD_CONFIG = 10;
	inline constexpr UINTN PE32_DATA_DIRECTORY_BOUND_IMPORT = 11;
	inline constexpr UINTN PE32_DATA_DIRECTORY_IAT = 12;
	inline constexpr UINTN PE32_DATA_DIRECTORY_DELAY_IMPORT = 13;
	inline constexpr UINTN PE32_DATA_DIRECTORY_COM_DESCRIPTOR = 14;
	inline constexpr UINTN PE32_DATA_DIRECTORY_RESERVED = 15;

	#pragma pack(push, 1)
	struct PE32DataDirectoryLayout
	{
		UINT32 VirtualAddress;
		UINT32 Size;
	};

	struct PE32HeaderLayout
	{
		union
		{
			CHAR Char[4];
			UINT32 Value;
		} Signature;
		MachineTypes Machine;
		UINT16 NumberOfSections;
		UINT32 TimeDateStamp;
		UINT32 PointerToSymbolTable;
		UINT32 NumberOfSymbols;
		UINT16 SizeOfOptionalHeader;
		PECharacteristics Characteristics;
	};

	struct PE32OptionHeaderLayout
	{
		union
		{
			CHAR Char[2];
			UINT16 Value;
		} Magic;
		UINT8 MajorLinkerVersion;
		UINT8 MinorLinkerVersion;
		UINT32 SizeOfCode;
		UINT32 SizeOfInitializedData;
		UINT32 SizeOfUninitializedData;
		UINT32 AddressOfEntryPoint;
		UINT32 BaseOfCode;
	};

	struct PE32OptionHeader32Layout
	{
		UINT32 BaseOfData;
		UINT32 ImageBase;
		UINT32 SectionAlignment;
		UINT32 FileAlignment;
		UINT16 MajorOperatingSystemVersion;
		UINT16 MinorOperatingSystemVersion;
		UINT16 MajorImageVersion;
		UINT16 MinorImageVersion;
		UINT16 MajorSubsystemVersion;
		UINT16 MinorSubsystemVersion;
		UINT32 Win32VersionValue;
		UINT32 SizeOfImage;
		UINT32 SizeOfHeaders;
		UINT32 CheckSum;
		UINT16 Subsystem;
		PE32DLLCharacteristics DllCharacteristics;
		UINT32 SizeOfStackReserve;
		UINT32 SizeOfStackCommit;
		UINT32 SizeOfHeapReserve;
		UINT32 SizeOfHeapCommit;
		UINT32 LoaderFlags;
		UINT32 NumberOfRvaAndSizes;
	};

	struct PE32OptionHeader64Layout
	{
		UINT64 ImageBase;
		UINT32 SectionAlignment;
		UINT32 FileAlignment;
		UINT16 MajorOperatingSystemVersion;
		UINT16 MinorOperatingSystemVersion;
		UINT16 MajorImageVersion;
		UINT16 MinorImageVersion;
		UINT16 MajorSubsystemVersion;
		UINT16 MinorSubsystemVersion;
		UINT32 Win32VersionValue;
		UINT32 SizeOfImage;
		UINT32 SizeOfHeaders;
		UINT32 CheckSum;
		UINT16 Subsystem;
		PE32DLLCharacteristics DllCharacteristics;
		UINT64 SizeOfStackReserve;
		UINT64 SizeOfStackCommit;
		UINT64 SizeOfHeapReserve;
		UINT64 SizeOfHeapCommit;
		UINT32 LoaderFlags;
		UINT32 NumberOfRvaAndSizes;
	};

	struct PE32SectionHeaderLayout
	{
		CHAR Name[8];
		union
		{
			UINT32 Value;
			UINT32 PhysicalAddress;
			UINT32 VirtualSize;
		} Misc;
		UINT32 VirtualAddress;
		UINT32 SizeOfRawData;
		UINT32 PointerToRawData;
		UINT32 PointerToRelocations;
		UINT32 PointerToLinenumbers;
		UINT16 NumberOfRelocations;
		UINT16 NumberOfLinenumbers;
		PE32SectionFlags Characteristics;
	};

	struct DOSHeaderLayout
	{
		union
		{
			CHAR Char[2];
			UINT16 Value;
		} Magic;
		UINT16 BytesOnLastPage;
		UINT16 PagesInFile;
		UINT16 Relocations;
		UINT16 SizeOfHeaderParagraphs;
		UINT16 MinimumExtraParagraphs;
		UINT16 MaximumExtraParagraphs;
		UINT16 InitialSS;
		UINT16 InitialSP;
		UINT16 Checksum;
		UINT16 InitialIP;
		UINT16 InitialCS;
		UINT16 RelocationTableOffset;
		UINT16 OverlayNumber;
		UINT16 Reserved[4];
		UINT16 OEMID;
		UINT16 OEMInfo;
		UINT16 Reserved2[10];
		UINT32 PEHeaderOffset;
	};
	#pragma pack(pop)

	static_assert(sizeof(PE32DataDirectoryLayout) == 8);
	static_assert(sizeof(PE32HeaderLayout) == 24);
	static_assert(sizeof(PE32OptionHeaderLayout) == 24);
	static_assert(sizeof(PE32OptionHeader32Layout) == 72);
	static_assert(sizeof(PE32OptionHeader64Layout) == 88);
	static_assert(sizeof(PE32SectionHeaderLayout) == 40);
	static_assert(sizeof(DOSHeaderLayout) == 64);
}
