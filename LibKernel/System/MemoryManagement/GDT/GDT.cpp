#include <System/MemoryManagement/GDT/GDT.h>

#if defined(KERNEL_ARCH_X64)
#include <System/MemoryManagement/GDT/X64/GDTX64.h>
#elif defined(KERNEL_ARCH_X86)
#include <System/MemoryManagement/GDT/X86/GDTX86.h>
#endif

namespace Kernel::System::MemoryManagement::GDT
{
#if defined(KERNEL_ARCH_X64)
	GDTStatus Initialize()
	{
		return Architecture::X64::Initialize();
	}

	GDTStatus Load()
	{
		return Architecture::X64::Load();
	}

	GDTStatus SetKernelStack(UINTN stackTop)
	{
		return Architecture::X64::SetKernelStack(stackTop);
	}

	GDTStatus SetInterruptStack(UINT8 index, UINTN stackTop)
	{
		return Architecture::X64::SetInterruptStack(index, stackTop);
	}

	BOOLEAN IsInitialized()
	{
		return Architecture::X64::IsInitialized();
	}

	BOOLEAN IsLoaded()
	{
		return Architecture::X64::IsLoaded();
	}
#elif defined(KERNEL_ARCH_X86)
	GDTStatus Initialize()
	{
		return Architecture::X86::Initialize();
	}

	GDTStatus Load()
	{
		return Architecture::X86::Load();
	}

	GDTStatus SetKernelStack(UINTN stackTop)
	{
		return Architecture::X86::SetKernelStack(stackTop);
	}

	GDTStatus SetInterruptStack(UINT8 index, UINTN stackTop)
	{
		return Architecture::X86::SetInterruptStack(index, stackTop);
	}

	BOOLEAN IsInitialized()
	{
		return Architecture::X86::IsInitialized();
	}

	BOOLEAN IsLoaded()
	{
		return Architecture::X86::IsLoaded();
	}
#else
	GDTStatus Initialize()
	{
		return GDTStatus::UnsupportedArchitecture;
	}

	GDTStatus Load()
	{
		return GDTStatus::UnsupportedArchitecture;
	}

	GDTStatus SetKernelStack(UINTN)
	{
		return GDTStatus::UnsupportedArchitecture;
	}

	GDTStatus SetInterruptStack(UINT8, UINTN)
	{
		return GDTStatus::UnsupportedArchitecture;
	}

	BOOLEAN IsInitialized()
	{
		return FALSE;
	}

	BOOLEAN IsLoaded()
	{
		return FALSE;
	}
#endif
}
