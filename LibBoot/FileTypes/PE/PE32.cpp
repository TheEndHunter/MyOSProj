#include "PE32.h"
#include <LibCommon/BinaryReader.h>
#include <System/MemoryManagement/EfiAllocator.h>

namespace Boot::FileTypes::PE
{
	constexpr UINTN PageSize = 4096;

	struct BaseRelocationBlock
	{
		UINT32 PageRva;
		UINT32 SizeOfBlock;
	};

	static UINT64 ReadLittleEndian(const UINT8* bytes, UINTN size)
	{
		UINT64 value = 0;
		for (UINTN i = 0; i < size; ++i)
		{
			value |= (UINT64)bytes[i] << (i * 8);
		}
		return value;
	}

	static BOOLEAN IsPowerOfTwo(UINT32 value)
	{
		return value != 0 && (value & (value - 1)) == 0;
	}

	static UINT64 AlignUp(UINT64 value, UINT32 alignment)
	{
		return ((value + alignment - 1) / alignment) * alignment;
	}

	struct PEReadContext
	{
		FileSystem::FileHandle* Handle;
	};

	static bool ReadFileAt(void* context, MyOS::Common::UInt64 offset, void* buffer, MyOS::Common::Size size)
	{
		auto* readContext = static_cast<PEReadContext*>(context);
		if (readContext == nullptr || readContext->Handle == nullptr || size > MAX_UINTN)
			return false;

		UINTN bytesRead = static_cast<UINTN>(size);
		return readContext->Handle->ReadAt(offset, bytesRead, &bytesRead, buffer) == Efi::Status::Success && bytesRead == size;
	}

	static BOOLEAN ReadAt(FileSystem::FileHandle* handle, UINT64 offset, UINTN size, void* buffer)
	{
		if (handle == nullptr || !handle->IsValid())
			return FALSE;
		PEReadContext context{ handle };
		const MyOS::Common::BinaryReader reader(&context, ReadFileAt, handle->Size);
		return reader.ReadAt(offset, buffer, size);
	}

	static BOOLEAN ApplyBaseRelocations(UINT8* image, UINTN imageSize, const PE32DataDirectory& directory, UINT64 delta, BOOLEAN isPE32Plus)
	{
		if (directory.VirtualAddress == 0 || directory.Size == 0 || directory.VirtualAddress > imageSize || directory.Size > imageSize - directory.VirtualAddress)
		{
			return FALSE;
		}

		UINTN consumed = 0;
		while (consumed < directory.Size)
		{
			const UINTN remaining = directory.Size - consumed;
			if (remaining < sizeof(BaseRelocationBlock))
			{
				return FALSE;
			}

			const UINT8* block = image + directory.VirtualAddress + consumed;
			const UINT32 pageRva = (UINT32)ReadLittleEndian(block, sizeof(UINT32));
			const UINT32 blockSize = (UINT32)ReadLittleEndian(block + sizeof(UINT32), sizeof(UINT32));
			if (((directory.VirtualAddress + consumed) & 3) != 0 || (pageRva & 0xFFF) != 0 ||
				blockSize < sizeof(BaseRelocationBlock) || blockSize > remaining || (blockSize & 3) != 0)
			{
				return FALSE;
			}

			const UINTN entryCount = (blockSize - sizeof(BaseRelocationBlock)) / sizeof(UINT16);
			const UINT8* entries = block + sizeof(BaseRelocationBlock);
			for (UINTN i = 0; i < entryCount; ++i)
			{
				const UINT16 entry = (UINT16)ReadLittleEndian(entries + i * sizeof(UINT16), sizeof(UINT16));
				const UINT16 type = entry >> 12;
				if (type == 0)
				{
					continue;
				}

				const UINTN targetBase = pageRva;
				const UINTN targetOffset = entry & 0x0FFF;
				if (targetBase > imageSize || targetOffset > imageSize - targetBase)
				{
					return FALSE;
				}
				const UINTN targetRva = targetBase + targetOffset;
				const UINTN relocationWidth = isPE32Plus ? sizeof(UINT64) : sizeof(UINT32);
				if (targetRva > imageSize || relocationWidth > imageSize - targetRva)
				{
					return FALSE;
				}

				if ((isPE32Plus && type != 10) || (!isPE32Plus && type != 3))
				{
					return FALSE;
				}

				UINT64 value = 0;
				for (UINTN byteIndex = 0; byteIndex < relocationWidth; ++byteIndex)
				{
					value |= (UINT64)image[targetRva + byteIndex] << (byteIndex * 8);
				}

				value += isPE32Plus ? delta : (UINT32)delta;
				for (UINTN byteIndex = 0; byteIndex < relocationWidth; ++byteIndex)
				{
					image[targetRva + byteIndex] = (UINT8)(value >> (byteIndex * 8));
				}
			}

			consumed += blockSize;
		}

		return TRUE;
	}

#if defined(ARM64) || defined(_M_ARM64)
	static BOOLEAN ProtectArm64ExecutableSections(UINT8* image, UINTN imageSize,
		const PE32SectionHeader* sections, UINT16 sectionCount, UINTN entryPointOffset)
	{
		BOOLEAN entryPointIsExecutable = FALSE;
		BOOLEAN foundExecutableSection = FALSE;
		for (UINT16 i = 0; i < sectionCount; ++i)
		{
			const PE32SectionHeader& section = sections[i];
			if ((section.Characteristics & PE32SectionFlags::MemExecute) == 0)
			{
				continue;
			}

			const UINTN sectionSize = section.Misc.VirtualSize > section.SizeOfRawData
				? section.Misc.VirtualSize
				: section.SizeOfRawData;
			if ((section.Characteristics & PE32SectionFlags::MemWrite) != 0 ||
				(section.VirtualAddress & (PageSize - 1)) != 0 || section.VirtualAddress > imageSize ||
				sectionSize > imageSize - section.VirtualAddress || sectionSize > static_cast<UINTN>(-1) - (PageSize - 1))
			{
				return FALSE;
			}

			const UINTN protectedSize = AlignUp(sectionSize, PageSize);
			if (protectedSize > imageSize - section.VirtualAddress)
			{
				return FALSE;
			}

			const UINTN sectionEnd = section.VirtualAddress + sectionSize;
			if (entryPointOffset >= section.VirtualAddress && entryPointOffset < sectionEnd)
			{
				entryPointIsExecutable = TRUE;
			}
			foundExecutableSection = TRUE;
		}

		if (!foundExecutableSection || !entryPointIsExecutable)
		{
			return FALSE;
		}

		for (UINT16 i = 0; i < sectionCount; ++i)
		{
			const PE32SectionHeader& section = sections[i];
			if ((section.Characteristics & PE32SectionFlags::MemExecute) == 0)
			{
				continue;
			}

			const UINTN sectionSize = section.Misc.VirtualSize > section.SizeOfRawData
				? section.Misc.VirtualSize
				: section.SizeOfRawData;
			const UINTN protectedSize = AlignUp(sectionSize, PageSize);
			const Boot::System::MemoryManagement::AllocatorStatus status =
				Boot::System::MemoryManagement::EfiAllocator::ProtectExecutableReadOnlyPages(
					&image[section.VirtualAddress], protectedSize / PageSize);
			if (status != Boot::System::MemoryManagement::AllocatorStatus::Success)
			{
				return FALSE;
			}
		}

		return TRUE;
	}
#endif

	PE32::PE32(FileSystem::FileHandle* handle)
	{
		_EntryPoint = nullptr;
		_EntryPointOffset = 0;
		_dataBufferPageCount = 0;
		SizeOfDataBuffer = 0;
		SectionHeaders = nullptr;
		OptHdr.PE32 = nullptr;
		OptHdr.PE32PLUS = nullptr;
		DataBuffer = nullptr;

		_dosHdrValid = FALSE;
		_peHdrValid = FALSE;
		_optHdrValid = FALSE;
		_sectionHdrValid = FALSE;
		_dataBufferValid = FALSE;

		if (!ReadAt(handle, 0, sizeof(DOSHdr), &DOSHdr) || DOSHdr.Magic.Value != 0x5A4D)
		{
			return;
		}

		_dosHdrValid = TRUE;

		if (DOSHdr.PEHeaderOffset < sizeof(DOSHdr) ||
			!ReadAt(handle, DOSHdr.PEHeaderOffset, sizeof(PE32hdr), &PE32hdr) || PE32hdr.Signature.Value != 0x00004550)
		{
			return;
		}
		_peHdrValid = TRUE;

		const UINT64 optionalHeaderOffset = (UINT64)DOSHdr.PEHeaderOffset + sizeof(PE32hdr);
		if (PE32hdr.SizeOfOptionalHeader < sizeof(OptHdrCommon) ||
			!ReadAt(handle, optionalHeaderOffset, sizeof(OptHdrCommon), &OptHdrCommon))
		{
			return;
		}

		UINTN fixedOptionalHeaderSize = 0;
		UINTN numberOfDirectoriesOffset = 0;
		UINTN directoriesOffset = 0;
		UINT32 numberOfDirectories = 0;
		BOOLEAN isPE32Plus = FALSE;
		if (OptHdrCommon.Magic.Value == 0x010b)
		{
			fixedOptionalHeaderSize = 96;
			numberOfDirectoriesOffset = 92;
			directoriesOffset = 96;
		}
		else if (OptHdrCommon.Magic.Value == 0x020b)
		{
			fixedOptionalHeaderSize = 112;
			numberOfDirectoriesOffset = 108;
			directoriesOffset = 112;
			isPE32Plus = TRUE;
		}
		else
		{
			return;
		}

		if (PE32hdr.SizeOfOptionalHeader < fixedOptionalHeaderSize ||
			!ReadAt(handle, optionalHeaderOffset + numberOfDirectoriesOffset, sizeof(numberOfDirectories), &numberOfDirectories))
		{
			return;
		}

		if (numberOfDirectories > MAX_PE32_DATA_DIRECTORIES ||
			numberOfDirectories > (PE32hdr.SizeOfOptionalHeader - directoriesOffset) / sizeof(PE32DataDirectory))
		{
			return;
		}

		UINT8* optionalHeaderBytes = new UINT8[PE32hdr.SizeOfOptionalHeader];
		if (optionalHeaderBytes == nullptr)
		{
			return;
		}
		const BOOLEAN optionalHeaderReadable = ReadAt(handle, optionalHeaderOffset, PE32hdr.SizeOfOptionalHeader, optionalHeaderBytes);
		delete[] optionalHeaderBytes;
		if (!optionalHeaderReadable)
		{
			return;
		}

		if (handle->SetPosition(optionalHeaderOffset) != Efi::Status::Success)
		{
			return;
		}
		OptHdrCommon = PE32OptionHeader(handle);
		if (isPE32Plus)
		{
			if (handle->SetPosition(optionalHeaderOffset + sizeof(OptHdrCommon)) != Efi::Status::Success)
			{
				return;
			}
			OptHdr.PE32PLUS = new PE32OptionHeader64(handle);
			if (OptHdr.PE32PLUS == nullptr)
			{
				return;
			}
			SizeOfDataBuffer = OptHdr.PE32PLUS->SizeOfImage;
		}
		else
		{
			if (handle->SetPosition(optionalHeaderOffset + sizeof(OptHdrCommon)) != Efi::Status::Success)
			{
				return;
			}
			OptHdr.PE32 = new PE32OptionHeader32(handle);
			if (OptHdr.PE32 == nullptr)
			{
				return;
			}
			SizeOfDataBuffer = OptHdr.PE32->SizeOfImage;
		}

		_optHdrValid = TRUE;
		const UINT32 sectionAlignment = isPE32Plus ? OptHdr.PE32PLUS->SectionAlignment : OptHdr.PE32->SectionAlignment;
		const UINT32 fileAlignment = isPE32Plus ? OptHdr.PE32PLUS->FileAlignment : OptHdr.PE32->FileAlignment;
		const UINT64 preferredImageBase = isPE32Plus ? OptHdr.PE32PLUS->ImageBase : OptHdr.PE32->ImageBase;
		const UINT32 win32VersionValue = isPE32Plus ? OptHdr.PE32PLUS->Win32VersionValue : OptHdr.PE32->Win32VersionValue;
		const UINT32 loaderFlags = isPE32Plus ? OptHdr.PE32PLUS->LoaderFlags : OptHdr.PE32->LoaderFlags;
		if (sectionAlignment == 0 || fileAlignment == 0 || sectionAlignment < fileAlignment ||
			(sectionAlignment < 0x1000 ? fileAlignment != sectionAlignment :
				(fileAlignment < 512 || fileAlignment > 0x10000 || !IsPowerOfTwo(fileAlignment))) ||
			(preferredImageBase & 0xFFFF) != 0 || (SizeOfDataBuffer % sectionAlignment) != 0 ||
			win32VersionValue != 0 || loaderFlags != 0 || (isPE32Plus && SizeOfDataBuffer > 0x80000000))
		{
			return;
		}

		const UINT64 sectionHeadersOffset = optionalHeaderOffset + PE32hdr.SizeOfOptionalHeader;
		const UINTN sectionHeadersSize = (UINTN)PE32hdr.NumberOfSections * sizeof(PE32SectionHeader);
		if (PE32hdr.NumberOfSections == 0 || sectionHeadersSize / sizeof(PE32SectionHeader) != PE32hdr.NumberOfSections ||
			sectionHeadersOffset > handle->Size || sectionHeadersSize > handle->Size - sectionHeadersOffset ||
			SizeOfDataBuffer == 0)
		{
			return;
		}

		SectionHeaders = new PE32SectionHeader[PE32hdr.NumberOfSections];
		if (SectionHeaders == nullptr)
		{
			return;
		}

		if (!ReadAt(handle, sectionHeadersOffset, sectionHeadersSize, SectionHeaders))
		{
			return;
		}
		_sectionHdrValid = TRUE;

		const UINT32 sizeOfHeaders = isPE32Plus ? OptHdr.PE32PLUS->SizeOfHeaders : OptHdr.PE32->SizeOfHeaders;
		const UINT64 sectionHeadersEnd = sectionHeadersOffset + sectionHeadersSize;
		if (sizeOfHeaders == 0 || sizeOfHeaders < sectionHeadersEnd || sizeOfHeaders > SizeOfDataBuffer ||
			sizeOfHeaders > handle->Size || (sizeOfHeaders % fileAlignment) != 0)
		{
			return;
		}

		UINT64 expectedVirtualAddress = AlignUp(sizeOfHeaders, sectionAlignment);
		UINT64 previousRawEnd = sizeOfHeaders;
		for (UINT16 i = 0; i < PE32hdr.NumberOfSections; ++i)
		{
			const PE32SectionHeader& section = SectionHeaders[i];
			const UINTN virtualSize = section.Misc.VirtualSize > section.SizeOfRawData ? section.Misc.VirtualSize : section.SizeOfRawData;
			if (virtualSize == 0 || section.VirtualAddress != expectedVirtualAddress || section.VirtualAddress > SizeOfDataBuffer ||
				virtualSize > SizeOfDataBuffer - section.VirtualAddress ||
				(section.SizeOfRawData != 0 && (section.PointerToRawData < sizeOfHeaders ||
					section.PointerToRawData < previousRawEnd || (section.PointerToRawData % fileAlignment) != 0 ||
					(section.SizeOfRawData % fileAlignment) != 0)) || section.PointerToRawData > handle->Size ||
				section.SizeOfRawData > handle->Size - section.PointerToRawData)
			{
				return;
			}
			if (sectionAlignment < 0x1000 && section.SizeOfRawData != 0 && section.PointerToRawData != section.VirtualAddress)
			{
				return;
			}
			expectedVirtualAddress = AlignUp((UINT64)section.VirtualAddress + virtualSize, sectionAlignment);
			if (section.SizeOfRawData != 0)
			{
				previousRawEnd = (UINT64)section.PointerToRawData + section.SizeOfRawData;
			}
		}

		_dataBufferPageCount = (SizeOfDataBuffer - 1) / PageSize + 1;
		Boot::System::MemoryManagement::Allocator* allocator =
			Boot::System::MemoryManagement::Allocator::GetInstance();
		if (allocator == nullptr || !allocator->IsInitalized())
		{
			_dataBufferPageCount = 0;
			return;
		}
		DataBuffer = static_cast<UINT8*>(allocator->AllocatePageZeroed(_dataBufferPageCount));
		if (DataBuffer == nullptr || !ReadAt(handle, 0, sizeOfHeaders, DataBuffer))
		{
			return;
		}

		for (UINT16 i = 0; i < PE32hdr.NumberOfSections; ++i)
		{
			const PE32SectionHeader& section = SectionHeaders[i];
			if (section.SizeOfRawData != 0 &&
				!ReadAt(handle, section.PointerToRawData, section.SizeOfRawData, &DataBuffer[section.VirtualAddress]))
			{
				return;
			}
		}

		UINT32 numberOfDataDirectories = 0;
		PE32DataDirectory* dataDirectories = nullptr;
		if (!isPE32Plus)
		{
			numberOfDataDirectories = OptHdr.PE32->NumberOfRvaAndSizes;
			dataDirectories = OptHdr.PE32->DataDirectories;
		}
		else
		{
			numberOfDataDirectories = OptHdr.PE32PLUS->NumberOfRvaAndSizes;
			dataDirectories = OptHdr.PE32PLUS->DataDirectories;
		}

		const UINT64 actualImageBase = (UINT64)(UINTN)DataBuffer;
		if (actualImageBase != preferredImageBase)
		{
			if ((PE32hdr.Characteristics & PECharacteristics::RelocsStripped) != 0)
			{
				return;
			}

			if (numberOfDataDirectories > PE32_DATA_DIRECTORY_BASERELOC && dataDirectories != nullptr)
			{
				const PE32DataDirectory& relocationDirectory = dataDirectories[PE32_DATA_DIRECTORY_BASERELOC];
				if ((relocationDirectory.VirtualAddress == 0) != (relocationDirectory.Size == 0) ||
					(relocationDirectory.VirtualAddress != 0 &&
						!ApplyBaseRelocations(DataBuffer, SizeOfDataBuffer, relocationDirectory, actualImageBase - preferredImageBase, isPE32Plus)))
				{
					return;
				}
			}
		}

		if (OptHdrCommon.AddressOfEntryPoint >= SizeOfDataBuffer)
		{
			return;
		}

#if defined(ARM64) || defined(_M_ARM64)
		if (!ProtectArm64ExecutableSections(DataBuffer, SizeOfDataBuffer, SectionHeaders,
			PE32hdr.NumberOfSections, OptHdrCommon.AddressOfEntryPoint))
		{
			return;
		}
#endif

		_EntryPointOffset = OptHdrCommon.AddressOfEntryPoint;
		_EntryPoint = &DataBuffer[OptHdrCommon.AddressOfEntryPoint];
		_dataBufferValid = TRUE;
	}

	PE32::~PE32()
	{
		if (DataBuffer != nullptr && _dataBufferPageCount != 0)
		{
			Boot::System::MemoryManagement::Allocator* allocator =
				Boot::System::MemoryManagement::Allocator::GetInstance();
			if (allocator != nullptr && allocator->IsInitalized())
				allocator->FreePage(DataBuffer, _dataBufferPageCount);
		}
		delete[] SectionHeaders;
		if (OptHdrCommon.Magic.Value == 0x010b && OptHdr.PE32 != nullptr)
		{
			delete[] OptHdr.PE32->DataDirectories;
			delete OptHdr.PE32;
		}
		else if (OptHdrCommon.Magic.Value == 0x020b && OptHdr.PE32PLUS != nullptr)
		{
			delete[] OptHdr.PE32PLUS->DataDirectories;
			delete OptHdr.PE32PLUS;
		}
	}

	BOOLEAN PE32::IsDosHdrValid() const
	{
		return _dosHdrValid;
	}
	BOOLEAN PE32::IsPEHdrValid() const
	{
		return _peHdrValid;
	}

	BOOLEAN PE32::IsOptHdrValid() const
	{
		return _optHdrValid;
	}

	BOOLEAN PE32::IsSectionHdrValid() const
	{
		return _sectionHdrValid;
	}

	BOOLEAN PE32::IsDataBufferValid() const
	{
		return _dataBufferValid;
	}

	BOOLEAN PE32::GetDataDirectory(UINTN index, PE32DataDirectory* directory) const
	{
		if (!_optHdrValid || directory == nullptr)
		{
			return FALSE;
		}

		const UINT32 directoryCount = OptHdrCommon.Magic.Value == 0x010b
			? OptHdr.PE32->NumberOfRvaAndSizes
			: OptHdr.PE32PLUS->NumberOfRvaAndSizes;
		PE32DataDirectory* directories = OptHdrCommon.Magic.Value == 0x010b
			? OptHdr.PE32->DataDirectories
			: OptHdr.PE32PLUS->DataDirectories;
		if (index >= directoryCount || directories == nullptr)
		{
			return FALSE;
		}

		*directory = directories[index];
		return TRUE;
	}

	BOOLEAN PE32::GetSectionForRva(UINT32 rva, const PE32SectionHeader** section) const
	{
		if (!_sectionHdrValid || section == nullptr)
		{
			return FALSE;
		}

		for (UINT16 i = 0; i < PE32hdr.NumberOfSections; ++i)
		{
			const PE32SectionHeader& candidate = SectionHeaders[i];
			const UINTN sectionSize = candidate.Misc.VirtualSize > candidate.SizeOfRawData
				? candidate.Misc.VirtualSize
				: candidate.SizeOfRawData;
			if (rva >= candidate.VirtualAddress && rva - candidate.VirtualAddress < sectionSize)
			{
				*section = &candidate;
				return TRUE;
			}
		}

		*section = nullptr;
		return FALSE;
	}

	UINT8* PE32::GetRvaData(UINT32 rva, UINTN size)
	{
		if (!_dataBufferValid || rva > SizeOfDataBuffer || size > SizeOfDataBuffer - rva)
		{
			return nullptr;
		}
		return &DataBuffer[rva];
	}

	const UINT8* PE32::GetRvaData(UINT32 rva, UINTN size) const
	{
		if (!_dataBufferValid || rva > SizeOfDataBuffer || size > SizeOfDataBuffer - rva)
		{
			return nullptr;
		}
		return &DataBuffer[rva];
	}

	const UINTN PE32::GetEntryPointOffset() const
	{
		return _EntryPointOffset;
	}

	const VOID_PTR PE32::GetEntryPoint() const
	{
		return _EntryPoint;
	}
}
