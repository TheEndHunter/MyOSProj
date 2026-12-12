#include "FreestandingRuntimeDiagnostics.h"

#include "../KTest/KTest.h"
#include <CRT/CRT_Stubs.h>
#include <LibCommon/CheckedArithmetic.h>
#include <System/MemoryManagement/MemFuncs.h>

#if defined(_DEBUG)
#if defined(_MSC_VER) && defined(CRT_FORMAT_PE)
#pragma section(".CRT$XIB", long, read)
#endif

static UINT32 g_crtInitializationProbeCount = 0;
static UINT32 g_crtInitializationPhase = 0;

extern "C" int CDECL KernelCrtRecordPreinitializer()
{
	if (g_crtInitializationPhase != 0)
	{
		g_crtInitializationPhase = 3;
		return 1;
	}
	g_crtInitializationPhase = 1;
	return 0;
}

extern "C"
{
	CRT_ALLOCATE(".CRT$XIB") CRT_PIFV KernelCrtPreinitializerProbe = &KernelCrtRecordPreinitializer;
}

#if defined(_M_IX86)
#pragma comment(linker, "/include:_KernelCrtPreinitializerProbe")
#else
#pragma comment(linker, "/include:KernelCrtPreinitializerProbe")
#endif

struct CrtInitializationProbe
{
	CrtInitializationProbe()
	{
		++g_crtInitializationProbeCount;
		g_crtInitializationPhase = g_crtInitializationPhase == 1 ? 2 : 3;
	}
};

static CrtInitializationProbe g_crtInitializationProbe;

namespace
{
	void WriteDiagnosticDecimal(Kernel::System::Console& console, UINTN value)
	{
		CHAR8 digits[sizeof(UINTN) * 3]{};
		UINTN length = 0;
		do
		{
			digits[length++] = static_cast<CHAR8>(u8'0' + value % 10);
			value /= 10;
		} while (value != 0);
		while (length != 0)
			console.Write(&digits[--length], 1);
	}
}

namespace Kernel
{
	namespace System
	{
		namespace Diagnostics
		{
			BOOLEAN RunFreestandingRuntimeDiagnostics(Console& console)
			{
				const int repeatedInitializationStatus = CRT_Initialize();
				const BOOLEAN crtInitializationPassed = repeatedInitializationStatus == 0 &&
					g_crtInitializationProbeCount == 1 && g_crtInitializationPhase == 2;
				KTest::WriteResult(console, u8"CRT initializer order and exactly-once lifecycle",
					crtInitializationPassed ? u8"PASS" : u8"FAIL");
				if (!crtInitializationPassed)
				{
					console.Write(u8"[KTEST] CRT probe status/count/phase: ");
					WriteDiagnosticDecimal(console, static_cast<UINTN>(repeatedInitializationStatus));
					console.Write(u8"/");
					WriteDiagnosticDecimal(console, g_crtInitializationProbeCount);
					console.Write(u8"/");
					WriteDiagnosticDecimal(console, g_crtInitializationPhase);
					console.Write(u8"\r\n");
				}

				const UINT64 uint32Maximum = static_cast<UINT32>(-1);
				const UINT64 uint64Maximum = static_cast<UINT64>(-1);
				UINT64 result = 0;
				const BOOLEAN uint32AdditionPassed = MyOS::Common::TryAdd(uint32Maximum, 1, result) &&
					result == uint32Maximum + 1;
				result = 0xA5;
				const BOOLEAN uint64AdditionOverflowPassed = !MyOS::Common::TryAdd(uint64Maximum, 1, result) &&
					result == 0xA5;
				const BOOLEAN uint32MultiplicationPassed = MyOS::Common::TryMultiply(uint32Maximum,
					uint32Maximum, result) && result == uint32Maximum * uint32Maximum;
				result = 0x5A;
				const BOOLEAN uint64MultiplicationOverflowPassed =
					!MyOS::Common::TryMultiply(uint64Maximum, 2, result) && result == 0x5A;
				const BOOLEAN boundsPassed = MyOS::Common::IsRangeWithinBounds(8, 0, 8) &&
					MyOS::Common::IsRangeWithinBounds(4, 4, 8) &&
					!MyOS::Common::IsRangeWithinBounds(8, 1, 8);
				const BOOLEAN arithmeticPassed = uint32AdditionPassed && uint64AdditionOverflowPassed &&
					uint32MultiplicationPassed && uint64MultiplicationOverflowPassed && boundsPassed;
				KTest::WriteResult(console, u8"fixed-width arithmetic boundary cases",
					arithmeticPassed ? u8"PASS" : u8"FAIL");

				UINT8 overlap[8] = { 0, 1, 2, 3, 4, 5, 6, 7 };
				const UINT8 expectedRightOverlap[8] = { 0, 0, 1, 2, 3, 4, 5, 6 };
				Kernel::System::MemMove(static_cast<VOID*>(overlap + 1), static_cast<const VOID*>(overlap), 7);
				const BOOLEAN rightOverlapPassed = Kernel::System::MemCmp(
					static_cast<const VOID*>(overlap), static_cast<const VOID*>(expectedRightOverlap), sizeof(overlap));
				Kernel::System::MemMove(static_cast<VOID*>(overlap), static_cast<const VOID*>(overlap + 1), 7);
				const UINT8 expectedLeftOverlap[8] = { 0, 1, 2, 3, 4, 5, 6, 6 };
				const BOOLEAN leftOverlapPassed = Kernel::System::MemCmp(
					static_cast<const VOID*>(overlap), static_cast<const VOID*>(expectedLeftOverlap), sizeof(overlap));

				const UINT8 source[4] = { 0x12, 0x34, 0x56, 0x78 };
				UINT8 destination[4]{};
				Kernel::System::MemCpy(static_cast<VOID*>(destination), static_cast<const VOID*>(source), sizeof(source));
				const BOOLEAN copyPassed = Kernel::System::MemCmp(
					static_cast<const VOID*>(destination), static_cast<const VOID*>(source), sizeof(source));
				Kernel::System::MemSet(static_cast<VOID*>(destination), 0xA5, sizeof(destination));
				const BOOLEAN setPassed = destination[0] == 0xA5 && destination[3] == 0xA5;
				Kernel::System::MemZero(static_cast<VOID*>(destination), sizeof(destination));
				const BOOLEAN zeroPassed = destination[0] == 0 && destination[3] == 0;
				UINT8 reversed[4] = { 1, 2, 3, 4 };
				Kernel::System::MemReverse(static_cast<VOID*>(reversed), sizeof(reversed));
				const BOOLEAN reversePassed = reversed[0] == 4 && reversed[3] == 1;
				const BOOLEAN memoryPassed = rightOverlapPassed && leftOverlapPassed && copyPassed &&
					setPassed && zeroPassed && reversePassed;
				KTest::WriteResult(console, u8"freestanding memory routines and overlapping moves",
					memoryPassed ? u8"PASS" : u8"FAIL");

				return crtInitializationPassed && arithmeticPassed && memoryPassed;
			}
		}
	}
}
#endif