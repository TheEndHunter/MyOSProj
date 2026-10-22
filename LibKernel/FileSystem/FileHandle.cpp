#include "FileHandle.h"

namespace Common::FileSystem
{
	FileStatus FileHandle::Create(const FileOperations* operations, void* context, const FileInfo* info, FileMode mode, UINT64 attributes, FileHandle* result)
	{
		if (result == nullptr)
			return FileStatus::InvalidParameters;
		*result = FileHandle{};
		if (operations == nullptr || info == nullptr)
			return FileStatus::InvalidParameters;
		if ((mode & FileMode::Read) != 0 && operations->ReadAt == nullptr)
			return FileStatus::InvalidParameters;
		if ((mode & FileMode::Write) != 0 && operations->WriteAt == nullptr)
			return FileStatus::InvalidParameters;
		if ((mode & FileMode::Read) == 0 && (mode & FileMode::Write) == 0)
			return FileStatus::InvalidParameters;
		result->Mode = mode;
		result->Attributes = attributes;
		result->Info = *info;
		result->Size = info->FileSize;
		result->Operations = operations;
		result->Context = context;
		return FileStatus::Success;
	}

	FileStatus FileHandle::Read(UINTN* byteCount, void* buffer)
	{
		if (byteCount == nullptr || (*byteCount != 0 && buffer == nullptr))
			return FileStatus::InvalidParameters;
		if (!IsValid())
			return FileStatus::NotOpen;
		if ((Mode & FileMode::Read) == 0)
			return FileStatus::AccessDenied;
		if (Operations->ReadAt == nullptr)
			return FileStatus::Unsupported;
		if (*byteCount == 0)
			return FileStatus::Success;
		if (Position >= Size)
		{
			*byteCount = 0;
			return FileStatus::EndOfFile;
		}
		UINT64 remaining = Size - Position;
		UINTN requested = *byteCount;
		if (remaining < requested)
			requested = static_cast<UINTN>(remaining);
		UINTN bytesRead = 0;
		FileStatus status = Operations->ReadAt(Context, Position, requested, &bytesRead, buffer);
		if (bytesRead > requested)
		{
			*byteCount = 0;
			return FileStatus::IoError;
		}
		Position += bytesRead;
		*byteCount = bytesRead;
		return status == FileStatus::Success && bytesRead == 0 ? FileStatus::EndOfFile : status;
	}

	FileStatus FileHandle::Read(UINTN byteCount, void* buffer)
	{
		return Read(&byteCount, buffer);
	}

	FileStatus FileHandle::Write(UINTN* byteCount, const void* buffer)
	{
		if (byteCount == nullptr || (*byteCount != 0 && buffer == nullptr))
			return FileStatus::InvalidParameters;
		if (!IsValid())
			return FileStatus::NotOpen;
		if ((Attributes & FileAttribute::ReadOnly) != 0)
			return FileStatus::ReadOnly;
		if ((Mode & FileMode::Write) == 0)
			return FileStatus::AccessDenied;
		if (Operations->WriteAt == nullptr)
			return FileStatus::Unsupported;
		if (*byteCount == 0)
			return FileStatus::Success;
		if (*byteCount > MAX_UINT64 - Position)
			return FileStatus::InvalidParameters;
		UINTN requested = *byteCount;
		UINTN bytesWritten = 0;
		FileStatus status = Operations->WriteAt(Context, Position, requested, &bytesWritten, buffer);
		if (bytesWritten > requested)
		{
			*byteCount = 0;
			return FileStatus::IoError;
		}
		Position += bytesWritten;
		*byteCount = bytesWritten;
		if (Position > Size)
		{
			Size = Position;
			Info.FileSize = Position;
		}
		return status;
	}

	FileStatus FileHandle::Write(UINTN byteCount, const void* buffer)
	{
		return Write(&byteCount, buffer);
	}

	FileStatus FileHandle::GetPosition(UINT64* position) const
	{
		if (position == nullptr)
			return FileStatus::InvalidParameters;
		if (!IsValid())
			return FileStatus::NotOpen;
		*position = Position;
		return FileStatus::Success;
	}

	FileStatus FileHandle::SetPosition(UINT64 position)
	{
		if (!IsValid())
			return FileStatus::NotOpen;
		Position = position;
		return FileStatus::Success;
	}

	FileStatus FileHandle::Flush()
	{
		if (!IsValid())
			return FileStatus::NotOpen;
		return Operations->Flush == nullptr ? FileStatus::Unsupported : Operations->Flush(Context);
	}

	FileStatus FileHandle::Close()
	{
		if (!IsValid())
			return FileStatus::NotOpen;
		FileStatus status = Operations->Close == nullptr ? FileStatus::Success : Operations->Close(Context);
		if (status == FileStatus::Success)
		{
			Operations = nullptr;
			Context = nullptr;
		}
		return status;
	}

	FileStatus FileHandle::Delete()
	{
		if (!IsValid())
			return FileStatus::NotOpen;
		return Operations->Delete == nullptr ? FileStatus::Unsupported : Operations->Delete(Context);
	}

	BOOLEAN FileHandle::operator==(const FileHandle& right) const
	{
		return Operations == right.Operations && Context == right.Context && Mode == right.Mode
			&& Attributes == right.Attributes && Size == right.Size && Position == right.Position && Info == right.Info;
	}
}
