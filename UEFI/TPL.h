#pragma once
#include "UEFIDef.h"

namespace Efi
{
	typedef UINTN TPL;
	

	inline constexpr TPL EFI_TPL_APPLICATION = 4;
	inline constexpr TPL EFI_TPL_CALLBACK = 8;
	inline constexpr TPL EFI_TPL_NOTIFY = 16;
	inline constexpr TPL EFI_TPL_HIGH_LEVEL = 31;
};
