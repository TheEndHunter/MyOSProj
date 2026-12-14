#pragma once

#include <System/Boot/BootInformation.h>
#include <TypeDefs.h>

namespace Kernel::System
{
	class Console;
}

namespace Kernel::Startup
{
	struct MountedVolumeView
	{
		const UINTN* Indices;
		UINTN Count;
	};

	enum class StorageInitializationStatus : UINT8
	{
		ContinueStartup,
		FileSystemRegistrationFailed,
		BootDeviceUnavailable
	};

	struct StorageInitializationResult
	{
		StorageInitializationStatus Status;
		MountedVolumeView MountedVolumes;
		BOOLEAN AhciInterruptDiagnosticPassed;
		BOOLEAN AhciInterruptDiagnosticExecuted;
	};

	using DecimalWriter = void (*)(Kernel::System::Console& console, UINTN value);
	using DiagnosticResultWriter = void (*)(Kernel::System::Console& console,
		const CHAR8* name, const CHAR8* result);

	struct StorageInitializationOutput
	{
		DecimalWriter WriteDecimal;
#if defined(KERNEL_ARCH_X64) && defined(_DEBUG)
		DiagnosticResultWriter WriteDiagnosticResult;
#endif
	};

	StorageInitializationResult InitializeStorage(
		const Kernel::System::Boot::BootInformation* bootInformation,
		Kernel::System::Console& console,
		const StorageInitializationOutput& output);
}