#include "ARM64ContextDiagnostics.h"

#if defined(_DEBUG) && defined(KERNEL_ARCH_ARM64)
#include <KTest/KTest.h>
#include <System/Architecture/CpuArchitecture.h>

extern "C" void Arm64SchedulerContextDiagnosticEntry(VOID_PTR argument);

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

struct alignas(16) Arm64SchedulerContextDiagnosticCapture
{
	UINT64 GeneralRegisters[12]{};
	UINT64 StackPointer = 0;
	UINT64 Fpcr = 0;
	UINT64 Fpsr = 0;
	UINT64 Daif = 0;
	UINT64 StackAlignment = 0;
	UINT64 Reserved = 0;
	UINT8 VectorState[512]{};
};

struct Arm64SchedulerContextDiagnosticState
{
	Arm64SchedulerContextDiagnosticCapture Initial{};
	Arm64SchedulerContextDiagnosticCapture Resumed{};
};

static_assert(__builtin_offsetof(Arm64SchedulerContextDiagnosticCapture, VectorState) == 144);
static_assert(sizeof(Arm64SchedulerContextDiagnosticCapture) == 656);
static_assert(__builtin_offsetof(Arm64SchedulerContextDiagnosticState, Resumed) == 656);

alignas(16) UINT8 g_arm64ContextDiagnosticStack[16 * 1024]{};
alignas(64) Kernel::System::Architecture::CpuContextARM64 g_arm64ContextDiagnosticContext{};
alignas(64) Kernel::System::Architecture::CpuContextARM64 g_arm64ContextDiagnosticReturnContext{};
Arm64SchedulerContextDiagnosticState g_arm64SchedulerContextDiagnosticState{};
UINT64 g_arm64SchedulerContextExpectedRegisters[11]{};
UINT8 g_arm64SchedulerContextExpectedVectorState[512]{};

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
	if (!passed)
	{
		WriteResult(console, u8"ARM64 scheduler context preserves Q0-Q31, FPCR/FPSR, DAIF, callee-saved registers and stack alignment",
			u8"SKIP (context switch diagnostic failed)");
		return FALSE;
	}

	using Kernel::System::Architecture::CpuContextARM64;
	Arm64SchedulerContextDiagnosticState& contextState = g_arm64SchedulerContextDiagnosticState;
	const CpuArchitectureStatus registerInitializeStatus = CpuArchitecture::InitializeContext(
		&g_arm64ContextDiagnosticContext, g_arm64ContextDiagnosticStack, sizeof(g_arm64ContextDiagnosticStack),
		&Arm64SchedulerContextDiagnosticEntry, &contextState, &g_arm64ContextDiagnosticReturnContext);
	g_arm64SchedulerContextExpectedRegisters[0] =
		reinterpret_cast<UINTN>(&g_arm64ContextDiagnosticContext);
	g_arm64SchedulerContextExpectedRegisters[1] = 0xA640000000000020ULL;
	g_arm64SchedulerContextExpectedRegisters[2] = 0xA640000000000021ULL;
	g_arm64SchedulerContextExpectedRegisters[3] = 0xA640000000000022ULL;
	g_arm64SchedulerContextExpectedRegisters[4] = 0xA640000000000023ULL;
	g_arm64SchedulerContextExpectedRegisters[5] = 0xA640000000000024ULL;
	g_arm64SchedulerContextExpectedRegisters[6] = 0xA640000000000025ULL;
	g_arm64SchedulerContextExpectedRegisters[7] = 0xA640000000000026ULL;
	g_arm64SchedulerContextExpectedRegisters[8] = 0xA640000000000027ULL;
	g_arm64SchedulerContextExpectedRegisters[9] = 0xA640000000000028ULL;
	g_arm64SchedulerContextExpectedRegisters[10] = 0xA640000000000029ULL;
	CpuContextARM64& context = g_arm64ContextDiagnosticContext;
	context.X20 = g_arm64SchedulerContextExpectedRegisters[1];
	context.X21 = g_arm64SchedulerContextExpectedRegisters[2];
	context.X22 = g_arm64SchedulerContextExpectedRegisters[3];
	context.X23 = g_arm64SchedulerContextExpectedRegisters[4];
	context.X24 = g_arm64SchedulerContextExpectedRegisters[5];
	context.X25 = g_arm64SchedulerContextExpectedRegisters[6];
	context.X26 = g_arm64SchedulerContextExpectedRegisters[7];
	context.X27 = g_arm64SchedulerContextExpectedRegisters[8];
	context.X28 = g_arm64SchedulerContextExpectedRegisters[9];
	context.X29 = g_arm64SchedulerContextExpectedRegisters[10];
	context.Fpcr = 0x02000000ULL;
	context.Fpsr = 0x08000000ULL;
	context.Daif = 0x3C0ULL;
	for (UINTN index = 0; index < sizeof(g_arm64SchedulerContextExpectedVectorState); ++index)
	{
		const UINT8 value = static_cast<UINT8>((index * 37 + 0x5D) & 0xFF);
		g_arm64SchedulerContextExpectedVectorState[index] = value;
		context.VectorState[index] = value;
	}
	const CpuArchitectureStatus registerFirstSwitchStatus = registerInitializeStatus == CpuArchitectureStatus::Success
		? CpuArchitecture::SwitchContext(&g_arm64ContextDiagnosticReturnContext, &g_arm64ContextDiagnosticContext)
		: registerInitializeStatus;
	const CpuArchitectureStatus registerResumeSwitchStatus = registerFirstSwitchStatus == CpuArchitectureStatus::Success
		? CpuArchitecture::SwitchContext(&g_arm64ContextDiagnosticReturnContext, &g_arm64ContextDiagnosticContext)
		: CpuArchitectureStatus::InvalidParameters;
	const Arm64SchedulerContextDiagnosticCapture& initial = contextState.Initial;
	const Arm64SchedulerContextDiagnosticCapture& resumed = contextState.Resumed;
	BOOLEAN generalRegistersPassed = TRUE;
	for (UINTN index = 0; index < 11; ++index)
		generalRegistersPassed = generalRegistersPassed &&
			initial.GeneralRegisters[index] == g_arm64SchedulerContextExpectedRegisters[index] &&
			resumed.GeneralRegisters[index] == g_arm64SchedulerContextExpectedRegisters[index];
	BOOLEAN vectorStatePassed = TRUE;
	for (UINTN index = 0; index < sizeof(g_arm64SchedulerContextExpectedVectorState); ++index)
		vectorStatePassed = vectorStatePassed &&
			initial.VectorState[index] == g_arm64SchedulerContextExpectedVectorState[index] &&
			resumed.VectorState[index] == g_arm64SchedulerContextExpectedVectorState[index];
	const BOOLEAN controlStatePassed = initial.Fpcr == 0x02000000ULL && resumed.Fpcr == 0x02000000ULL &&
		initial.Fpsr == 0x08000000ULL && resumed.Fpsr == 0x08000000ULL &&
		initial.Daif == 0x3C0ULL && resumed.Daif == 0x3C0ULL;
	const BOOLEAN stackStatePassed = initial.StackPointer != 0 && resumed.StackPointer != 0 &&
		initial.StackAlignment == 0 && resumed.StackAlignment == 0 &&
		(initial.StackPointer & 0xFULL) == 0 && (resumed.StackPointer & 0xFULL) == 0;
	const BOOLEAN linkRegistersPassed = initial.GeneralRegisters[11] != 0 && resumed.GeneralRegisters[11] != 0 &&
		(initial.GeneralRegisters[11] & 0x3ULL) == 0 && (resumed.GeneralRegisters[11] & 0x3ULL) == 0 &&
		initial.GeneralRegisters[11] != resumed.GeneralRegisters[11];
	const BOOLEAN contextStatePassed = registerInitializeStatus == CpuArchitectureStatus::Success &&
		registerFirstSwitchStatus == CpuArchitectureStatus::Success &&
		registerResumeSwitchStatus == CpuArchitectureStatus::Success && generalRegistersPassed &&
		vectorStatePassed && controlStatePassed && stackStatePassed && linkRegistersPassed;
	WriteResult(console, u8"ARM64 scheduler context preserves Q0-Q31, FPCR/FPSR, DAIF, callee-saved registers and stack alignment",
		contextStatePassed ? u8"PASS" : u8"FAIL");
	return contextStatePassed;
}
}
#endif
