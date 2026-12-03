#pragma once
#include <TypeDefs.h>
#include <FileSystem/FileHandle.h>
#include <LibCommon/Executable/PE/PEFormat.h>

namespace Kernel::FileTypes::MSDOS
{
	using namespace MyOS::Common::Executable::PE;
#pragma pack(push, 1)
	struct DOSHeader : DOSHeaderLayout
	{
	public:
		DOSHeader();
		DOSHeader(Kernel::FileSystem::FileHandle* handle);

		static const BOOLEAN VerifySignature(const DOSHeader* header);

	};
#pragma pack(pop)
	static_assert(sizeof(DOSHeader) == sizeof(DOSHeaderLayout));
}
