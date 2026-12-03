#pragma once

#include <TypeDefs.h>
#include <FileTypes/PCSF/PCSF1.h>
#include <System/Boot/BootInformation.h>

namespace Kernel::Graphics::Font
{
	class FontManager
	{
	public:
		static BOOLEAN LoadPSF1Font(
			const Kernel::System::Boot::BootInformation* bootInformation,
			Kernel::Graphics::Font::PCSF::PCSF1* font);
	};
}
