#pragma once

#include "TypeDefs.h"
#include <System/Boot/BootInformation.h>

namespace kernel
{
	void CDECL KrnlMain(const Kernel::System::Boot::BootInformation* bootInformation);
}
