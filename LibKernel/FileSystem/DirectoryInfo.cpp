#include "DirectoryInfo.h"

namespace Kernel::FileSystem
{
	DirectoryInfo DirectoryInfo::Create(const FileInfo& info)
	{
		DirectoryInfo directory{};
		directory.Size = info.Size;
		directory.FileSize = info.FileSize;
		directory.PhysicalSize = info.PhysicalSize;
		directory.CreateTime = info.CreateTime;
		directory.LastAccessTime = info.LastAccessTime;
		directory.ModificationTime = info.ModificationTime;
		directory.Attribute = info.Attribute;
		directory.DirectoryName = info.FileName;
		return directory;
	}
}