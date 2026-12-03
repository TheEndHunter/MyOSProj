#pragma once
#include "TypeDefs.h"

namespace Kernel::System::Environment
{
	enum StringComparisonMode
	{
		Compare = 0,
		Contains = 1,
		StartsWith = 2,
		EndsWith = 3,
	};
}
