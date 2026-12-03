#include <Graphics/Font/FontManager.h>
#include <System/Boot/BootInformation.h>

namespace Kernel::Graphics::Font
{
	BOOLEAN FontManager::LoadPSF1Font(
		const Kernel::System::Boot::BootInformation* bootInformation,
		Kernel::Graphics::Font::PCSF::PCSF1* font)
	{
		if (bootInformation == nullptr || font == nullptr ||
			bootInformation->Version != Kernel::System::Boot::BootInformationVersion ||
			bootInformation->Size < sizeof(Kernel::System::Boot::BootInformation) ||
			bootInformation->FontData == nullptr || bootInformation->FontSize == 0)
			return FALSE;

		return font->Load(bootInformation->FontData, bootInformation->FontSize);
	}
}
