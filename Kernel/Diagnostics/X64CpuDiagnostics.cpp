#include "X64CpuDiagnostics.h"

#if defined(KERNEL_ARCH_X64) && defined(_DEBUG)
#include <KTest/KTest.h>
#include <System/MemoryManagement/GDT/GDT.h>
#include <System/Synchronization/Preemption.h>

namespace Kernel::System::Diagnostics
{
	namespace
	{
		void WriteDiagnosticText(Console& console, const CHAR8* text)
		{
			UINTN length = 0;
			while (text[length] != '\0')
				++length;
			console.Write(text, length);
		}

		void WriteDiagnosticHex64(Console& console, UINT64 value)
		{
			static constexpr CHAR8 digits[] = u8"0123456789ABCDEF";
			WriteDiagnosticText(console, u8"0x");
			for (INT32 shift = 60; shift >= 0; shift -= 4)
				console.Write(&digits[(value >> shift) & 0xF], 1);
		}
	}

	BOOLEAN RunX64CpuDiagnostics(Console& console, const Boot::BootInformation* bootInformation,
		Architecture::CpuManagerStatus cpuManagerStatus, BOOLEAN perCpuGdtStatesReady)
	{
		using Architecture::CpuInformation;
		using Architecture::CpuManager;
		using Architecture::CpuManagerStatus;
		using Architecture::CpuTopologySummary;
		using Architecture::ProcessorControlBlock;
		using Architecture::ProcessorLifecycleState;

		CpuTopologySummary cpuSummary{};
		CpuInformation bootstrapCpu{};
		ProcessorControlBlock* currentProcessor = nullptr;
		UINT32 currentCpuId = ~static_cast<UINT32>(0);
		const BOOLEAN summaryReadable = CpuManager::GetTopologySummary(&cpuSummary) ==
			CpuManagerStatus::Success;
		const BOOLEAN bootstrapReadable = CpuManager::GetCpuInformation(0, &bootstrapCpu) ==
			CpuManagerStatus::Success;
		const BOOLEAN currentCpuReadable = CpuManager::GetCurrentCpuId(&currentCpuId) ==
			CpuManagerStatus::Success;
		const BOOLEAN currentProcessorReadable = CpuManager::GetCurrentProcessorControlBlock(&currentProcessor) ==
			CpuManagerStatus::Success;
		WriteDiagnosticText(console, u8"[KTEST] CPU inventory total=");
		WriteDiagnosticHex64(console, cpuSummary.ProcessorCount);
		WriteDiagnosticText(console, u8" enabled=");
		WriteDiagnosticHex64(console, cpuSummary.EnabledProcessorCount);
		WriteDiagnosticText(console, u8" online=");
		WriteDiagnosticHex64(console, cpuSummary.OnlineProcessorCount);
		WriteDiagnosticText(console, u8"\r\n");
		const BOOLEAN bootstrapIdentityPassed = cpuManagerStatus == CpuManagerStatus::Success &&
			summaryReadable && bootstrapReadable && currentCpuReadable &&
			cpuSummary.ProcessorCount != 0 && cpuSummary.ProcessorCount <= CpuManager::MaximumCpuCount &&
			cpuSummary.EnabledProcessorCount != 0 &&
			cpuSummary.EnabledProcessorCount <= cpuSummary.ProcessorCount &&
			cpuSummary.OnlineProcessorCount == 1 && cpuSummary.BootstrapCpuId == 0 &&
			bootstrapCpu.CpuId == 0 && bootstrapCpu.IsBootstrapProcessor &&
			bootstrapCpu.State == ProcessorLifecycleState::Online && currentCpuId == 0;
		KTest::WriteResult(console, u8"ACPI MADT inventory and BSP identity",
			bootstrapIdentityPassed ? u8"PASS" : u8"FAIL");
		const BOOLEAN bootstrapLocalStatePassed = currentProcessorReadable && currentProcessor != nullptr &&
			currentProcessor->Information.CpuId == 0 &&
			currentProcessor->Local.Self == static_cast<UINT64>(
				reinterpret_cast<UINTN>(&currentProcessor->Local)) &&
			&Synchronization::Preemption::CurrentCpuState() == &currentProcessor->Local.State;
		KTest::WriteResult(console, u8"BSP GS anchor selects its private preemption state",
			bootstrapLocalStatePassed ? u8"PASS" : u8"FAIL");
		BOOLEAN perCpuGdtStatePassed = perCpuGdtStatesReady &&
			MemoryManagement::GDT::IsLoadedForCpu(0) &&
			MemoryManagement::GDT::InitializeForCpu(
				static_cast<UINT32>(MyOS::Common::MaximumProcessorCount)) ==
			MemoryManagement::GDT::GDTStatus::InvalidParameters;
		for (UINT32 cpuId = 1; perCpuGdtStatePassed && cpuId < cpuSummary.ProcessorCount; ++cpuId)
		{
			CpuInformation information{};
			if (CpuManager::GetCpuInformation(cpuId, &information) != CpuManagerStatus::Success)
			{
				perCpuGdtStatePassed = FALSE;
				break;
			}
			const BOOLEAN enabled = (information.FirmwareFlags & 1U) != 0;
			if (MemoryManagement::GDT::IsInitializedForCpu(cpuId) != enabled ||
				MemoryManagement::GDT::IsLoadedForCpu(cpuId) ||
				(enabled && MemoryManagement::GDT::LoadForCpu(cpuId) !=
					MemoryManagement::GDT::GDTStatus::InvalidParameters))
				perCpuGdtStatePassed = FALSE;
		}
		KTest::WriteResult(console, u8"per-CPU GDT/TSS state remains isolated from BSP load",
			perCpuGdtStatePassed ? u8"PASS" : u8"FAIL");

		BOOLEAN cpuRecordsPassed = bootstrapIdentityPassed;
		UINT32 observedEnabledCount = 0;
		UINT32 observedOnlineCount = 0;
		for (UINT32 cpuId = 0; cpuRecordsPassed && cpuId < cpuSummary.ProcessorCount; ++cpuId)
		{
			CpuInformation information{};
			if (CpuManager::GetCpuInformation(cpuId, &information) != CpuManagerStatus::Success ||
				information.CpuId != cpuId || information.IsBootstrapProcessor != (cpuId == 0))
			{
				cpuRecordsPassed = FALSE;
				break;
			}
			const BOOLEAN enabled = (information.FirmwareFlags & 1U) != 0;
			const ProcessorLifecycleState expectedState = cpuId == 0
				? ProcessorLifecycleState::Online
				: enabled ? ProcessorLifecycleState::Discovered : ProcessorLifecycleState::Offline;
			if (information.State != expectedState)
				cpuRecordsPassed = FALSE;
			if (enabled)
				++observedEnabledCount;
			if (information.State == ProcessorLifecycleState::Online)
				++observedOnlineCount;
			for (UINT32 previousId = 0; cpuRecordsPassed && previousId < cpuId; ++previousId)
			{
				CpuInformation previous{};
				if (CpuManager::GetCpuInformation(previousId, &previous) != CpuManagerStatus::Success ||
					previous.HardwareId == information.HardwareId ||
					previous.FirmwareProcessorId == information.FirmwareProcessorId)
					cpuRecordsPassed = FALSE;
			}
		}
		cpuRecordsPassed = cpuRecordsPassed && observedEnabledCount == cpuSummary.EnabledProcessorCount &&
			observedOnlineCount == cpuSummary.OnlineProcessorCount;
		KTest::WriteResult(console, u8"CPU inventory IDs, uniqueness and lifecycle states",
			cpuRecordsPassed ? u8"PASS" : u8"FAIL");

		CpuInformation missingCpu{};
		missingCpu.CpuId = 0xFFFFFFFFU;
		const BOOLEAN invalidQueriesRejected =
			CpuManager::GetTopologySummary(nullptr) == CpuManagerStatus::InvalidParameters &&
			CpuManager::GetCpuInformation(0, nullptr) == CpuManagerStatus::InvalidParameters &&
			CpuManager::GetCurrentCpuId(nullptr) == CpuManagerStatus::InvalidParameters &&
			CpuManager::GetCurrentProcessorControlBlock(nullptr) == CpuManagerStatus::InvalidParameters &&
			CpuManager::GetCpuInformation(cpuSummary.ProcessorCount, &missingCpu) ==
			CpuManagerStatus::CpuNotFound && missingCpu.CpuId == 0 &&
			CpuManager::Initialize(bootInformation) == CpuManagerStatus::AlreadyInitialized;
		KTest::WriteResult(console, u8"CPU manager rejects invalid queries and repeat initialization",
			invalidQueriesRejected ? u8"PASS" : u8"FAIL");

		return bootstrapIdentityPassed && bootstrapLocalStatePassed && perCpuGdtStatePassed &&
			cpuRecordsPassed && invalidQueriesRejected;
	}
}
#endif