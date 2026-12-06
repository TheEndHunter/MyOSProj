#include <System/Processes/SyscallDispatcher.h>

namespace
{
	BOOLEAN IsInitialized = FALSE;

	BOOLEAN IsSupportedAbi(Kernel::System::Processes::SyscallAbi abi)
	{
		using Kernel::System::Processes::SyscallAbi;
		return abi == SyscallAbi::NativeMyOS || abi == SyscallAbi::Linux ||
			abi == SyscallAbi::Windows;
	}
}

namespace Kernel::System::Processes
{
	SyscallStatus SyscallDispatcher::Initialize()
	{
#if defined(KERNEL_ARCH_X64)
		if (IsInitialized)
			return SyscallStatus::AlreadyInitialized;
		IsInitialized = TRUE;
		return SyscallStatus::Success;
#else
		return SyscallStatus::UnsupportedArchitecture;
#endif
	}

	SyscallStatus SyscallDispatcher::InstallAbiHandler(SyscallAbi abi,
		SyscallAbiHandler handler, VOID_PTR handlerContext)
	{
		(void)handlerContext;
		if (!IsInitialized)
			return SyscallStatus::NotInitialized;
		if (!IsSupportedAbi(abi) || handler == nullptr)
			return SyscallStatus::InvalidParameters;
		return SyscallStatus::EntryDisabled;
	}
}
