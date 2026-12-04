#include "FileHandle.h"

namespace Boot::FileSystem
{
	Debugging::Debugger* _FSDebugger = nullptr;

	FileHandle::FileHandle(Efi::FileProtocol* file, FileInfo* i, FileMode mode, UINT64 attribs)
	{
		// Initialize members to safe defaults so early returns don't leave members uninitialized
		Mode = FileMode::Create;
		Attributes = 0;
		Info = FileInfo();
		Size = 0;
		_File = nullptr;

		/*Check if the file is null, if it is, return an error*/
		if (file == nullptr)
		{
			if (_FSDebugger != nullptr)
			{
				_FSDebugger->PrintErrorLine(u"FileHandle::FileHandle: file == nullptr");
			}
			return;
		}
		if (i == nullptr)
		{
			if (_FSDebugger != nullptr)
			{
				_FSDebugger->PrintErrorLine(u"FileHandle::FileHandle: i == nullptr");
			}
			return;
		}

		Mode = mode;
		Size = i->FileSize;
		Info = *i;
		_File = file;
		Attributes = attribs;
	}

	FileHandle FileHandle::Create(Efi::FileProtocol* file, FileInfo* i, FileMode mode, UINT64 attribs)
	{
		return FileHandle(file, i,mode,attribs);
	}

	Efi::Status FileHandle::Read(UINTN* bufferSize, void* buffer)
	{
		if (_File == nullptr || bufferSize == nullptr || (*bufferSize != 0 && buffer == nullptr))
			return Efi::Status::InvalidParameter;
		return _File->Read(_File, bufferSize, buffer);
	}

	Efi::Status FileHandle::ReadAt(UINT64 offset, UINTN requested, UINTN* bytesRead, void* buffer)
	{
		if (bytesRead == nullptr)
			return Efi::Status::InvalidParameter;
		*bytesRead = 0;
		if (_File == nullptr || (requested != 0 && buffer == nullptr))
			return Efi::Status::InvalidParameter;
		if (offset > Size)
			return Efi::Status::InvalidParameter;
		if (offset == Size || requested == 0)
			return Efi::Status::Success;

		const UINT64 remaining = Size - offset;
		const UINTN boundedRequest = remaining < requested ? static_cast<UINTN>(remaining) : requested;
		Efi::Status status = _File->SetPosition(_File, offset);
		if (status != Efi::Status::Success)
			return status;
		*bytesRead = boundedRequest;
		return _File->Read(_File, bytesRead, buffer);
	}

	Efi::Status FileHandle::Read(const UINTN bufferSize, void* buffer)
	{
		UINTN requested = bufferSize;
		return Read(&requested, buffer);
	}

	Efi::Status FileHandle::GetPosition(UINT64* position)
	{
		if (_File == nullptr || position == nullptr)
			return Efi::Status::InvalidParameter;
		return _File->GetPosition(_File, position);
	}

	Efi::Status FileHandle::SetPosition(const UINT64 position)
	{
		if (_File == nullptr)
			return Efi::Status::InvalidParameter;
		return _File->SetPosition(_File, position);
	}

	Efi::Status FileHandle::Close()
	{
		if (_File == nullptr)
			return Efi::Status::InvalidParameter;
		Efi::Status status = _File->Close(_File);
		if (status == Efi::Status::Success)
			_File = nullptr;
		return status;
	}

	void SetFileSystemDebugger(Debugging::Debugger* debugger)
	{
		_FSDebugger = debugger;
	}
}
