#include "InterruptRegistryDiagnostics.h"

#if defined(_DEBUG) && (defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64))
#include <KTest/KTest.h>
#include <System/Architecture/CpuArchitecture.h>
#include <System/Interrupts/InterruptDispatcher.h>

namespace Kernel::System::Diagnostics
{
namespace
{
	BOOLEAN InterruptsWereEnabled(const Architecture::CpuInterruptState& state)
	{
#if defined(KERNEL_ARCH_X64)
		return (state.Value & (1U << 9)) != 0;
#else
		return (state.Value & (1U << 7)) == 0;
#endif
	}

	BOOLEAN CaptureInterruptEnableState(BOOLEAN* enabled)
	{
		if (enabled == nullptr)
			return FALSE;
		Architecture::CpuInterruptState state{};
		if (Architecture::CpuArchitecture::SaveAndDisableInterrupts(&state) !=
			Architecture::CpuArchitectureStatus::Success)
			return FALSE;
		*enabled = InterruptsWereEnabled(state);
		return Architecture::CpuArchitecture::RestoreInterrupts(state) ==
			Architecture::CpuArchitectureStatus::Success;
	}

	void IrqLockDiagnosticHandler(UINTN, VOID_PTR, VOID_PTR)
	{}
}

BOOLEAN RunInterruptRegistryDiagnostics(Console& console)
{
	using Architecture::CpuArchitecture;
	using Architecture::CpuArchitectureStatus;
	using Architecture::CpuInterruptState;
	using Interrupts::InterruptDispatcher;
	using Interrupts::InterruptStatus;
	constexpr UINTN DiagnosticVector = 0xF2;

	CpuInterruptState originalState{};
	const BOOLEAN initialStateSaved = CpuArchitecture::SaveAndDisableInterrupts(&originalState) ==
		CpuArchitectureStatus::Success;
	const BOOLEAN initialRestoreSucceeded = initialStateSaved &&
		CpuArchitecture::RestoreInterrupts(originalState) == CpuArchitectureStatus::Success;
	const BOOLEAN originallyEnabled = InterruptsWereEnabled(originalState);
	const auto registrationStatus = initialRestoreSucceeded
		? InterruptDispatcher::RegisterHandler(DiagnosticVector, IrqLockDiagnosticHandler, nullptr)
		: InterruptStatus::UnsupportedArchitecture;
	BOOLEAN enabledStateRestored = FALSE;
	BOOLEAN dispatchSucceeded = FALSE;
	if (registrationStatus == InterruptStatus::Success)
	{
		BOOLEAN registrationStateEnabled = FALSE;
		enabledStateRestored = CaptureInterruptEnableState(&registrationStateEnabled) &&
			registrationStateEnabled == originallyEnabled;
		dispatchSucceeded = InterruptDispatcher::Dispatch(DiagnosticVector, nullptr) ==
			InterruptStatus::Success;
		BOOLEAN dispatchStateEnabled = FALSE;
		dispatchSucceeded = dispatchSucceeded && CaptureInterruptEnableState(&dispatchStateEnabled) &&
			dispatchStateEnabled == originallyEnabled;
	}

	CpuInterruptState outerState{};
	const BOOLEAN outerStateSaved = CpuArchitecture::SaveAndDisableInterrupts(&outerState) ==
		CpuArchitectureStatus::Success;
	BOOLEAN remainedDisabled = FALSE;
	BOOLEAN unregistered = FALSE;
	if (outerStateSaved && registrationStatus == InterruptStatus::Success)
	{
		unregistered = InterruptDispatcher::UnregisterHandler(DiagnosticVector) == InterruptStatus::Success;
		CpuInterruptState afterDisabledScope{};
		const BOOLEAN disabledStateCaptured = CpuArchitecture::SaveAndDisableInterrupts(&afterDisabledScope) ==
			CpuArchitectureStatus::Success;
		remainedDisabled = disabledStateCaptured && !InterruptsWereEnabled(afterDisabledScope);
		if (disabledStateCaptured)
			CpuArchitecture::RestoreInterrupts(afterDisabledScope);
		CpuArchitecture::RestoreInterrupts(outerState);
	}
	else if (outerStateSaved)
	{
		CpuArchitecture::RestoreInterrupts(outerState);
	}

	if (initialStateSaved)
		CpuArchitecture::RestoreInterrupts(originalState);
	const BOOLEAN passed = registrationStatus == InterruptStatus::Success &&
		enabledStateRestored && dispatchSucceeded && unregistered && remainedDisabled;
	KTest::WriteResult(console, u8"IRQ-safe handler registry preserves prior interrupt state",
		registrationStatus == InterruptStatus::Success && enabledStateRestored && dispatchSucceeded
		? u8"PASS" : u8"FAIL");
	KTest::WriteResult(console, u8"IRQ-safe handler registry preserves disabled interrupt state",
		unregistered && remainedDisabled ? u8"PASS" : u8"FAIL");
	return passed;
}
}
#endif
