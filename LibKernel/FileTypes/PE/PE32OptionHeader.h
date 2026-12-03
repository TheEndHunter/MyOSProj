#pragma once
#include <TypeDefs.h>
#include <FileSystem/FileHandle.h>
#include <LibCommon/Executable/PE/PEFormat.h>

namespace Kernel::FileTypes::PE
{
	using namespace MyOS::Common::Executable::PE;
#pragma pack(push, 1)
	struct PE32OptionHeader : PE32OptionHeaderLayout
	{
	public:
		PE32OptionHeader();
		PE32OptionHeader(FileSystem::FileHandle* handle);
	};
#pragma pack(pop)
	static_assert(sizeof(PE32OptionHeader) == sizeof(PE32OptionHeaderLayout));
}
