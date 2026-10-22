#include <Graphics/Font/FontManager.h>
#include <System/Boot/BootInformation.h>

namespace Common::Graphics::Font
{
	BOOLEAN FontManager::LoadPSF1Font(
		const Common::System::Boot::BootInformation* bootInformation,
		Common::Graphics::Font::PCSF::PCSF1* font)
	{
		if (bootInformation == nullptr || font == nullptr ||
			bootInformation->Version != Common::System::Boot::BootInformationVersion ||
			bootInformation->Size < sizeof(Common::System::Boot::BootInformation) ||
			bootInformation->FontData == nullptr || bootInformation->FontSize == 0)
			return FALSE;

		return font->Load(bootInformation->FontData, bootInformation->FontSize);
	}
}
