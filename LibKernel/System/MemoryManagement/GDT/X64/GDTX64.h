#pragma once
#include <LibCommon/ProcessorLimits.h>
#include <TypeDefs.h>
#include <System/MemoryManagement/GDT/GDT.h>

#if defined(KERNEL_ARCH_X64)
namespace Kernel::System::MemoryManagement::GDT::Architecture::X64
{
	GDTStatus Initialize();
	GDTStatus InitializeForCpu(UINT32 cpuId);
	GDTStatus Load();
	GDTStatus LoadForCpu(UINT32 cpuId);
	GDTStatus SetKernelStack(UINTN stackTop);
	GDTStatus SetKernelStackForCpu(UINT32 cpuId, UINTN stackTop);
	GDTStatus SetInterruptStack(UINT8 index, UINTN stackTop);
	GDTStatus SetInterruptStackForCpu(UINT32 cpuId, UINT8 index, UINTN stackTop);
#if defined(_DEBUG)
	BOOLEAN MatchesStackTopsForTesting(const UINTN* stackTops, UINTN stackCount);
#endif
	BOOLEAN IsInitialized();
	BOOLEAN IsInitializedForCpu(UINT32 cpuId);
	BOOLEAN IsLoaded();
	BOOLEAN IsLoadedForCpu(UINT32 cpuId);
}

#pragma pack(push, 1)
struct GdtDescriptorTablePointer
{
	UINT16 Limit;
	UINT64 Base;
};

struct TaskStateSegment
{
	UINT32 Reserved0;
	UINT64 Rsp0;
	UINT64 Rsp1;
	UINT64 Rsp2;
	UINT64 Reserved1;
	UINT64 Ist1;
	UINT64 Ist2;
	UINT64 Ist3;
	UINT64 Ist4;
	UINT64 Ist5;
	UINT64 Ist6;
	UINT64 Ist7;
	UINT64 Reserved2;
	UINT16 Reserved3;
	UINT16 IoMapBase;
};
#pragma pack(pop)

static_assert(sizeof(GdtDescriptorTablePointer) == 10);
static_assert(sizeof(TaskStateSegment) == 104);

namespace
{
	constexpr UINTN MaximumCpuCount = static_cast<UINTN>(MyOS::Common::MaximumProcessorCount);

	struct CpuGdtState
	{
		alignas(16) UINT64 Gdt[7]{};
		TaskStateSegment TaskState{};
		BOOLEAN Initialized = FALSE;
		BOOLEAN Loaded = FALSE;
	};

	CpuGdtState CpuStates[MaximumCpuCount]{};

	extern "C" void CDECL GDT_Load(const GdtDescriptorTablePointer* descriptor);

	UINT64 CreateDescriptor(UINT64 base, UINT32 limit, UINT8 access, UINT8 flags)
	{
		return (static_cast<UINT64>(limit & 0xFFFF))
			| ((base & 0xFFFF) << 16)
			| (((base >> 16) & 0xFF) << 32)
			| (static_cast<UINT64>(access) << 40)
			| (static_cast<UINT64>((limit >> 16) & 0x0F) << 48)
			| (static_cast<UINT64>(flags & 0x0F) << 52)
			| (((base >> 24) & 0xFF) << 56);
	}
}

namespace Kernel::System::MemoryManagement::GDT::Architecture::X64
{
	GDTStatus Initialize()
	{
		return InitializeForCpu(0);
	}

	GDTStatus InitializeForCpu(UINT32 cpuId)
	{
		if (cpuId >= MaximumCpuCount)
			return GDTStatus::InvalidParameters;
		CpuGdtState& cpu = CpuStates[cpuId];
		if (cpu.Initialized)
			return GDTStatus::AlreadyInitialized;

		cpu.Gdt[0] = 0;
		cpu.Gdt[1] = CreateDescriptor(0, 0xFFFFF, 0x9A, 0x0A);
		cpu.Gdt[2] = CreateDescriptor(0, 0xFFFFF, 0x92, 0x0C);
		cpu.Gdt[3] = CreateDescriptor(0, 0xFFFFF, 0xF2, 0x0C);
		cpu.Gdt[4] = CreateDescriptor(0, 0xFFFFF, 0xFA, 0x0A);
		cpu.TaskState.IoMapBase = sizeof(TaskStateSegment);

		const UINT64 tssBase = static_cast<UINT64>(reinterpret_cast<UINTN>(&cpu.TaskState));
		cpu.Gdt[5] = CreateDescriptor(tssBase, sizeof(TaskStateSegment) - 1, 0x89, 0x00);
		cpu.Gdt[6] = tssBase >> 32;

		cpu.Initialized = TRUE;
		return GDTStatus::Success;
	}

	GDTStatus Load()
	{
		return LoadForCpu(0);
	}

	GDTStatus LoadForCpu(UINT32 cpuId)
	{
		if (cpuId >= MaximumCpuCount)
			return GDTStatus::InvalidParameters;
		CpuGdtState& cpu = CpuStates[cpuId];
		if (!cpu.Initialized)
			return GDTStatus::NotInitialized;
		if (cpu.Loaded)
			return GDTStatus::AlreadyInitialized;

		const GdtDescriptorTablePointer descriptor =
		{
			static_cast<UINT16>(sizeof(cpu.Gdt) - 1),
			static_cast<UINT64>(reinterpret_cast<UINTN>(cpu.Gdt))
		};
		GDT_Load(&descriptor);
		cpu.Loaded = TRUE;
		return GDTStatus::Success;
	}

	GDTStatus SetKernelStack(UINTN stackTop)
	{
		return SetKernelStackForCpu(0, stackTop);
	}

	GDTStatus SetKernelStackForCpu(UINT32 cpuId, UINTN stackTop)
	{
		if (cpuId >= MaximumCpuCount)
			return GDTStatus::InvalidParameters;
		CpuGdtState& cpu = CpuStates[cpuId];
		if (!cpu.Initialized)
			return GDTStatus::NotInitialized;
		if (stackTop == 0 || (stackTop & 0x0F) != 0)
			return GDTStatus::InvalidParameters;

		cpu.TaskState.Rsp0 = static_cast<UINT64>(stackTop);
		return GDTStatus::Success;
	}

	GDTStatus SetInterruptStack(UINT8 index, UINTN stackTop)
	{
		return SetInterruptStackForCpu(0, index, stackTop);
	}

	GDTStatus SetInterruptStackForCpu(UINT32 cpuId, UINT8 index, UINTN stackTop)
	{
		if (cpuId >= MaximumCpuCount)
			return GDTStatus::InvalidParameters;
		CpuGdtState& cpu = CpuStates[cpuId];
		if (!cpu.Initialized)
			return GDTStatus::NotInitialized;
		if (index < 1 || index > 7 || stackTop == 0 || (stackTop & 0x0F) != 0)
			return GDTStatus::InvalidParameters;

		UINT64* interruptStacks[] =
		{
			&cpu.TaskState.Ist1,
			&cpu.TaskState.Ist2,
			&cpu.TaskState.Ist3,
			&cpu.TaskState.Ist4,
			&cpu.TaskState.Ist5,
			&cpu.TaskState.Ist6,
			&cpu.TaskState.Ist7
		};
		*interruptStacks[index - 1] = static_cast<UINT64>(stackTop);
		return GDTStatus::Success;
	}

#if defined(_DEBUG)
	BOOLEAN MatchesStackTopsForTesting(const UINTN* stackTops, UINTN stackCount)
	{
		if (stackTops == nullptr || stackCount != 5 || !CpuStates[0].Initialized)
			return FALSE;

		const TaskStateSegment& taskState = CpuStates[0].TaskState;
		return taskState.Rsp0 == stackTops[0] && taskState.Ist1 == stackTops[1] &&
			taskState.Ist2 == stackTops[2] && taskState.Ist3 == stackTops[3] &&
			taskState.Ist4 == stackTops[4];
	}
#endif

	BOOLEAN IsInitialized()
	{
		return IsInitializedForCpu(0);
	}

	BOOLEAN IsInitializedForCpu(UINT32 cpuId)
	{
		return cpuId < MaximumCpuCount &&
			CpuStates[cpuId].Initialized;
	}

	BOOLEAN IsLoaded()
	{
		return IsLoadedForCpu(0);
	}

	BOOLEAN IsLoadedForCpu(UINT32 cpuId)
	{
		return cpuId < MaximumCpuCount &&
			CpuStates[cpuId].Loaded;
	}
}
#endif
