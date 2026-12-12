#include "KTest.h"

#include <LibCommon/CheckedArithmetic.h>
#include <System/Boot/BootInformation.h>
#include <System/Interrupts/InterruptDispatcher.h>
#include <System/Interrupts/InterruptArchitecture.h>
#include <System/Interrupts/ExceptionDispatcher.h>
#include <Graphics/RenderContext.h>
#include <System/KernelConsole.h>
#include <System/IO/KernelSerial.h>
#include <System/MemoryManagement/Allocator.h>
#include <System/MemoryManagement/MemFuncs.h>
#include <System/Memory/VirtualMemoryManager.h>
#include <System/MemoryManagement/GDT/GDT.h>
#include <System/Processes/ProcessManager.h>
#include <System/Processes/ThreadManager.h>
#include <System/Processes/SyscallDispatcher.h>
#include <System/Processes/SecurityManager.h>
#include <System/Architecture/CpuArchitecture.h>
#include <System/Architecture/CpuManager.h>
#include <System/Synchronization/Preemption.h>
#include <System/Time/KernelClock.h>
#include <System/IO/PciEcam.h>
#include <System/IO/Drivers/Ahci.h>
#include <System/IO/Drivers/AtaPio.h>
#include "../Diagnostics/ExtendedStateDiagnostics.h"
#include "../Diagnostics/SchedulerStackDiagnostics.h"
#include "../Diagnostics/MemoryRangeDiagnostics.h"

namespace Kernel
{
	namespace System
	{
		namespace KTest
		{
#if defined(_DEBUG)
			void WriteDiagnosticText(Console& console, const CHAR8* text)
			{
				console.Write(text);
			}

			void WriteDiagnosticHex64(Console& console, UINT64 value)
			{
				static constexpr CHAR8 digits[] = u8"0123456789ABCDEF";
				WriteDiagnosticText(console, u8"0x");
				for (INT32 shift = 60; shift >= 0; shift -= 4)
					console.Write(&digits[(value >> shift) & 0xF], 1);
			}

#endif

			void WriteSerialText(const CHAR8* text)
			{
				if (text == nullptr || !KernelSerial::IsInitialized())
					return;

				UINTN length = 0;
				while (text[length] != u8'\0')
					++length;
				KernelSerial::Write(text, length);
			}

			const CHAR8* GetResultColor(const CHAR8* result)
			{
				if (result == nullptr)
					return nullptr;
				if (result[0] == u8'P' && result[1] == u8'A' && result[2] == u8'S' && result[3] == u8'S')
					return u8"\x1B[32m";
				if (result[0] == u8'S' && result[1] == u8'K' && result[2] == u8'I' && result[3] == u8'P')
					return u8"\x1B[33m";
				return u8"\x1B[31m";
			}

			ConsoleColour GetResultConsoleColour(const CHAR8* result)
			{
				if (result != nullptr && result[0] == u8'P' && result[1] == u8'A' && result[2] == u8'S' && result[3] == u8'S')
					return ConsoleColour::LightGreen;
				if (result != nullptr && result[0] == u8'S' && result[1] == u8'K' && result[2] == u8'I' && result[3] == u8'P')
					return ConsoleColour::LightBrown;

				return ConsoleColour::LightRed;
			}

			void WriteResult(Console& console, const CHAR8* name, const CHAR8* result)
			{
				const CHAR8* color = GetResultColor(result);
				if (color != nullptr)
					WriteSerialText(color);
				const BOOLEAN consoleColorSet = color != nullptr &&
					console.SetConsoleForeground(GetResultConsoleColour(result)) == Console::Status::Success;
				console.Write(u8"[KTEST] ");
				console.Write(name);
				console.Write(u8": ");
				console.Write(result);
				if (color != nullptr)
				{
					if (consoleColorSet)
						console.ResetConsoleColour();
					WriteSerialText(u8"\x1B[0m");
				}
				console.Write(u8"\r\n");
			}

			void WriteEarlyResult(const CHAR8* name, const CHAR8* result)
			{
				const CHAR8* color = GetResultColor(result);
				if (color != nullptr)
					WriteSerialText(color);
				WriteSerialText(u8"[KTEST] ");
				WriteSerialText(name);
				WriteSerialText(u8": ");
				WriteSerialText(result);
				if (color != nullptr)
					WriteSerialText(u8"\x1B[0m");
				WriteSerialText(u8"\r\n");
			}


		}
	}
}