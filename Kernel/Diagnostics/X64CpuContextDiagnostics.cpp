#include "X64CpuContextDiagnostics.h"

#if defined(_DEBUG) && defined(KERNEL_ARCH_X64)
#include <KTest/KTest.h>
#include <System/Architecture/CpuArchitecture.h>

namespace Kernel::System::Diagnostics
{
namespace
{
	alignas(16) UINT8 g_contextSwitchStack[16 * 1024]{};
	alignas(64) Architecture::CpuContextX64 g_contextSwitchContext{};
	alignas(64) Architecture::CpuContextX64 g_contextSwitchReturnContext{};
	volatile UINTN g_contextSwitchDiagnosticPhase = 0;
	volatile BOOLEAN g_contextSwitchDiagnosticStackValid = FALSE;

	void CpuContextDiagnosticEntry(VOID_PTR)
	{
		UINT8 stackMarker = 0;
		const UINTN stackAddress = reinterpret_cast<UINTN>(&stackMarker);
		const UINTN stackStart = reinterpret_cast<UINTN>(g_contextSwitchStack);
		g_contextSwitchDiagnosticStackValid = stackAddress >= stackStart &&
			stackAddress - stackStart < sizeof(g_contextSwitchStack);
		g_contextSwitchDiagnosticPhase = 1;
		if (Architecture::CpuArchitecture::SwitchContext(
			&g_contextSwitchContext, &g_contextSwitchReturnContext) !=
			Architecture::CpuArchitectureStatus::Success)
		{
			g_contextSwitchDiagnosticPhase = 3;
			return;
		}
		g_contextSwitchDiagnosticPhase = 2;
	}
}

BOOLEAN RunX64CpuContextDiagnostics(Console& console)
{
	using Architecture::CpuArchitecture;
	using Architecture::CpuArchitectureStatus;
	g_contextSwitchDiagnosticPhase = 0;
	g_contextSwitchDiagnosticStackValid = FALSE;
	const BOOLEAN overlappingStackRejected = CpuArchitecture::InitializeContext(&g_contextSwitchContext,
		&g_contextSwitchContext, 1024, CpuContextDiagnosticEntry, nullptr,
		&g_contextSwitchReturnContext) == CpuArchitectureStatus::InvalidParameters;
	KTest::WriteResult(console, u8"context initializer rejects overlapping stack",
		overlappingStackRejected ? u8"PASS" : u8"FAIL");
	const BOOLEAN initialized = CpuArchitecture::InitializeContext(&g_contextSwitchContext,
		g_contextSwitchStack, sizeof(g_contextSwitchStack), CpuContextDiagnosticEntry, nullptr,
		&g_contextSwitchReturnContext) == CpuArchitectureStatus::Success;
	KTest::WriteResult(console, u8"cooperative x64 context initialization",
		initialized ? u8"PASS" : u8"FAIL");
	if (!initialized)
		return FALSE;

	const BOOLEAN firstSwitchReturned = CpuArchitecture::SwitchContext(&g_contextSwitchReturnContext,
		&g_contextSwitchContext) == CpuArchitectureStatus::Success;
	const BOOLEAN yieldedOnDedicatedStack = firstSwitchReturned &&
		g_contextSwitchDiagnosticPhase == 1 && g_contextSwitchDiagnosticStackValid;
	KTest::WriteResult(console, u8"cooperative context enters and yields from dedicated stack",
		yieldedOnDedicatedStack ? u8"PASS" : u8"FAIL");

	const BOOLEAN resumedAndReturned = yieldedOnDedicatedStack &&
		CpuArchitecture::SwitchContext(&g_contextSwitchReturnContext, &g_contextSwitchContext) ==
		CpuArchitectureStatus::Success && g_contextSwitchDiagnosticPhase == 2;
	KTest::WriteResult(console, u8"cooperative context resumes and returns to caller",
		resumedAndReturned ? u8"PASS" : u8"FAIL");
	return overlappingStackRejected && initialized && yieldedOnDedicatedStack && resumedAndReturned;
}
}
#endif
