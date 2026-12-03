#pragma once
#include <TypeDefs.h>
#include <FileSystem/FileHandle.h>
#include <FileTypes/PE/PE32OptionHeader32.h>
#include <FileTypes/PE/PE32OptionHeader64.h>
#include <LibCommon/Executable/PE/PEFormat.h>

namespace Kernel::FileTypes::PE
{
	using namespace MyOS::Common::Executable::PE;

#pragma pack(push, 1)
	struct PE32Header : PE32HeaderLayout
	{
	public:
		PE32Header();
		PE32Header(FileSystem::FileHandle* handle);
	};
#pragma pack(pop)
	static_assert(sizeof(PE32Header) == sizeof(PE32HeaderLayout));
}
