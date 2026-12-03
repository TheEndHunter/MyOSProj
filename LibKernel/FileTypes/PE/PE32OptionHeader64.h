#pragma once
#include <TypeDefs.h>
#include <FileTypes/PE/PE32DLLCharacteristics.h>
#include <FileSystem/FileHandle.h>
#include <FileTypes/PE/PE32DataDirectory.h>
#include <LibCommon/Executable/PE/PEFormat.h>

namespace Kernel::FileTypes::PE
{   
    using namespace MyOS::Common::Executable::PE;
#pragma pack(push, 1)
    struct PE32OptionHeader64 : PE32OptionHeader64Layout
	{
    public:
        PE32OptionHeader64(FileSystem::FileHandle* handle);
        PE32DataDirectory* DataDirectories;
	};
#pragma pack(pop)
    static_assert(sizeof(PE32OptionHeader64) == sizeof(PE32OptionHeader64Layout) + sizeof(PE32DataDirectory*));
}
