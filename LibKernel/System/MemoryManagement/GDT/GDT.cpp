#include <System/MemoryManagement/GDT/GDT.h>

#if defined(KERNEL_ARCH_X64)
#include <System/Architecture/CpuManager.h>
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

	GDTStatus InitializeForCpu(UINT32 cpuId)
	{
		return Architecture::X64::InitializeForCpu(cpuId);
	}

	GDTStatus Load()
	{
		return Architecture::X64::Load();
	}

	GDTStatus LoadForCpu(UINT32 cpuId)
	{
		if (Kernel::System::Architecture::CpuManager::IsInitialized())
		{
			UINT32 currentCpuId = 0;
			if (Kernel::System::Architecture::CpuManager::GetCurrentCpuId(&currentCpuId) !=
				Kernel::System::Architecture::CpuManagerStatus::Success || currentCpuId != cpuId)
				return GDTStatus::InvalidParameters;
		}
		else if (cpuId != 0)
			return GDTStatus::NotInitialized;
		return Architecture::X64::LoadForCpu(cpuId);
	}

	GDTStatus SetKernelStack(UINTN stackTop)
	{
		return Architecture::X64::SetKernelStack(stackTop);
	}

	GDTStatus SetKernelStackForCpu(UINT32 cpuId, UINTN stackTop)
	{
		return Architecture::X64::SetKernelStackForCpu(cpuId, stackTop);
	}

	GDTStatus SetInterruptStack(UINT8 index, UINTN stackTop)
	{
		return Architecture::X64::SetInterruptStack(index, stackTop);
	}

	GDTStatus SetInterruptStackForCpu(UINT32 cpuId, UINT8 index, UINTN stackTop)
	{
		return Architecture::X64::SetInterruptStackForCpu(cpuId, index, stackTop);
	}

	BOOLEAN IsInitialized()
	{
		return Architecture::X64::IsInitialized();
	}

	BOOLEAN IsInitializedForCpu(UINT32 cpuId)
	{
		return Architecture::X64::IsInitializedForCpu(cpuId);
	}

	BOOLEAN IsLoaded()
	{
		return Architecture::X64::IsLoaded();
	}

	BOOLEAN IsLoadedForCpu(UINT32 cpuId)
	{
		return Architecture::X64::IsLoadedForCpu(cpuId);
	}

#if defined(_DEBUG)
	BOOLEAN MatchesStackTopsForTesting(const UINTN* stackTops, UINTN stackCount)
	{
		return Architecture::X64::MatchesStackTopsForTesting(stackTops, stackCount);
	}
#endif
#elif defined(KERNEL_ARCH_X86)
	GDTStatus Initialize()
	{
		return Architecture::X86::Initialize();
	}

	GDTStatus InitializeForCpu(UINT32 cpuId)
	{
		return cpuId == 0 ? Architecture::X86::Initialize() : GDTStatus::UnsupportedArchitecture;
	}

	GDTStatus Load()
	{
		return Architecture::X86::Load();
	}

	GDTStatus LoadForCpu(UINT32 cpuId)
	{
		return cpuId == 0 ? Architecture::X86::Load() : GDTStatus::UnsupportedArchitecture;
	}

	GDTStatus SetKernelStack(UINTN stackTop)
	{
		return Architecture::X86::SetKernelStack(stackTop);
	}

	GDTStatus SetKernelStackForCpu(UINT32 cpuId, UINTN stackTop)
	{
		return cpuId == 0 ? Architecture::X86::SetKernelStack(stackTop)
			: GDTStatus::UnsupportedArchitecture;
	}

	GDTStatus SetInterruptStack(UINT8 index, UINTN stackTop)
	{
		return Architecture::X86::SetInterruptStack(index, stackTop);
	}

	GDTStatus SetInterruptStackForCpu(UINT32 cpuId, UINT8 index, UINTN stackTop)
	{
		return cpuId == 0 ? Architecture::X86::SetInterruptStack(index, stackTop)
			: GDTStatus::UnsupportedArchitecture;
	}

	BOOLEAN IsInitialized()
	{
		return Architecture::X86::IsInitialized();
	}

	BOOLEAN IsInitializedForCpu(UINT32 cpuId)
	{
		return cpuId == 0 && Architecture::X86::IsInitialized();
	}

	BOOLEAN IsLoaded()
	{
		return Architecture::X86::IsLoaded();
	}

	BOOLEAN IsLoadedForCpu(UINT32 cpuId)
	{
		return cpuId == 0 && Architecture::X86::IsLoaded();
	}
#else
	GDTStatus Initialize()
	{
		return GDTStatus::UnsupportedArchitecture;
	}

	GDTStatus InitializeForCpu(UINT32)
	{
		return GDTStatus::UnsupportedArchitecture;
	}

	GDTStatus Load()
	{
		return GDTStatus::UnsupportedArchitecture;
	}

	GDTStatus LoadForCpu(UINT32)
	{
		return GDTStatus::UnsupportedArchitecture;
	}

	GDTStatus SetKernelStack(UINTN)
	{
		return GDTStatus::UnsupportedArchitecture;
	}

	GDTStatus SetKernelStackForCpu(UINT32, UINTN)
	{
		return GDTStatus::UnsupportedArchitecture;
	}

	GDTStatus SetInterruptStack(UINT8, UINTN)
	{
		return GDTStatus::UnsupportedArchitecture;
	}

	GDTStatus SetInterruptStackForCpu(UINT32, UINT8, UINTN)
	{
		return GDTStatus::UnsupportedArchitecture;
	}

	BOOLEAN IsInitialized()
	{
		return FALSE;
	}

	BOOLEAN IsInitializedForCpu(UINT32)
	{
		return FALSE;
	}

	BOOLEAN IsLoaded()
	{
		return FALSE;
	}

	BOOLEAN IsLoadedForCpu(UINT32)
	{
		return FALSE;
	}
#endif
}
