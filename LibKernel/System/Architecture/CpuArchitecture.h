#pragma once

#include <TypeDefs.h>

namespace Kernel::System::Architecture
{
	enum class CpuArchitectureStatus : UINT8
	{
		Success,
		UnsupportedArchitecture
	};

	class CpuArchitecture
	{
	public:
		// The caller must handle the idle-condition/interrupt-enable race before waiting.
		static CpuArchitectureStatus WaitForInterrupt();
		static CpuArchitectureStatus Halt();
	};
}
