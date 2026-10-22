#include "FileInfo.h"
#include <System/IO/FileSystems/FAT.h>

namespace Common::FileSystem
{
	FileInfo FileInfo::Create(const Common::System::IO::FileSystems::FAT::FATDirectoryEntry& entry, const CHAR16* fileName)
	{
		FileInfo info{};
		info.Size = sizeof(FileInfo);
		info.FileSize = entry.file_size;
		info.Attribute = entry.attributes & 0x37;
		info.FileName = fileName;

		auto setDate = [](UINT16 date, FileTimestamp* timestamp)
		{
			timestamp->Year = static_cast<UINT16>(1980 + ((date >> 9) & 0x7F));
			timestamp->Month = static_cast<UINT8>((date >> 5) & 0x0F);
			timestamp->Day = static_cast<UINT8>(date & 0x1F);
		};
		auto setTime = [](UINT16 time, FileTimestamp* timestamp)
		{
			timestamp->Hour = static_cast<UINT8>((time >> 11) & 0x1F);
			timestamp->Minute = static_cast<UINT8>((time >> 5) & 0x3F);
			timestamp->Second = static_cast<UINT8>((time & 0x1F) * 2);
		};

		setDate(entry.create_date, &info.CreateTime);
		setTime(entry.create_time, &info.CreateTime);
		info.CreateTime.Nanosecond = static_cast<UINT32>(entry.create_time_ms) * 10000000;
		setDate(entry.last_access_date, &info.LastAccessTime);
		setDate(entry.last_mod_date, &info.ModificationTime);
		setTime(entry.last_mod_time, &info.ModificationTime);
		return info;
	}
}