#include <Graphics/Font/FontManager.h>
#include <System/Boot/BootInformation.h>

namespace Kernel::Graphics::Font
{
	BOOLEAN FontManager::LoadPSF1Font(
		const Kernel::System::Boot::BootInformation* bootInformation,
		Kernel::Graphics::Font::PCSF::PCSF1* font)
	{
		if (!MyOS::BootProtocol::IsValidBootInformation(bootInformation) || font == nullptr)
			return FALSE;

		const UINTN maximumAddress = static_cast<UINTN>(-1);
		if (bootInformation->BootModuleCount > maximumAddress / sizeof(Kernel::System::Boot::BootModule) ||
			bootInformation->BootModulesAddress > maximumAddress ||
			bootInformation->BootModuleCount * sizeof(Kernel::System::Boot::BootModule) >
				maximumAddress - static_cast<UINTN>(bootInformation->BootModulesAddress))
			return FALSE;
		const auto* modules = reinterpret_cast<const Kernel::System::Boot::BootModule*>(
			static_cast<UINTN>(bootInformation->BootModulesAddress));
		for (UINT64 index = 0; index < bootInformation->BootModuleCount; ++index)
		{
			const auto& module = modules[index];
			if (module.Type != Kernel::System::Boot::BootModuleType::Font)
				continue;
			if (module.PhysicalAddress == 0 || module.FileSize == 0 || module.FileSize > maximumAddress ||
				module.AllocationSize < module.FileSize || module.AllocationSize > maximumAddress ||
				module.PhysicalAddress > maximumAddress - module.AllocationSize)
				return FALSE;
			return font->Load(reinterpret_cast<const UINT8*>(static_cast<UINTN>(module.PhysicalAddress)),
				static_cast<UINTN>(module.FileSize));
		}
		return FALSE;
	}
}
