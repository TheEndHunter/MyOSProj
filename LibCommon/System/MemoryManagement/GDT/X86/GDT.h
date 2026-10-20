#pragma once
#include <System/MemoryManagement/GDT/GDT.h>

namespace Common::System::MemoryManagement::GDT::Architecture::X86
{
	GDTStatus Initialize();
	GDTStatus Load();
	GDTStatus SetKernelStack(UINTN stackTop);
	GDTStatus SetInterruptStack(UINT8 index, UINTN stackTop);
	BOOLEAN IsInitialized();
	BOOLEAN IsLoaded();
}
