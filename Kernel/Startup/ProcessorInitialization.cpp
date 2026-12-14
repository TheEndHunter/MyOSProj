#include "ProcessorInitialization.h"

#if defined(KERNEL_ARCH_X64)
namespace Kernel::Startup
{
	Kernel::System::Architecture::CpuArchitectureStatus InitializeX64BootstrapCpuLocal()
	{
		return Kernel::System::Architecture::CpuArchitecture::InitializeBootstrapCpuLocal();
	}

	Kernel::System::MemoryManagement::GDT::GDTStatus InitializeX64BootstrapDescriptors(
		const X64BootstrapDescriptorStackTops& stackTops)
	{
		using Kernel::System::MemoryManagement::GDT::GDTStatus;

		GDTStatus status = Kernel::System::MemoryManagement::GDT::Initialize();
		if (status != GDTStatus::Success)
			return status;

		status = Kernel::System::MemoryManagement::GDT::SetKernelStack(stackTops.KernelStackTop);
		if (status != GDTStatus::Success)
			return status;

		status = Kernel::System::MemoryManagement::GDT::SetInterruptStack(1, stackTops.DoubleFaultStackTop);
		if (status != GDTStatus::Success)
			return status;

		status = Kernel::System::MemoryManagement::GDT::SetInterruptStack(2, stackTops.NmiStackTop);
		if (status != GDTStatus::Success)
			return status;

		status = Kernel::System::MemoryManagement::GDT::SetInterruptStack(3, stackTops.MachineCheckStackTop);
		if (status != GDTStatus::Success)
			return status;

		status = Kernel::System::MemoryManagement::GDT::SetInterruptStack(4, stackTops.PageFaultStackTop);
		if (status != GDTStatus::Success)
			return status;

		return Kernel::System::MemoryManagement::GDT::Load();
	}

	X64ProcessorInventoryResult InitializeX64ProcessorInventoryAndDescriptors(
		const Kernel::System::Boot::BootInformation* bootInformation)
	{
		X64ProcessorInventoryResult result{};
		result.Status = Kernel::System::Architecture::CpuManager::Initialize(bootInformation);
		result.PerCpuGdtStatesReady = result.Status ==
			Kernel::System::Architecture::CpuManagerStatus::Success &&
			Kernel::System::MemoryManagement::GDT::IsInitializedForCpu(0) &&
			Kernel::System::MemoryManagement::GDT::IsLoadedForCpu(0);

		Kernel::System::Architecture::CpuTopologySummary descriptorTopology{};
		if (result.PerCpuGdtStatesReady &&
			Kernel::System::Architecture::CpuManager::GetTopologySummary(&descriptorTopology) !=
			Kernel::System::Architecture::CpuManagerStatus::Success)
			result.PerCpuGdtStatesReady = FALSE;

		for (UINT32 cpuId = 1; result.PerCpuGdtStatesReady && cpuId < descriptorTopology.ProcessorCount; ++cpuId)
		{
			Kernel::System::Architecture::CpuInformation cpuInformation{};
			if (Kernel::System::Architecture::CpuManager::GetCpuInformation(cpuId, &cpuInformation) !=
				Kernel::System::Architecture::CpuManagerStatus::Success)
			{
				result.PerCpuGdtStatesReady = FALSE;
				break;
			}

			if ((cpuInformation.FirmwareFlags & 1U) != 0)
				result.PerCpuGdtStatesReady = Kernel::System::MemoryManagement::GDT::InitializeForCpu(cpuId) ==
				Kernel::System::MemoryManagement::GDT::GDTStatus::Success;
			else if (Kernel::System::MemoryManagement::GDT::IsInitializedForCpu(cpuId))
				result.PerCpuGdtStatesReady = FALSE;
		}

		return result;
	}
}
#endif
