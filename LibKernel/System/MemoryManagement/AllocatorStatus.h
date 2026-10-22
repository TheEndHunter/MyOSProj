#pragma once
#include <TypeDefs.h>

namespace Common::System::MemoryManagement
{
	enum class AllocatorStatus : UINT64
	{
		Success = 0,
		InvalidParameters = 1,
		NotInitialized = 2,
		NotEnoughMemory = 3,
		NotEnoughPages = 4,
		AccessDenied = 5,
		Unknown = 6
	};
}
