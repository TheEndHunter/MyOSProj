#pragma once
#include <TypeDefs.h>
#include <FileSystem/ESP/ESP_FS_Context.h>
#include <FileTypes/PCSF/PCSF1.h>
#include <FileTypes/PCSF/PCSF2.h>
#include <Debugging/Debugger.h>

namespace Boot::Graphics::Font
{
	void SetFontDebugLogger(Boot::Debugging::Debugger* debugger);

	class FontManager
	{
	public:
		static PCSF::PCSF1* LoadPSF1Font(Boot::FileSystem::ESP::ESP_FS_Context* fsCtx, const CHAR16* path);
		static PCSF::PCSF2* LoadPSF2Font(Boot::FileSystem::ESP::ESP_FS_Context* fsCtx, const CHAR16* path);
	};
}
