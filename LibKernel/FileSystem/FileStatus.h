#pragma once
#include <TypeDefs.h>


namespace Kernel::FileSystem
{
	/* All Status enums for file status */
	enum class FileStatus : UINT8
	{
		Success,
		EndOfFile,
		NotFound,
		NotOpen,
		NotEnoughMemory,
		ReadOnly,
		WriteOnly,
		NotEnoughSpace,
		AccessDenied,
		AlreadyExists,
		InvalidParameters,
		Unsupported,
		IoError
	};
}