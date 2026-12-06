#pragma once

#include <LibCommon/ProcessorLimits.h>
#include <System/Boot/BootInformation.h>
#include <System/Synchronization/Preemption.h>
#include <TypeDefs.h>

namespace Kernel::System::Architecture
{
	enum class ProcessorLifecycleState : UINT8
	{
		Discovered,
		Offline,
		Starting,
		Initialising,
		Online,
		Idle,
		Stopping,
		Failed
	};

	enum class CpuManagerStatus : UINT8
	{
		Success,
		AlreadyInitialized,
		NotInitialized,
		UnsupportedArchitecture,
		InvalidParameters,
		InvalidBootInformation,
		AcpiUnavailable,
		InvalidAcpiTable,
		NoProcessorEntries,
		BootstrapCpuMissing,
		DuplicateProcessor,
		CapacityExceeded,
		CpuNotFound,
		CpuLocalInitializationFailed
	};

	struct CpuInformation
	{
		UINT32 CpuId = 0;
		UINT32 HardwareId = 0;
		UINT32 FirmwareProcessorId = 0;
		UINT32 FirmwareFlags = 0;
		ProcessorLifecycleState State = ProcessorLifecycleState::Offline;
		BOOLEAN UsesX2Apic = FALSE;
		BOOLEAN IsBootstrapProcessor = FALSE;
	};

	struct ProcessorControlBlock
	{
		Kernel::System::Synchronization::Preemption::CpuLocalAnchor Local{};
		CpuInformation Information{};
		VOID_PTR CurrentThread = nullptr;
		VOID_PTR CurrentProcess = nullptr;
		VOID_PTR CurrentAddressSpace = nullptr;
		VOID_PTR IdleThread = nullptr;
		VOID_PTR SchedulerContext = nullptr;
		VOID_PTR AsyncInterruptContext = nullptr;
	};

	static_assert(__builtin_offsetof(ProcessorControlBlock, Local) == 0);

	struct CpuTopologySummary
	{
		UINT32 ProcessorCount = 0;
		UINT32 EnabledProcessorCount = 0;
		UINT32 OnlineProcessorCount = 0;
		UINT32 BootstrapCpuId = 0;
	};

	class CpuManager
	{
	public:
		static constexpr UINTN MaximumCpuCount =
			static_cast<UINTN>(MyOS::Common::MaximumProcessorCount);

		// Discovers x64 processor identities from validated ACPI MADT records. It does not start APs.
		static CpuManagerStatus Initialize(const Kernel::System::Boot::BootInformation* bootInformation);
		static CpuManagerStatus GetTopologySummary(CpuTopologySummary* summary);
		static CpuManagerStatus GetCpuInformation(UINT32 cpuId, CpuInformation* information);
		static CpuManagerStatus GetCurrentCpuId(UINT32* cpuId);
		static CpuManagerStatus GetCurrentProcessorControlBlock(ProcessorControlBlock** processor);
		static BOOLEAN IsInitialized();
	};
}
