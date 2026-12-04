#include <System\Architecture\CpuArchitecture.h>

#if defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
extern "C" VOID CDECL CpuWaitForInterrupt();
extern "C" [[noreturn]] VOID CDECL CpuHaltForever();
#endif

namespace Kernel::System::Architecture
{
	CpuArchitectureStatus CpuArchitecture::WaitForInterrupt()
	{
#if defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
		CpuWaitForInterrupt();
		return CpuArchitectureStatus::Success;
#else
		return CpuArchitectureStatus::UnsupportedArchitecture;
#endif
	}

	CpuArchitectureStatus CpuArchitecture::Halt()
	{
#if defined(KERNEL_ARCH_X86) || defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64)
		CpuHaltForever();
#else
		return CpuArchitectureStatus::UnsupportedArchitecture;
#endif
	}
}
