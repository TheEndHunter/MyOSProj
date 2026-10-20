#pragma once
#include "UEFIDef.h"

namespace Efi
{
	enum class ParityType : UINT32
	{
		DefaultParity,
		NoParity,
		EvenParity,
		OddParity,
		MarkParity,
		SpaceParity
	};
}