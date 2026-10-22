#pragma once
#include <TypeDefs.h>
#include <FileTypes/MSDos/MSDos.h>
#include <FileTypes/PE/PE32Header.h>
#include <FileTypes/PE/PE32OptionHeader.h>
#include <FileTypes/PE/PE32OptionHeader32.h>
#include <FileTypes/PE/PE32OptionHeader64.h>
#include <FileTypes/PE/PE32DataDirectory.h>
#include <FileTypes/PE/PE32SectionHeader.h>
#include <FileTypes/PE/PE32DLLCharacteristics.h>
#include <System/MemoryManagement/Allocator.h>
#include <FileSystem/FileHandle.h>

namespace Common::FileTypes::PE
{
	struct PE32
	{
	public:
		PE32(FileSystem::FileHandle* handle);
		~PE32();

		PE32(const PE32&) = delete;
		PE32& operator=(const PE32&) = delete;

		BOOLEAN IsDosHdrValid() const;
		BOOLEAN IsPEHdrValid() const;
		BOOLEAN IsOptHdrValid() const;
		BOOLEAN IsSectionHdrValid() const;
		BOOLEAN IsDataBufferValid() const;
		// Data-directory addresses retain PE semantics; the security directory uses a file offset, not an RVA.
		BOOLEAN GetDataDirectory(UINTN index, PE32DataDirectory* directory) const;
		// Returned pointers refer to storage owned by this PE32 object.
		BOOLEAN GetSectionForRva(UINT32 rva, const PE32SectionHeader** section) const;
		UINT8* GetRvaData(UINT32 rva, UINTN size);
		const UINT8* GetRvaData(UINT32 rva, UINTN size) const;

		MSDOS::DOSHeader DOSHdr;
		PE32Header PE32hdr;
		PE32OptionHeader OptHdrCommon;
		union
		{
			friend struct PE32;
		private:
			void* _optionHeaders;
		public:
			PE32OptionHeader32* PE32;
			PE32OptionHeader64* PE32PLUS;
		}OptHdr;

		PE32SectionHeader* SectionHeaders;

		const UINTN GetEntryPointOffset() const;
		const VOID_PTR GetEntryPoint() const;

		UINTN SizeOfDataBuffer;
		UINT8* DataBuffer;

	private:

		UINTN _EntryPointOffset;
		UINTN _dataBufferPageCount;
		VOID_PTR _EntryPoint;
		BOOLEAN _dosHdrValid;
		BOOLEAN _peHdrValid;
		BOOLEAN _optHdrValid;
		BOOLEAN _sectionHdrValid;
		BOOLEAN _dataBufferValid;
	};
}
