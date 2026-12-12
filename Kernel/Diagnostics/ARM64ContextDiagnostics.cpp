#include "ARM64ContextDiagnostics.h"

#if defined(_DEBUG) && defined(KERNEL_ARCH_ARM64)
#include <KTest/KTest.h>
#include <System/Architecture/CpuArchitecture.h>

namespace Kernel::System::Diagnostics
{
using Kernel::System::KTest::WriteResult;

namespace
{
struct Arm64ContextDiagnosticState
{
	volatile UINTN Phase = 0;
	volatile UINTN EntryCount = 0;
	volatile UINTN ResumeCount = 0;
	volatile BOOLEAN StackValid = FALSE;
	Kernel::System::Architecture::CpuArchitectureStatus ResumeStatus =
		Kernel::System::Architecture::CpuArchitectureStatus::UnsupportedArchitecture;
};

alignas(16) UINT8 g_arm64ContextDiagnosticStack[16 * 1024]{};
alignas(64) Kernel::System::Architecture::CpuContextARM64 g_arm64ContextDiagnosticContext{};
alignas(64) Kernel::System::Architecture::CpuContextARM64 g_arm64ContextDiagnosticReturnContext{};

void Arm64ContextDiagnosticEntry(VOID_PTR argument)
{
	auto* state = static_cast<Arm64ContextDiagnosticState*>(argument);
	if (state == nullptr)
		return;
	UINT8 stackMarker = 0;
	const UINTN stackAddress = reinterpret_cast<UINTN>(&stackMarker);
	const UINTN stackStart = reinterpret_cast<UINTN>(g_arm64ContextDiagnosticStack);
	state->StackValid = stackAddress >= stackStart &&
		stackAddress - stackStart < sizeof(g_arm64ContextDiagnosticStack);
	++state->EntryCount;
	state->Phase = 1;
	state->ResumeStatus = Kernel::System::Architecture::CpuArchitecture::SwitchContext(
		&g_arm64ContextDiagnosticContext, &g_arm64ContextDiagnosticReturnContext);
	if (state->ResumeStatus == Kernel::System::Architecture::CpuArchitectureStatus::Success)
	{
		++state->ResumeCount;
		state->Phase = 2;
	}
	else
		state->Phase = 3;
}
}

BOOLEAN RunArm64ContextSwitchDiagnostics(Console& console)
{
	using Kernel::System::Architecture::CpuArchitecture;
	using Kernel::System::Architecture::CpuArchitectureStatus;
	Arm64ContextDiagnosticState state{};
	const CpuArchitectureStatus initializeStatus = CpuArchitecture::InitializeContext(
		&g_arm64ContextDiagnosticContext, g_arm64ContextDiagnosticStack, sizeof(g_arm64ContextDiagnosticStack),
		&Arm64ContextDiagnosticEntry, &state, &g_arm64ContextDiagnosticReturnContext);
	const CpuArchitectureStatus firstSwitchStatus = initializeStatus == CpuArchitectureStatus::Success
		? CpuArchitecture::SwitchContext(&g_arm64ContextDiagnosticReturnContext, &g_arm64ContextDiagnosticContext)
		: initializeStatus;
	const CpuArchitectureStatus resumeSwitchStatus = firstSwitchStatus == CpuArchitectureStatus::Success && state.Phase == 1
		? CpuArchitecture::SwitchContext(&g_arm64ContextDiagnosticReturnContext, &g_arm64ContextDiagnosticContext)
		: CpuArchitectureStatus::InvalidParameters;
	const BOOLEAN passed = initializeStatus == CpuArchitectureStatus::Success &&
		firstSwitchStatus == CpuArchitectureStatus::Success && resumeSwitchStatus == CpuArchitectureStatus::Success &&
		state.Phase == 2 && state.EntryCount == 1 && state.ResumeCount == 1 && state.StackValid &&
		state.ResumeStatus == CpuArchitectureStatus::Success;
	WriteResult(console, u8"ARM64 context suspend/resume and execution stack", passed ? u8"PASS" : u8"FAIL");
	return passed;
}
}
#endif
