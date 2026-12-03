#pragma once
#include <TypeDefs.h>
#include <FileSystem/FileHandle.h>
#include <LibCommon/Executable/PE/PEFormat.h>

namespace Kernel::FileTypes::PE
{
	using namespace MyOS::Common::Executable::PE;

#pragma pack(push,1)
	struct PE32DataDirectory : PE32DataDirectoryLayout
	{
	public:
		PE32DataDirectory();
		PE32DataDirectory(FileSystem::FileHandle* hndl);
	};
#pragma pack(pop)
	static_assert(sizeof(PE32DataDirectory) == sizeof(PE32DataDirectoryLayout));
}
