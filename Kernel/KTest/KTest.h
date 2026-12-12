#pragma once

#include "../TypeDefs.h"
#include <System/KernelConsole.h>

namespace Kernel
{
	namespace System
	{
		namespace KTest
		{

			void WriteSerialText(const CHAR8* text);

			const CHAR8* GetResultColor(const CHAR8* result);

			ConsoleColour GetResultConsoleColour(const CHAR8* result);

			void WriteResult(Console& console, const CHAR8* name, const CHAR8* result);

			void WriteEarlyResult(const CHAR8* name, const CHAR8* result);

#if defined(_DEBUG)
			void WriteDiagnosticText(Console& console, const CHAR8* text);
			void WriteDiagnosticHex64(Console& console, UINT64 value);
#endif
		}
	}
}
