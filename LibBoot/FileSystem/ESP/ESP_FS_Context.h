#pragma once
#include <TypeDefs.h>
#include <Status.h>
#include <SystemTable.h>
#include <Protocols/IO/Media/SimpleFileSystemProtocol.h>
#include <FileSystem/FileInfo.h>
#include <FileSystem/FileMode.h>
#include <FileSystem/FileAttribute.h>
#include <FileSystem/FileHandle.h>
#include <System/Environment/StringComparisonMode.h>

namespace Boot::FileSystem::ESP
{
	void SetESPDebugger(Debugging::Debugger* _debug);

	class ESP_FS_Context
	{
	protected:
		ESP_FS_Context(Efi::SystemTable* sysTbl, Efi::Handle imgHndl, Efi::Handle devHNDL, Efi::SimpleFileSystemProtocol* fsp) : LastStatus(Efi::Status::NotReady), _isVolumeOpen(FALSE), _deviceHandle(devHNDL), _sysTable(sysTbl), _imgHndl(imgHndl), _fs(fsp), _root(nullptr), _cwd(nullptr)
		{
		}

		ESP_FS_Context() : LastStatus(Efi::Status::NotReady), _isVolumeOpen(FALSE), _deviceHandle(nullptr), _sysTable(nullptr), _imgHndl(nullptr), _fs(nullptr), _root(nullptr), _cwd(nullptr)
        {  
        }
		
	public:
		static const UINTN QueryFSCount(Efi::SystemTable* sysTable, Efi::Handle hnd);
		static ESP_FS_Context GetFileSystem(Efi::SystemTable* sysTable, Efi::Handle hnd, const CHAR16* label, OUT Efi::Status* status, Boot::System::Environment::StringComparisonMode mode = Boot::System::Environment::StringComparisonMode::Compare, Boot::System::Environment::StringCulture culture = Boot::System::Environment::StringCulture::InvariantCulture);
		static const ESP_FS_Context EmptyFS;
		Efi::Handle GetDeviceHandle() const { return _deviceHandle; }

		BOOLEAN OpenVolume();
		void CloseVolume();
		FileHandle OpenFile(FileInfo* fileInfo, FileMode mode, UINT64 attribs);
		FileHandle OpenFile(const CHAR16* path, FileInfo* fileInfo, FileMode mode, UINT64 attribs);
		void CloseFile(FileHandle& handle);
		FileInfo GetFileInfo(const CHAR16* path);
		BOOLEAN operator ==(const ESP_FS_Context& right)
		{
			/*Compare all members for equality, if one fails return false, otherwise return true*/
			if (_deviceHandle != right._deviceHandle)
				return false;

			if (_fs != right._fs)
				return false;

            if (_root != right._root)
				return false;

			if (_cwd != right._cwd)
				return false;

			if (_isVolumeOpen != right._isVolumeOpen)
				return false;

			if (_sysTable != right._sysTable)
				return false;

			return true;
		}
		BOOLEAN operator !=(const ESP_FS_Context& right)
		{
			return !(*this == right);
		}

		Efi::Status LastStatus;
	private:
		BOOLEAN _isVolumeOpen;
		Efi::Handle _deviceHandle;
		Efi::SystemTable* _sysTable;
		Efi::Handle _imgHndl;
		Efi::SimpleFileSystemProtocol* _fs;
		Efi::FileProtocol* _root;
		Efi::FileProtocol* _cwd;
	};
}

