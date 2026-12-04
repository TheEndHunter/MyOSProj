#pragma once
#include <TypeDefs.h>
#include <SystemTable.h>
#include <Protocols/IO/Media/SimpleFileSystemProtocol.h>
#include <Status.h>
#include <FileSystem/FileInfo.h>
#include <FileSystem/FileMode.h>
#include <FileSystem/FileAttribute.h>
#include <Debugging/Debugger.h>

namespace Boot::FileSystem
{
	namespace ESP
	{
		class ESP_FS_Context;
	}

	void SetFileSystemDebugger(Debugging::Debugger* debugger);

	ALIGN(8) struct FileHandle
	{
		friend class ESP::ESP_FS_Context;
	protected:
		FileHandle(Efi::FileProtocol* file, FileInfo* i, FileMode mode, UINT64 attribs);
	public:
		constexpr FileHandle() : Mode(FileMode::Create), Attributes(0),Info(), Size(0),_File(nullptr){} // Default constructor
		FileHandle(FileHandle&& handle) noexcept : Mode(handle.Mode), Attributes(handle.Attributes), Info(handle.Info), Size(handle.Size), _File(handle._File)
		{
			handle._File = nullptr;
		}
		FileHandle(const FileHandle&) = delete;
		FileHandle& operator=(const FileHandle&) = delete;
		FileHandle& operator=(FileHandle&&) = delete;

		static FileHandle Create(Efi::FileProtocol* file, FileInfo* i, FileMode mode, UINT64 attribs);
		FileMode Mode;
		UINT64 Attributes;
		FileInfo Info;
		UINT64 Size;
		BOOLEAN IsValid() const { return _File != nullptr; };
		Efi::Status Read(UINTN* bufferSize, void* buffer);
		Efi::Status ReadAt(UINT64 offset, UINTN requested, UINTN* bytesRead, void* buffer);
		Efi::Status Read(const UINTN bufferSize, void* buffer);
		Efi::Status GetPosition(UINT64* position);
		Efi::Status SetPosition(const UINT64 position);
		Efi::Status Close();

		template<typename Type>
		Efi::Status Read(Type* buffer)
		{
			return Read(sizeof(Type), buffer);
		};

		template<typename Type>
		Efi::Status Read(Type* buffer, UINTN count)
		{
			return count > MAX_UINTN / sizeof(Type)
				? Efi::Status::InvalidParameter
				: Read(sizeof(Type) * count, buffer);
		};

	protected:
		Efi::FileProtocol* _File;
	};
}