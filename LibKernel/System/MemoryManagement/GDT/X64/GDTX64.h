#pragma once
#include <TypeDefs.h>
#include <System/MemoryManagement/GDT/GDT.h>

#if defined(KERNEL_ARCH_X64)
namespace Kernel::System::MemoryManagement::GDT::Architecture::X64
{
	GDTStatus Initialize();
	GDTStatus Load();
	GDTStatus SetKernelStack(UINTN stackTop);
	GDTStatus SetInterruptStack(UINT8 index, UINTN stackTop);
	BOOLEAN IsInitialized();
	BOOLEAN IsLoaded();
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
	alignas(16) UINT64 gdt[7]{};
	TaskStateSegment taskState{};
	BOOLEAN initialized = FALSE;
	BOOLEAN loaded = FALSE;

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
		if (initialized)
		{
			return GDTStatus::AlreadyInitialized;
		}

		gdt[0] = 0;
		gdt[1] = CreateDescriptor(0, 0xFFFFF, 0x9A, 0x0A);
		gdt[2] = CreateDescriptor(0, 0xFFFFF, 0x92, 0x0C);
		gdt[3] = CreateDescriptor(0, 0xFFFFF, 0xF2, 0x0C);
		gdt[4] = CreateDescriptor(0, 0xFFFFF, 0xFA, 0x0A);
		taskState.IoMapBase = sizeof(TaskStateSegment);

		const UINT64 tssBase = static_cast<UINT64>(reinterpret_cast<UINTN>(&taskState));
		gdt[5] = CreateDescriptor(tssBase, sizeof(TaskStateSegment) - 1, 0x89, 0x00);
		gdt[6] = tssBase >> 32;

		initialized = TRUE;
		return GDTStatus::Success;
	}

	GDTStatus Load()
	{
		if (!initialized)
		{
			return GDTStatus::NotInitialized;
		}
		if (loaded)
		{
			return GDTStatus::AlreadyInitialized;
		}

		const GdtDescriptorTablePointer descriptor =
		{
			static_cast<UINT16>(sizeof(gdt) - 1),
			static_cast<UINT64>(reinterpret_cast<UINTN>(gdt))
		};
		GDT_Load(&descriptor);
		loaded = TRUE;
		return GDTStatus::Success;
	}

	GDTStatus SetKernelStack(UINTN stackTop)
	{
		if (!initialized)
		{
			return GDTStatus::NotInitialized;
		}
		if (stackTop == 0 || (stackTop & 0x0F) != 0)
		{
			return GDTStatus::InvalidParameters;
		}

		taskState.Rsp0 = static_cast<UINT64>(stackTop);
		return GDTStatus::Success;
	}

	GDTStatus SetInterruptStack(UINT8 index, UINTN stackTop)
	{
		if (!initialized)
		{
			return GDTStatus::NotInitialized;
		}
		if (index < 1 || index > 7 || stackTop == 0 || (stackTop & 0x0F) != 0)
		{
			return GDTStatus::InvalidParameters;
		}

		UINT64* interruptStacks[] =
		{
			&taskState.Ist1,
			&taskState.Ist2,
			&taskState.Ist3,
			&taskState.Ist4,
			&taskState.Ist5,
			&taskState.Ist6,
			&taskState.Ist7
		};
		*interruptStacks[index - 1] = static_cast<UINT64>(stackTop);
		return GDTStatus::Success;
	}

	BOOLEAN IsInitialized()
	{
		return initialized;
	}

	BOOLEAN IsLoaded()
	{
		return loaded;
	}
}
#endif
