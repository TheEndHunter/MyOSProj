#pragma once

#include <TypeDefs.h>
#include <FileTypes/PCSF/PCSF1.h>

namespace Common::System::Boot
{
	struct BootInformation;
}

namespace Common::Graphics::Font
{
	class FontManager
	{
	public:
		static BOOLEAN LoadPSF1Font(
			const Common::System::Boot::BootInformation* bootInformation,
			Common::Graphics::Font::PCSF::PCSF1* font);
	};
}
