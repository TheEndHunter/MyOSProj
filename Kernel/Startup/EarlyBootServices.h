#pragma once

#include "../TypeDefs.h"

namespace Kernel::Startup
{
	void WriteEarlyText(const CHAR8* text);
	void WriteEarlyDecimal(UINTN value);
}