#pragma once

#include <TypeDefs.h>
#include <FileSystem/FileHandle.h>
#include <LibCommon/Executable/PE/PEFormat.h>

namespace Kernel::FileTypes::PE
{
	using namespace MyOS::Common::Executable::PE;
#pragma pack(push, 1)
	struct PE32SectionHeader : PE32SectionHeaderLayout
	{
	public:
		PE32SectionHeader();
		PE32SectionHeader(FileSystem::FileHandle* handle);
	};
#pragma pack(pop)
	static_assert(sizeof(PE32SectionHeader) == sizeof(PE32SectionHeaderLayout));
}
