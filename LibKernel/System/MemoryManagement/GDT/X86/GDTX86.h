#pragma once
#include <TypeDefs.h>
#include <System/MemoryManagement/GDT/GDT.h>

#if defined(KERNEL_ARCH_X86)
namespace Common::System::MemoryManagement::GDT::Architecture::X86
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
	UINT32 Base;
};

struct TaskStateSegment
{
	UINT16 PreviousTaskLink;
	UINT16 Reserved0;
	UINT32 Esp0;
	UINT16 Ss0;
	UINT16 Reserved1;
	UINT32 Esp1;
	UINT16 Ss1;
	UINT16 Reserved2;
	UINT32 Esp2;
	UINT16 Ss2;
	UINT16 Reserved3;
	UINT32 Cr3;
	UINT32 Eip;
	UINT32 Eflags;
	UINT32 Eax;
	UINT32 Ecx;
	UINT32 Edx;
	UINT32 Ebx;
	UINT32 Esp;
	UINT32 Ebp;
	UINT32 Esi;
	UINT32 Edi;
	UINT16 Es;
	UINT16 Reserved4;
	UINT16 Cs;
	UINT16 Reserved5;
	UINT16 Ss;
	UINT16 Reserved6;
	UINT16 Ds;
	UINT16 Reserved7;
	UINT16 Fs;
	UINT16 Reserved8;
	UINT16 Gs;
	UINT16 Reserved9;
	UINT16 Ldt;
	UINT16 Reserved10;
	UINT16 Trap;
	UINT16 IoMapBase;
};
#pragma pack(pop)

static_assert(sizeof(GdtDescriptorTablePointer) == 6);
static_assert(sizeof(TaskStateSegment) == 104);

namespace
{
	alignas(8) UINT64 gdt[6]{};
	TaskStateSegment taskState{};
	BOOLEAN initialized = FALSE;
	BOOLEAN loaded = FALSE;

	extern "C" void CDECL GDT_Load(const GdtDescriptorTablePointer* descriptor);

	UINT64 CreateDescriptor(UINT32 base, UINT32 limit, UINT8 access, UINT8 flags)
	{
		return (static_cast<UINT64>(limit & 0xFFFF))
			| (static_cast<UINT64>(base & 0xFFFF) << 16)
			| (static_cast<UINT64>((base >> 16) & 0xFF) << 32)
			| (static_cast<UINT64>(access) << 40)
			| (static_cast<UINT64>((limit >> 16) & 0x0F) << 48)
			| (static_cast<UINT64>(flags & 0x0F) << 52)
			| (static_cast<UINT64>((base >> 24) & 0xFF) << 56);
	}
}

namespace Common::System::MemoryManagement::GDT::Architecture::X86
{
	GDTStatus Initialize()
	{
		if (initialized)
		{
			return GDTStatus::AlreadyInitialized;
		}

		gdt[0] = 0;
		gdt[1] = CreateDescriptor(0, 0xFFFFF, 0x9A, 0x0C);
		gdt[2] = CreateDescriptor(0, 0xFFFFF, 0x92, 0x0C);
		gdt[3] = CreateDescriptor(0, 0xFFFFF, 0xF2, 0x0C);
		gdt[4] = CreateDescriptor(0, 0xFFFFF, 0xFA, 0x0C);
		taskState.Ss0 = KernelDataSelector;
		taskState.IoMapBase = sizeof(TaskStateSegment);

		const UINT32 tssBase = static_cast<UINT32>(reinterpret_cast<UINTN>(&taskState));
		gdt[5] = CreateDescriptor(tssBase, sizeof(TaskStateSegment) - 1, 0x89, 0x00);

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
			static_cast<UINT32>(reinterpret_cast<UINTN>(gdt))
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
		if (stackTop == 0 || (stackTop & 0x03) != 0)
		{
			return GDTStatus::InvalidParameters;
		}

		taskState.Esp0 = static_cast<UINT32>(stackTop);
		return GDTStatus::Success;
	}

	GDTStatus SetInterruptStack(UINT8, UINTN)
	{
		return GDTStatus::UnsupportedArchitecture;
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
