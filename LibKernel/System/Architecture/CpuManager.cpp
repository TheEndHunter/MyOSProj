#include <System/Architecture/CpuManager.h>
#include <System/Architecture/CpuArchitecture.h>
#include <System/Interrupts/InterruptArchitecture.h>
#include <LibCommon/BootProtocol/BootInformation.h>

namespace
{
	using Kernel::System::Architecture::CpuInformation;
	using Kernel::System::Architecture::CpuManagerStatus;
	using Kernel::System::Architecture::ProcessorControlBlock;
	using Kernel::System::Architecture::CpuTopologySummary;
	using Kernel::System::Architecture::ProcessorLifecycleState;
	using Kernel::System::Boot::BootInformation;

	constexpr UINT64 PageSize = 4096;
	constexpr UINTN AcpiHeaderSize = 36;
	constexpr UINTN MadtHeaderSize = 44;
	constexpr UINTN MaximumAcpiTableSize = 16 * 1024 * 1024;
	constexpr UINTN MaximumRsdpSize = 4096;
	constexpr UINT64 MaximumBootMemoryRegions = 65536;
	constexpr UINT32 ProcessorEnabled = 1u;
	constexpr UINT32 ProcessorOnlineCapable = 2u;

	ProcessorControlBlock Processors[Kernel::System::Architecture::CpuManager::MaximumCpuCount]{};
	CpuTopologySummary Topology{};
	UINT32 ProcessorCount = 0;
	BOOLEAN Initialized = FALSE;

	UINT32 ReadLittleEndian32(const UINT8* bytes)
	{
		return static_cast<UINT32>(bytes[0]) |
			(static_cast<UINT32>(bytes[1]) << 8) |
			(static_cast<UINT32>(bytes[2]) << 16) |
			(static_cast<UINT32>(bytes[3]) << 24);
	}

	UINT64 ReadLittleEndian64(const UINT8* bytes)
	{
		return static_cast<UINT64>(ReadLittleEndian32(bytes)) |
			(static_cast<UINT64>(ReadLittleEndian32(bytes + 4)) << 32);
	}

	BOOLEAN HasSignature(const UINT8* bytes, const CHAR8* signature, UINTN length)
	{
		for (UINTN index = 0; index < length; ++index)
			if (bytes[index] != static_cast<UINT8>(signature[index]))
				return FALSE;
		return TRUE;
	}

	BOOLEAN HasChecksum(const UINT8* bytes, UINTN length)
	{
		UINT8 checksum = 0;
		for (UINTN index = 0; index < length; ++index)
			checksum = static_cast<UINT8>(checksum + bytes[index]);
		return checksum == 0;
	}

	BOOLEAN IsAcpiRange(const BootInformation& bootInformation, UINT64 address, UINT64 size)
	{
		const UINT64 maximumAddress = static_cast<UINT64>(static_cast<UINTN>(-1));
		if (address == 0 || size == 0 || address > maximumAddress || size > maximumAddress - address ||
			bootInformation.MemoryRegionCount > MaximumBootMemoryRegions ||
			bootInformation.MemoryMapAddress > maximumAddress)
			return FALSE;

		const auto* regions = reinterpret_cast<const Kernel::System::Boot::MemoryRegion*>(
			static_cast<UINTN>(bootInformation.MemoryMapAddress));
		for (UINT64 index = 0; index < bootInformation.MemoryRegionCount; ++index)
		{
			const auto& region = regions[index];
			if (region.Type != Kernel::System::Boot::MemoryRegionType::AcpiTables &&
				region.Type != Kernel::System::Boot::MemoryRegionType::AcpiNonVolatile)
				continue;
			if (region.PageCount > maximumAddress / PageSize)
				continue;

			const UINT64 regionSize = region.PageCount * PageSize;
			if (region.BaseAddress > maximumAddress - regionSize || address < region.BaseAddress)
				continue;
			const UINT64 offset = address - region.BaseAddress;
			if (offset <= regionSize && size <= regionSize - offset)
				return TRUE;
		}
		return FALSE;
	}

	enum class MadtSearchResult : UINT8
	{
		Found,
		NotFound,
		Invalid
	};

	MadtSearchResult FindMadtInRoot(const BootInformation& bootInformation, UINT64 rootAddress,
		BOOLEAN isXsdt, UINT64* madtAddress)
	{
		if (!IsAcpiRange(bootInformation, rootAddress, AcpiHeaderSize))
			return MadtSearchResult::Invalid;

		const auto* root = reinterpret_cast<const UINT8*>(static_cast<UINTN>(rootAddress));
		const UINT32 rootLength = ReadLittleEndian32(root + 4);
		const UINTN pointerSize = isXsdt ? 8 : 4;
		if (!HasSignature(root, isXsdt ? u8"XSDT" : u8"RSDT", 4) ||
			rootLength < AcpiHeaderSize || rootLength > MaximumAcpiTableSize ||
			(rootLength - AcpiHeaderSize) % pointerSize != 0 ||
			!IsAcpiRange(bootInformation, rootAddress, rootLength) || !HasChecksum(root, rootLength))
			return MadtSearchResult::Invalid;

		for (UINTN offset = AcpiHeaderSize; offset < rootLength; offset += pointerSize)
		{
			const UINT64 tableAddress = isXsdt
				? ReadLittleEndian64(root + offset)
				: ReadLittleEndian32(root + offset);
			if (!IsAcpiRange(bootInformation, tableAddress, 4))
				return MadtSearchResult::Invalid;

			const auto* table = reinterpret_cast<const UINT8*>(static_cast<UINTN>(tableAddress));
			if (!HasSignature(table, u8"APIC", 4))
				continue;

			const UINT32 tableLength = ReadLittleEndian32(table + 4);
			if (tableLength < MadtHeaderSize || tableLength > MaximumAcpiTableSize ||
				!IsAcpiRange(bootInformation, tableAddress, tableLength) || !HasChecksum(table, tableLength))
				return MadtSearchResult::Invalid;
			*madtAddress = tableAddress;
			return MadtSearchResult::Found;
		}
		return MadtSearchResult::NotFound;
	}

	CpuManagerStatus FindMadt(const BootInformation& bootInformation, UINT64* madtAddress)
	{
		if (madtAddress == nullptr || !IsAcpiRange(bootInformation,
			bootInformation.AcpiRootPointer, 20))
			return CpuManagerStatus::AcpiUnavailable;

		const auto* rsdp = reinterpret_cast<const UINT8*>(
			static_cast<UINTN>(bootInformation.AcpiRootPointer));
		if (!HasSignature(rsdp, u8"RSD PTR ", 8) || !HasChecksum(rsdp, 20))
			return CpuManagerStatus::InvalidAcpiTable;

		if (rsdp[15] >= 2)
		{
			if (!IsAcpiRange(bootInformation, bootInformation.AcpiRootPointer, 24))
				return CpuManagerStatus::InvalidAcpiTable;
			const UINT32 rsdpLength = ReadLittleEndian32(rsdp + 20);
			if (rsdpLength < 36 || rsdpLength > MaximumRsdpSize ||
				!IsAcpiRange(bootInformation, bootInformation.AcpiRootPointer, rsdpLength) ||
				!HasChecksum(rsdp, rsdpLength))
				return CpuManagerStatus::InvalidAcpiTable;

			const UINT64 xsdtAddress = ReadLittleEndian64(rsdp + 24);
			if (xsdtAddress != 0)
			{
				const MadtSearchResult result = FindMadtInRoot(
					bootInformation, xsdtAddress, TRUE, madtAddress);
				if (result == MadtSearchResult::Found)
					return CpuManagerStatus::Success;
				if (result == MadtSearchResult::Invalid)
					return CpuManagerStatus::InvalidAcpiTable;
			}
		}

		const UINT64 rsdtAddress = ReadLittleEndian32(rsdp + 16);
		const MadtSearchResult result = FindMadtInRoot(
			bootInformation, rsdtAddress, FALSE, madtAddress);
		return result == MadtSearchResult::Found ? CpuManagerStatus::Success
			: result == MadtSearchResult::Invalid ? CpuManagerStatus::InvalidAcpiTable
			: CpuManagerStatus::NoProcessorEntries;
	}

	CpuManagerStatus AppendProcessor(UINT32 hardwareId, UINT32 firmwareProcessorId,
		UINT32 flags, BOOLEAN usesX2Apic)
	{
		if ((flags & ~(ProcessorEnabled | ProcessorOnlineCapable)) != 0)
			return CpuManagerStatus::InvalidAcpiTable;
		for (UINT32 index = 0; index < ProcessorCount; ++index)
			if (Processors[index].Information.HardwareId == hardwareId ||
				Processors[index].Information.FirmwareProcessorId == firmwareProcessorId)
				return CpuManagerStatus::DuplicateProcessor;
		if (ProcessorCount == Kernel::System::Architecture::CpuManager::MaximumCpuCount)
			return CpuManagerStatus::CapacityExceeded;

		CpuInformation& processor = Processors[ProcessorCount++].Information;
		processor.HardwareId = hardwareId;
		processor.FirmwareProcessorId = firmwareProcessorId;
		processor.FirmwareFlags = flags;
		processor.UsesX2Apic = usesX2Apic;
		processor.State = (flags & ProcessorEnabled) != 0
			? ProcessorLifecycleState::Discovered : ProcessorLifecycleState::Offline;
		return CpuManagerStatus::Success;
	}

	CpuManagerStatus ParseMadt(UINT64 madtAddress, UINT32 bootstrapApicId)
	{
		const auto* madt = reinterpret_cast<const UINT8*>(static_cast<UINTN>(madtAddress));
		const UINT32 madtLength = ReadLittleEndian32(madt + 4);
		for (UINTN offset = MadtHeaderSize; offset < madtLength;)
		{
			const UINTN remaining = madtLength - offset;
			if (remaining < 2)
				return CpuManagerStatus::InvalidAcpiTable;
			const UINT8 type = madt[offset];
			const UINT8 length = madt[offset + 1];
			if (length < 2 || length > remaining)
				return CpuManagerStatus::InvalidAcpiTable;

			CpuManagerStatus appendStatus = CpuManagerStatus::Success;
			if (type == 0)
			{
				if (length < 8)
					return CpuManagerStatus::InvalidAcpiTable;
				appendStatus = AppendProcessor(madt[offset + 3], madt[offset + 2],
					ReadLittleEndian32(madt + offset + 4), FALSE);
			}
			else if (type == 9)
			{
				if (length < 16 || madt[offset + 2] != 0 || madt[offset + 3] != 0)
					return CpuManagerStatus::InvalidAcpiTable;
				appendStatus = AppendProcessor(ReadLittleEndian32(madt + offset + 4),
					ReadLittleEndian32(madt + offset + 12),
					ReadLittleEndian32(madt + offset + 8), TRUE);
			}
			if (appendStatus != CpuManagerStatus::Success)
				return appendStatus;
			offset += length;
		}

		if (ProcessorCount == 0)
			return CpuManagerStatus::NoProcessorEntries;

		UINT32 bootstrapIndex = ProcessorCount;
		for (UINT32 index = 0; index < ProcessorCount; ++index)
			if (Processors[index].Information.HardwareId == bootstrapApicId)
			{
				bootstrapIndex = index;
				break;
			}
		if (bootstrapIndex == ProcessorCount ||
			(Processors[bootstrapIndex].Information.FirmwareFlags & ProcessorEnabled) == 0)
			return CpuManagerStatus::BootstrapCpuMissing;

		if (bootstrapIndex != 0)
		{
			const CpuInformation temporary = Processors[0].Information;
			Processors[0].Information = Processors[bootstrapIndex].Information;
			Processors[bootstrapIndex].Information = temporary;
		}

		Topology = {};
		Topology.ProcessorCount = ProcessorCount;
		Topology.BootstrapCpuId = 0;
		for (UINT32 index = 0; index < ProcessorCount; ++index)
		{
			CpuInformation& processor = Processors[index].Information;
			processor.CpuId = index;
			processor.IsBootstrapProcessor = index == 0;
			if ((processor.FirmwareFlags & ProcessorEnabled) != 0)
				++Topology.EnabledProcessorCount;
			if (index == 0)
			{
				processor.State = ProcessorLifecycleState::Online;
				++Topology.OnlineProcessorCount;
			}
		}
		return CpuManagerStatus::Success;
	}

	CpuManagerStatus InitializeProcessorControlBlocks()
	{
		Kernel::System::Architecture::CpuInterruptState savedInterruptState{};
		if (Kernel::System::Architecture::CpuArchitecture::SaveAndDisableInterrupts(&savedInterruptState) !=
			Kernel::System::Architecture::CpuArchitectureStatus::Success)
			return CpuManagerStatus::CpuLocalInitializationFailed;

		auto& source = Kernel::System::Synchronization::Preemption::CurrentCpuState();
		for (UINT32 index = 0; index < ProcessorCount; ++index)
			Processors[index].Local.Self = static_cast<UINT64>(
				reinterpret_cast<UINTN>(&Processors[index].Local));

		auto& bootstrapState = Processors[0].Local.State;
		bootstrapState.DisableDepth = static_cast<long>(
			Kernel::System::Synchronization::Preemption::Load(&source.DisableDepth));
		bootstrapState.InterruptNesting = static_cast<long>(
			Kernel::System::Synchronization::Preemption::Load(&source.InterruptNesting));
		bootstrapState.ReschedulePending = static_cast<long>(
			Kernel::System::Synchronization::Preemption::Load(&source.ReschedulePending));
		bootstrapState.AccountingValid = static_cast<long>(
			Kernel::System::Synchronization::Preemption::Load(&source.AccountingValid));

		const auto setAnchorStatus = Kernel::System::Architecture::CpuArchitecture::SetKernelCpuLocalAnchor(
			&Processors[0].Local);
		if (setAnchorStatus != Kernel::System::Architecture::CpuArchitectureStatus::Success ||
			Kernel::System::Synchronization::Preemption::CurrentCpuLocalAnchor() != &Processors[0].Local)
		{
			Kernel::System::Architecture::CpuArchitecture::SetKernelCpuLocalAnchor(
				&Kernel::System::Synchronization::Preemption::BootstrapCpuLocalAnchor);
			Kernel::System::Architecture::CpuArchitecture::RestoreInterrupts(savedInterruptState);
			return CpuManagerStatus::CpuLocalInitializationFailed;
		}
		if (Kernel::System::Architecture::CpuArchitecture::RestoreInterrupts(savedInterruptState) !=
			Kernel::System::Architecture::CpuArchitectureStatus::Success)
		{
			Kernel::System::Architecture::CpuArchitecture::SetKernelCpuLocalAnchor(
				&Kernel::System::Synchronization::Preemption::BootstrapCpuLocalAnchor);
			return CpuManagerStatus::CpuLocalInitializationFailed;
		}
		return CpuManagerStatus::Success;
	}

	void ClearState()
	{
		for (UINT32 index = 0; index < ProcessorCount; ++index)
			Processors[index] = {};
		ProcessorCount = 0;
		Topology = {};
	}
}

namespace Kernel::System::Architecture
{
	CpuManagerStatus CpuManager::Initialize(const Kernel::System::Boot::BootInformation* bootInformation)
	{
		if (Initialized)
			return CpuManagerStatus::AlreadyInitialized;
#if !defined(KERNEL_ARCH_X64)
		(void)bootInformation;
		return CpuManagerStatus::UnsupportedArchitecture;
#else
		if (!MyOS::BootProtocol::IsValidHeader(
			reinterpret_cast<const MyOS::BootProtocol::BootInformation*>(bootInformation)))
			return CpuManagerStatus::InvalidBootInformation;
		if (bootInformation->AcpiRootPointer == 0)
			return CpuManagerStatus::AcpiUnavailable;

		UINT32 bootstrapApicId = 0;
		if (Kernel::System::Interrupts::InterruptArchitecture::GetCurrentLocalApicId(&bootstrapApicId) !=
			Kernel::System::Interrupts::InterruptArchitectureStatus::Success)
			return CpuManagerStatus::UnsupportedArchitecture;

		UINT64 madtAddress = 0;
		const CpuManagerStatus madtStatus = FindMadt(*bootInformation, &madtAddress);
		if (madtStatus != CpuManagerStatus::Success)
			return madtStatus;

		const CpuManagerStatus parseStatus = ParseMadt(madtAddress, bootstrapApicId);
		if (parseStatus != CpuManagerStatus::Success)
		{
			ClearState();
			return parseStatus;
		}
		const CpuManagerStatus localStateStatus = InitializeProcessorControlBlocks();
		if (localStateStatus != CpuManagerStatus::Success)
		{
			ClearState();
			return localStateStatus;
		}
		Initialized = TRUE;
		return CpuManagerStatus::Success;
#endif
	}

	CpuManagerStatus CpuManager::GetTopologySummary(CpuTopologySummary* summary)
	{
		if (summary == nullptr)
			return CpuManagerStatus::InvalidParameters;
		*summary = {};
		if (!Initialized)
			return CpuManagerStatus::NotInitialized;
		*summary = Topology;
		return CpuManagerStatus::Success;
	}

	CpuManagerStatus CpuManager::GetCpuInformation(UINT32 cpuId, CpuInformation* information)
	{
		if (information == nullptr)
			return CpuManagerStatus::InvalidParameters;
		*information = {};
		if (!Initialized)
			return CpuManagerStatus::NotInitialized;
		if (cpuId >= ProcessorCount)
			return CpuManagerStatus::CpuNotFound;
		*information = Processors[cpuId].Information;
		return CpuManagerStatus::Success;
	}

	CpuManagerStatus CpuManager::GetCurrentCpuId(UINT32* cpuId)
	{
		if (cpuId == nullptr)
			return CpuManagerStatus::InvalidParameters;
		*cpuId = 0;
		ProcessorControlBlock* processor = nullptr;
		const CpuManagerStatus status = GetCurrentProcessorControlBlock(&processor);
		if (status == CpuManagerStatus::Success)
			*cpuId = processor->Information.CpuId;
		return status;
	}

	CpuManagerStatus CpuManager::GetCurrentProcessorControlBlock(ProcessorControlBlock** processor)
	{
		if (processor == nullptr)
			return CpuManagerStatus::InvalidParameters;
		*processor = nullptr;
		if (!Initialized)
			return CpuManagerStatus::NotInitialized;

		const auto* localAnchor = Kernel::System::Synchronization::Preemption::CurrentCpuLocalAnchor();
		for (UINT32 index = 0; index < ProcessorCount; ++index)
			if (localAnchor == &Processors[index].Local)
			{
				*processor = &Processors[index];
				return CpuManagerStatus::Success;
			}
		return CpuManagerStatus::CpuNotFound;
	}

	BOOLEAN CpuManager::IsInitialized()
	{
		return Initialized;
	}
}
