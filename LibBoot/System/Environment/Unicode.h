#pragma once
#include <System/Environment/Unicode/UTFTemplate.h>
#include <System/Environment/Unicode/UTFCHAR.h>
#include <System/Environment/Unicode/UTFCHAR8.h>
#include <System/Environment/Unicode/UTFCHAR16.h>
#include <System/Environment/Unicode/UTFCHAR32.h>
#include <Protocols/IO/Peripheral/InputKey.h>

namespace Common::System::Environment
{
	template<IsChar StrType>
	const StrType* GetFunctionKeySequenceFromUefiInputKey(const Efi::InputKey& key)
	{
		return GetFunctionKeySequenceFromUefiScanCode<StrType>(key.ScanCode);
	}
}
