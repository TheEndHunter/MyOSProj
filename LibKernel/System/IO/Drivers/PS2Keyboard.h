#pragma once

#include <TypeDefs.h>

namespace Kernel::IO::Drivers
{
	enum class PS2KeyboardStatus : UINT8
	{
		Success,
		InvalidParameters,
		NotInitialized,
		NoKeyAvailable,
		UnsupportedArchitecture,
		IoError
	};

	class PS2Keyboard
	{
	public:
		static PS2KeyboardStatus Initialize();
		static PS2KeyboardStatus ReadKey(CHAR16* key);
	};
}
