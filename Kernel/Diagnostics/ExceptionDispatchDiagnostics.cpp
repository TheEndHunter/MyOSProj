#include "ExceptionDispatchDiagnostics.h"

#if defined(_DEBUG) && (defined(KERNEL_ARCH_X64) || defined(KERNEL_ARCH_ARM64))
#include <KTest/KTest.h>
#include <System/Architecture/CpuArchitecture.h>
#include <System/Boot/AcpiMadt.h>
#include <System/Interrupts/ExceptionDispatcher.h>
#include <System/Interrupts/InterruptArchitecture.h>
#include <System/Interrupts/InterruptDispatcher.h>
#include <System/Processes/SyscallDispatcher.h>
#include <System/Synchronization/Preemption.h>
#include <System/Time/KernelClock.h>
#if defined(_DEBUG) && defined(KERNEL_ARCH_X64)
#include <intrin.h>
#include <System/Interrupts/KernelPanic.h>
#endif

namespace Kernel::System::Diagnostics
{
namespace
{
	void ExceptionDispatchDiagnosticHandler(UINTN, VOID_PTR, VOID_PTR)
	{}

	BOOLEAN CombineRtcDeliveryDiagnosticResult(BOOLEAN diagnosticsPassed, BOOLEAN rtcDeliveryPassed)
	{
		return diagnosticsPassed && rtcDeliveryPassed;
	}

	void WriteAcpiDiagnosticLittleEndian16(UINT8* target, UINT16 value)
	{
		target[0] = static_cast<UINT8>(value);
		target[1] = static_cast<UINT8>(value >> 8);
	}

	void WriteAcpiDiagnosticLittleEndian32(UINT8* target, UINT32 value)
	{
		for (UINTN index = 0; index < 4; ++index)
			target[index] = static_cast<UINT8>(value >> (index * 8));
	}

	void WriteAcpiDiagnosticLittleEndian64(UINT8* target, UINT64 value)
	{
		for (UINTN index = 0; index < 8; ++index)
			target[index] = static_cast<UINT8>(value >> (index * 8));
	}

	void SetAcpiDiagnosticChecksum(UINT8* bytes, UINTN length, UINTN checksumOffset)
	{
		bytes[checksumOffset] = 0;
		UINT8 checksum = 0;
		for (UINTN index = 0; index < length; ++index)
			checksum = static_cast<UINT8>(checksum + bytes[index]);
		bytes[checksumOffset] = static_cast<UINT8>(0 - checksum);
	}

	void BuildAcpiFadtDiagnosticFixture(Kernel::System::Boot::BootInformation* bootInformation,
		Kernel::System::Boot::MemoryRegion* region, UINT8* bytes, UINT8 fadtRevision,
		UINT32 fadtLength, BOOLEAN cmosRtcNotPresent)
	{
		for (UINTN index = 0; index < 4096; ++index)
			bytes[index] = 0;

		constexpr UINTN RsdpOffset = 0;
		constexpr UINTN XsdtOffset = 64;
		constexpr UINTN FadtOffset = 128;
		constexpr UINT32 RsdpLength = 36;
		constexpr UINT32 XsdtLength = 44;
		const UINT64 xsdtAddress = static_cast<UINT64>(reinterpret_cast<UINTN>(bytes + XsdtOffset));
		const UINT64 fadtAddress = static_cast<UINT64>(reinterpret_cast<UINTN>(bytes + FadtOffset));

		const UINT8 rsdpSignature[] = { 'R', 'S', 'D', ' ', 'P', 'T', 'R', ' ' };
		for (UINTN index = 0; index < sizeof(rsdpSignature); ++index)
			bytes[RsdpOffset + index] = rsdpSignature[index];
		bytes[RsdpOffset + 15] = 2;
		WriteAcpiDiagnosticLittleEndian32(bytes + RsdpOffset + 20, RsdpLength);
		WriteAcpiDiagnosticLittleEndian64(bytes + RsdpOffset + 24, xsdtAddress);
		SetAcpiDiagnosticChecksum(bytes + RsdpOffset, 20, 8);
		SetAcpiDiagnosticChecksum(bytes + RsdpOffset, RsdpLength, 32);

		bytes[XsdtOffset] = 'X';
		bytes[XsdtOffset + 1] = 'S';
		bytes[XsdtOffset + 2] = 'D';
		bytes[XsdtOffset + 3] = 'T';
		WriteAcpiDiagnosticLittleEndian32(bytes + XsdtOffset + 4, XsdtLength);
		WriteAcpiDiagnosticLittleEndian64(bytes + XsdtOffset + 36, fadtAddress);
		SetAcpiDiagnosticChecksum(bytes + XsdtOffset, XsdtLength, 9);

		bytes[FadtOffset] = 'F';
		bytes[FadtOffset + 1] = 'A';
		bytes[FadtOffset + 2] = 'C';
		bytes[FadtOffset + 3] = 'P';
		WriteAcpiDiagnosticLittleEndian32(bytes + FadtOffset + 4, fadtLength);
		bytes[FadtOffset + 8] = fadtRevision;
		if (fadtLength >= 111)
			WriteAcpiDiagnosticLittleEndian16(bytes + FadtOffset + 109,
				cmosRtcNotPresent ? 1u << 5 : 0);
		SetAcpiDiagnosticChecksum(bytes + FadtOffset, fadtLength, 9);

		*region = {};
		region->BaseAddress = static_cast<UINT64>(reinterpret_cast<UINTN>(bytes));
		region->PageCount = 1;
		region->Type = Kernel::System::Boot::MemoryRegionType::AcpiTables;
		*bootInformation = {};
		bootInformation->MemoryMapAddress = static_cast<UINT64>(reinterpret_cast<UINTN>(region));
		bootInformation->MemoryRegionCount = 1;
		bootInformation->AcpiRootPointer = static_cast<UINT64>(reinterpret_cast<UINTN>(bytes));
	}

	BOOLEAN VerifyAcpiFadtCmosRtcPresenceDiagnostics()
	{
		alignas(4096) static UINT8 fixtureBytes[4096]{};
		static Kernel::System::Boot::MemoryRegion region{};
		static Kernel::System::Boot::BootInformation bootInformation{};
		BOOLEAN cmosRtcPresent = FALSE;
		using Kernel::System::Boot::AcpiMadtStatus;
		using Kernel::System::Boot::FindAcpiFadtCmosRtcPresence;

		BuildAcpiFadtDiagnosticFixture(&bootInformation, &region, fixtureBytes, 2, 116, FALSE);
		if (FindAcpiFadtCmosRtcPresence(&bootInformation, &cmosRtcPresent) !=
			AcpiMadtStatus::Success || !cmosRtcPresent)
			return FALSE;

		BuildAcpiFadtDiagnosticFixture(&bootInformation, &region, fixtureBytes, 2, 116, TRUE);
		if (FindAcpiFadtCmosRtcPresence(&bootInformation, &cmosRtcPresent) !=
			AcpiMadtStatus::Success || cmosRtcPresent)
			return FALSE;

		BuildAcpiFadtDiagnosticFixture(&bootInformation, &region, fixtureBytes, 1, 116, FALSE);
		if (FindAcpiFadtCmosRtcPresence(&bootInformation, &cmosRtcPresent) !=
			AcpiMadtStatus::UnsupportedRevision)
			return FALSE;

		BuildAcpiFadtDiagnosticFixture(&bootInformation, &region, fixtureBytes, 2, 110, FALSE);
		if (FindAcpiFadtCmosRtcPresence(&bootInformation, &cmosRtcPresent) !=
			AcpiMadtStatus::InvalidTable)
			return FALSE;

		BuildAcpiFadtDiagnosticFixture(&bootInformation, &region, fixtureBytes, 2, 116, FALSE);
		fixtureBytes[128 + 10] ^= 1;
		return FindAcpiFadtCmosRtcPresence(&bootInformation, &cmosRtcPresent) ==
			AcpiMadtStatus::InvalidTable;
	}

#if defined(_DEBUG) && defined(KERNEL_ARCH_X64)
	using Kernel::System::Architecture::CpuInterruptState;
	constexpr UINT16 RtcIndexPort = 0x70;
	constexpr UINT16 RtcDataPort = 0x71;
	constexpr UINT8 RtcRegisterA = 0x0A;
	constexpr UINT8 RtcRegisterB = 0x0B;
	constexpr UINT8 RtcRegisterC = 0x0C;
	constexpr UINT8 RtcPeriodicInterruptEnable = 1u << 6;
	constexpr UINT8 RtcPeriodicFlag = 1u << 6;
	constexpr UINT8 CmosNmiDisableBit = 1u << 7;
	constexpr UINTN CmosLockAttemptLimit = 4096;
	volatile long CmosAccessLock = 0;

	struct CmosAccessState
	{
		const void* Owner = nullptr;
		UINT8 SelectedIndex = 0;
		BOOLEAN IndexKnown = FALSE;
		BOOLEAN NmiEnabled = FALSE;
		BOOLEAN Initialized = FALSE;
	};

	CmosAccessState CmosState{};

	struct RtcInterruptDiagnosticState
	{
		volatile UINT32 InvocationCount = 0;
		volatile UINT32 ObservedVector = 0xFFFFFFFF;
		volatile UINT32 StatusC = 0;
		volatile UINT32 AccessFailed = 0;
		UINT32 ExpectedHardwareId = 0;
		UINT32 RegisteredVector = 0xFFFFFFFF;
		UINT8 PreviousRegisterB = 0;
		BOOLEAN HandlerRegistered = FALSE;
		BOOLEAN CmosSessionAcquired = FALSE;
		BOOLEAN CleanupPending = FALSE;
	};

	BOOLEAN AcquireCmosAccessLock(CpuInterruptState* interruptState)
	{
		using namespace Kernel::System::Architecture;
		if (interruptState == nullptr || CpuArchitecture::SaveAndDisableInterrupts(interruptState) !=
			CpuArchitectureStatus::Success)
			return FALSE;
		Kernel::System::Synchronization::Preemption::Disable();
		for (UINTN attempt = 0; attempt < CmosLockAttemptLimit; ++attempt)
		{
			if (Kernel::System::Synchronization::Preemption::Exchange(&CmosAccessLock, 1) == 0)
				return TRUE;
			Kernel::System::Synchronization::Preemption::CpuRelax();
		}
		Kernel::System::Synchronization::Preemption::Enable();
		CpuArchitecture::RestoreInterrupts(*interruptState);
		return FALSE;
	}

	BOOLEAN ReleaseCmosAccessLock(const CpuInterruptState& interruptState)
	{
		Kernel::System::Synchronization::Preemption::Store(&CmosAccessLock, 0);
		Kernel::System::Synchronization::Preemption::Enable();
		return Kernel::System::Architecture::CpuArchitecture::RestoreInterrupts(interruptState) ==
			Kernel::System::Architecture::CpuArchitectureStatus::Success;
	}

	void SelectCmosRegister(UINT8 registerIndex)
	{
		const UINT8 nmiMask = CmosState.NmiEnabled ? 0 : CmosNmiDisableBit;
		__outbyte(RtcIndexPort, static_cast<UINT8>((registerIndex & 0x7F) | nmiMask));
		CmosState.SelectedIndex = registerIndex;
		CmosState.IndexKnown = TRUE;
	}

	BOOLEAN BeginCmosAccessSession(const void* owner, BOOLEAN* sessionAcquired)
	{
		using namespace Kernel::System::Architecture;
		if (owner == nullptr || sessionAcquired == nullptr)
			return FALSE;
		*sessionAcquired = FALSE;
		CpuInterruptState interruptState{};
		if (!AcquireCmosAccessLock(&interruptState))
			return FALSE;

		BOOLEAN accepted = CmosState.Owner == nullptr;
		if (accepted)
		{
			if (!CmosState.Initialized)
			{
				__outbyte(RtcIndexPort, RtcRegisterB);
				CmosState.SelectedIndex = RtcRegisterB;
				CmosState.IndexKnown = TRUE;
				CmosState.NmiEnabled = TRUE;
				CmosState.Initialized = TRUE;
			}
			accepted = CmosState.IndexKnown && CmosState.NmiEnabled;
			if (accepted)
			{
				CmosState.Owner = owner;
				*sessionAcquired = TRUE;
			}
		}

		const BOOLEAN interruptsRestored = ReleaseCmosAccessLock(interruptState);
		return accepted && interruptsRestored;
	}

	BOOLEAN EndCmosAccessSession(const void* owner)
	{
		if (owner == nullptr)
			return FALSE;
		CpuInterruptState interruptState{};
		if (!AcquireCmosAccessLock(&interruptState))
			return FALSE;
		const BOOLEAN released = CmosState.Owner == owner;
		if (released)
			CmosState.Owner = nullptr;
		const BOOLEAN interruptsRestored = ReleaseCmosAccessLock(interruptState);
		return released && interruptsRestored;
	}

	BOOLEAN ReadRtcRegister(const void* owner, UINT8 registerIndex, UINT8* value)
	{
		if (owner == nullptr || value == nullptr || registerIndex > 0x7F)
			return FALSE;
		CpuInterruptState interruptState{};
		if (!AcquireCmosAccessLock(&interruptState))
			return FALSE;
		BOOLEAN read = CmosState.Owner == owner && CmosState.Initialized &&
			CmosState.IndexKnown && CmosState.NmiEnabled;
		if (read)
		{
			const UINT8 previousIndex = CmosState.SelectedIndex;
			SelectCmosRegister(registerIndex);
			*value = __inbyte(RtcDataPort);
			SelectCmosRegister(previousIndex);
			read = CmosState.SelectedIndex == previousIndex;
		}
		const BOOLEAN interruptsRestored = ReleaseCmosAccessLock(interruptState);
		return read && interruptsRestored;
	}

	BOOLEAN WriteRtcRegister(const void* owner, UINT8 registerIndex, UINT8 value)
	{
		if (owner == nullptr || (registerIndex != RtcRegisterA && registerIndex != RtcRegisterB))
			return FALSE;
		CpuInterruptState interruptState{};
		if (!AcquireCmosAccessLock(&interruptState))
			return FALSE;
		BOOLEAN written = CmosState.Owner == owner && CmosState.Initialized &&
			CmosState.IndexKnown && CmosState.NmiEnabled;
		if (written)
		{
			const UINT8 previousIndex = CmosState.SelectedIndex;
			SelectCmosRegister(registerIndex);
			const UINT8 writableMask = registerIndex == RtcRegisterA ? 0x7F : 0xFF;
			const UINT8 writableValue = value & writableMask;
			__outbyte(RtcDataPort, writableValue);
			const UINT8 observedValue = __inbyte(RtcDataPort);
			SelectCmosRegister(previousIndex);
			written = (observedValue & writableMask) == writableValue &&
				CmosState.SelectedIndex == previousIndex;
		}
		const BOOLEAN interruptsRestored = ReleaseCmosAccessLock(interruptState);
		return written && interruptsRestored;
	}

	void RtcPeriodicInterruptHandler(UINTN vector, VOID_PTR, VOID_PTR context)
	{
		auto* state = static_cast<RtcInterruptDiagnosticState*>(context);
		if (state == nullptr)
			return;
		UINT8 statusC = 0;
		if (ReadRtcRegister(state, RtcRegisterC, &statusC))
			state->StatusC = statusC;
		else
			state->AccessFailed = 1;
		state->ObservedVector = static_cast<UINT32>(vector);
		if ((statusC & RtcPeriodicFlag) != 0)
			state->InvocationCount = state->InvocationCount + 1;
		if (!WriteRtcRegister(state, RtcRegisterB,
			static_cast<UINT8>(state->PreviousRegisterB & ~RtcPeriodicInterruptEnable)))
			state->AccessFailed = 1;
	}

	BOOLEAN PrepareRtcInterruptCompletion(UINT32 hardwareId, VOID_PTR context)
	{
		const auto* state = static_cast<const RtcInterruptDiagnosticState*>(context);
		return state != nullptr && hardwareId == state->ExpectedHardwareId &&
			(state->StatusC & RtcPeriodicFlag) != 0;
	}

	BOOLEAN RunX64RtcIoApicDeliveryDiagnostic(Console& console,
		const Kernel::System::Boot::BootInformation* bootInformation)
	{
		using namespace Kernel::System::Architecture;
		using namespace Kernel::System::Interrupts;
		using Kernel::System::Boot::AcpiMadtStatus;
		constexpr UINT8 RtcLegacyIrq = 8;
		constexpr UINT64 DiagnosticDeviceOwner = 0x5345523037525443ull;
		constexpr UINT8 TestRate = 0x0F;
		static RtcInterruptDiagnosticState state{};
		if (state.HandlerRegistered || state.CleanupPending)
			return FALSE;
		state.InvocationCount = 0;
		state.ObservedVector = 0xFFFFFFFF;
		state.StatusC = 0;
		state.AccessFailed = 0;
		state.ExpectedHardwareId = 0;
		state.RegisteredVector = 0xFFFFFFFF;
		state.PreviousRegisterB = 0;
		state.CmosSessionAcquired = FALSE;

		UINT32 failureStage = 0;
		UINT32 hardwareId = 0;
		InterruptTriggerMode trigger = InterruptTriggerMode::Edge;
		InterruptPolarity polarity = InterruptPolarity::ActiveHigh;
		X64IoApicInterruptSourceState previousRoute{};
		UINT8 previousRegisterA = 0;
		UINT8 previousRegisterB = 0;
		BOOLEAN cmosRtcDeclaredPresent = FALSE;
		BOOLEAN routeCaptured = FALSE;
		BOOLEAN rtcStateCaptured = FALSE;
		BOOLEAN rtcReadAPassed = FALSE;
		BOOLEAN rtcReadBPassed = FALSE;
		BOOLEAN registered = FALSE;
		BOOLEAN routeConfigurationAttempted = FALSE;
		BOOLEAN routeConfigured = FALSE;
		BOOLEAN routeUnmaskAttempted = FALSE;
		BOOLEAN routeUnmasked = FALSE;
		BOOLEAN rtcConfigurationChanged = FALSE;
		BOOLEAN rtcPeriodicDisabled = FALSE;
		BOOLEAN routeQuiesced = TRUE;
		BOOLEAN delivered = FALSE;
		BOOLEAN cleanupPassed = TRUE;
		const AcpiMadtStatus fadtStatus = Kernel::System::Boot::FindAcpiFadtCmosRtcPresence(
			bootInformation, &cmosRtcDeclaredPresent);
		InterruptStatus registrationStatus = InterruptStatus::InvalidParameters;
		InterruptStatus unregisterStatus = InterruptStatus::Success;
		InterruptArchitectureStatus configureStatus = InterruptArchitectureStatus::InvalidParameters;
		InterruptArchitectureStatus unmaskStatus = InterruptArchitectureStatus::InvalidParameters;
		InterruptArchitectureStatus maskStatus = InterruptArchitectureStatus::Success;
		InterruptArchitectureStatus routeRestoreStatus = InterruptArchitectureStatus::Success;

		if (fadtStatus != AcpiMadtStatus::Success || !cmosRtcDeclaredPresent)
			failureStage = 3;

		if (failureStage == 0 && InterruptArchitecture::ResolveLegacyInterruptSource(RtcLegacyIrq,
			&hardwareId, &trigger, &polarity) != InterruptArchitectureStatus::Success)
			failureStage = 1;
		else if (failureStage == 0)
		{
			const auto captureStatus = InterruptArchitecture::
				CaptureX64IoApicInterruptSourceStateForTesting(hardwareId, &previousRoute);
			routeCaptured = captureStatus == InterruptArchitectureStatus::Success;
			if (!routeCaptured)
				failureStage = 2;
		}

		if (failureStage == 0)
		{
			const BOOLEAN sessionReady = BeginCmosAccessSession(&state, &state.CmosSessionAcquired);
			if (!sessionReady || !state.CmosSessionAcquired)
				failureStage = 3;
		}

		if (failureStage == 0)
		{
			rtcReadAPassed = ReadRtcRegister(&state, RtcRegisterA, &previousRegisterA);
			rtcReadBPassed = ReadRtcRegister(&state, RtcRegisterB, &previousRegisterB);
			rtcStateCaptured = rtcReadAPassed && rtcReadBPassed && previousRegisterA != 0xFF &&
				previousRegisterB != 0xFF;
			if (!rtcStateCaptured || (previousRegisterB & 0x70) != 0)
				failureStage = 3;
		}

		if (failureStage == 0)
		{
			state.ExpectedHardwareId = hardwareId;
			state.PreviousRegisterB = previousRegisterB;
			InterruptSourceDescriptor source{};
			source.Controller = InterruptArchitecture::GetControllerType();
			source.HardwareId = hardwareId;
			source.Trigger = trigger;
			source.Polarity = polarity;
			source.Maskable = TRUE;
			source.AffinityMask = 1;
			source.DeviceOwner = DiagnosticDeviceOwner;
			source.Delivery = InterruptDeliveryType::IoApicGsi;
			if (trigger == InterruptTriggerMode::Level)
			{
				source.PrepareCompletion = &PrepareRtcInterruptCompletion;
				source.CompletionContext = &state;
			}
			registrationStatus = InterruptDispatcher::RegisterSourceHandler(
				&source, &RtcPeriodicInterruptHandler, &state);
			registered = registrationStatus == InterruptStatus::Success;
			state.HandlerRegistered = registered;
			if (!registered)
				failureStage = 4;
			else
			{
				state.RegisteredVector = source.Vector;
				routeConfigurationAttempted = TRUE;
				configureStatus = InterruptArchitecture::ConfigureInterruptSource(source);
				routeConfigured = configureStatus == InterruptArchitectureStatus::Success;
				if (!routeConfigured)
					failureStage = 5;
			}
			if (routeConfigured)
			{
				routeUnmaskAttempted = TRUE;
				unmaskStatus = InterruptArchitecture::UnmaskInterruptSource(hardwareId);
				routeUnmasked = unmaskStatus == InterruptArchitectureStatus::Success;
				if (!routeUnmasked)
					failureStage = 6;
			}
		}

		if (failureStage == 0)
		{
			UINT8 ignoredStatusC = 0;
			const BOOLEAN drained = ReadRtcRegister(&state, RtcRegisterC, &ignoredStatusC);
			rtcConfigurationChanged = TRUE;
			const BOOLEAN rateSet = WriteRtcRegister(&state, RtcRegisterA,
				static_cast<UINT8>((previousRegisterA & 0xF0) | TestRate));
			const BOOLEAN periodicEnabled = WriteRtcRegister(&state, RtcRegisterB,
				static_cast<UINT8>(previousRegisterB | RtcPeriodicInterruptEnable));
			if (!drained || !rateSet || !periodicEnabled)
				failureStage = 7;
		}

		if (failureStage == 0)
		{
			Kernel::System::Time::MonotonicClockReading startReading{};
			if (Kernel::System::Time::KernelClock::ReadMonotonicClock(&startReading) !=
				Kernel::System::Time::MonotonicClockStatus::Success ||
				startReading.FrequencyHz == 0 ||
				startReading.FrequencyHz > ~static_cast<UINT64>(0) / 3 ||
				startReading.Ticks > ~static_cast<UINT64>(0) - startReading.FrequencyHz * 3)
				failureStage = 8;
			else
			{
				const UINT64 deadline = startReading.Ticks + startReading.FrequencyHz * 3;
				UINT64 currentTicks = startReading.Ticks;
				UINTN pollCount = 0;
				constexpr UINTN PollLimit = 10000000;
				while (state.InvocationCount == 0 && currentTicks < deadline &&
					pollCount < PollLimit &&
					Kernel::System::Time::KernelClock::ReadMonotonicTicks(&currentTicks) ==
					Kernel::System::Time::MonotonicClockStatus::Success)
				{
					++pollCount;
				}
				delivered = state.InvocationCount == 1 && state.AccessFailed == 0 &&
					state.ObservedVector == state.RegisteredVector &&
					(state.StatusC & RtcPeriodicFlag) != 0;
				if (!delivered)
					failureStage = 9;
			}
		}

		if (routeConfigurationAttempted || routeUnmaskAttempted)
		{
			maskStatus = InterruptArchitecture::MaskInterruptSource(hardwareId);
			routeQuiesced = maskStatus == InterruptArchitectureStatus::Success;
			cleanupPassed = routeQuiesced && cleanupPassed;
		}
		if (rtcStateCaptured && (previousRegisterB & 0x70) == 0 && rtcConfigurationChanged)
		{
			rtcPeriodicDisabled = WriteRtcRegister(&state, RtcRegisterB,
				static_cast<UINT8>(previousRegisterB & ~RtcPeriodicInterruptEnable));
			cleanupPassed = rtcPeriodicDisabled && cleanupPassed;
			UINT8 ignoredStatusC = 0;
			cleanupPassed = ReadRtcRegister(&state, RtcRegisterC, &ignoredStatusC) && cleanupPassed;
		}
		if (registered)
		{
			unregisterStatus = routeQuiesced && state.RegisteredVector < InterruptDispatcher::VectorCount
				? InterruptDispatcher::UnregisterHandler(state.RegisteredVector)
				: InterruptStatus::SourceMaskFailed;
			cleanupPassed = unregisterStatus == InterruptStatus::Success && cleanupPassed;
			if (unregisterStatus == InterruptStatus::Success)
				state.HandlerRegistered = FALSE;
		}
		if (routeCaptured && routeConfigurationAttempted && routeQuiesced &&
			unregisterStatus == InterruptStatus::Success)
		{
			routeRestoreStatus = InterruptArchitecture::
				RestoreX64IoApicInterruptSourceStateForTesting(previousRoute);
			cleanupPassed = routeRestoreStatus == InterruptArchitectureStatus::Success && cleanupPassed;
		}
		if (rtcStateCaptured && rtcConfigurationChanged && !state.HandlerRegistered)
		{
			cleanupPassed = WriteRtcRegister(&state, RtcRegisterA, previousRegisterA) && cleanupPassed;
			cleanupPassed = WriteRtcRegister(&state, RtcRegisterB, previousRegisterB) && cleanupPassed;
		}
		if (!routeQuiesced && rtcConfigurationChanged && !rtcPeriodicDisabled)
			PanicUnhandledInterrupt(state.RegisteredVector);

		const BOOLEAN routeRestored = !routeConfigurationAttempted ||
			routeRestoreStatus == InterruptArchitectureStatus::Success;
		if (state.CmosSessionAcquired && !state.HandlerRegistered && routeQuiesced && routeRestored &&
			cleanupPassed)
		{
			const BOOLEAN sessionEnded = EndCmosAccessSession(&state);
			cleanupPassed = sessionEnded && cleanupPassed;
			state.CmosSessionAcquired = !sessionEnded;
			state.CleanupPending = !sessionEnded;
		}
		else
			state.CleanupPending = state.CmosSessionAcquired;

		const BOOLEAN passed = failureStage == 0 && delivered && cleanupPassed;
		if (!passed)
		{
			KTest::WriteDiagnosticText(console,
				u8"x64 RTC IRQ8 stage/register/configure/unmask/mask/unregister/restore:");
			KTest::WriteDiagnosticHex64(console, failureStage);
			KTest::WriteDiagnosticHex64(console, static_cast<UINT64>(registrationStatus));
			KTest::WriteDiagnosticHex64(console, static_cast<UINT64>(configureStatus));
			KTest::WriteDiagnosticHex64(console, static_cast<UINT64>(unmaskStatus));
			KTest::WriteDiagnosticHex64(console, static_cast<UINT64>(maskStatus));
			KTest::WriteDiagnosticHex64(console, static_cast<UINT64>(unregisterStatus));
			KTest::WriteDiagnosticHex64(console, static_cast<UINT64>(routeRestoreStatus));
			KTest::WriteDiagnosticHex64(console, state.InvocationCount);
			KTest::WriteDiagnosticHex64(console, state.StatusC);
			KTest::WriteDiagnosticHex64(console, cleanupPassed);
			KTest::WriteDiagnosticText(console, u8"x64 RTC FADT status/presence/session/A/B:");
			KTest::WriteDiagnosticHex64(console, static_cast<UINT64>(fadtStatus));
			KTest::WriteDiagnosticHex64(console, cmosRtcDeclaredPresent);
			KTest::WriteDiagnosticHex64(console, state.CmosSessionAcquired);
			KTest::WriteDiagnosticHex64(console, rtcReadAPassed);
			KTest::WriteDiagnosticHex64(console, previousRegisterA);
			KTest::WriteDiagnosticHex64(console, rtcReadBPassed);
			KTest::WriteDiagnosticHex64(console, previousRegisterB);
		}
		return passed;
	}
#endif

	struct FakeInterruptControllerState
	{
		UINT8 Operations[4]{};
		UINTN OperationCount = 0;
		Kernel::System::Interrupts::InterruptArchitectureStatus MaskStatus =
			Kernel::System::Interrupts::InterruptArchitectureStatus::Success;
		Kernel::System::Interrupts::InterruptArchitectureStatus CompleteStatus =
			Kernel::System::Interrupts::InterruptArchitectureStatus::Success;
		UINT32 ReadPendingCount = 0;
		UINT32 MaskCount = 0;
		UINT32 CompleteCount = 0;
		UINT32 ExpectedHardwareId = 0;
		UINT32 ExpectedAcknowledgeToken = 0;
		BOOLEAN CallsValid = TRUE;
	};

	enum class FakeInterruptOperation : UINT8
	{
		ReadPending = 1,
		Mask = 2,
		Complete = 3
	};

	void RecordFakeInterruptOperation(FakeInterruptControllerState& state,
		FakeInterruptOperation operation)
	{
		if (state.OperationCount < sizeof(state.Operations))
			state.Operations[state.OperationCount++] = static_cast<UINT8>(operation);
		else
			state.CallsValid = FALSE;
	}

	Kernel::System::Interrupts::InterruptArchitectureStatus FakeReadPendingInterrupt(
		UINT32* hardwareId, UINT32* acknowledgeToken, VOID_PTR context)
	{
		auto& state = *static_cast<FakeInterruptControllerState*>(context);
		RecordFakeInterruptOperation(state, FakeInterruptOperation::ReadPending);
		++state.ReadPendingCount;
		*hardwareId = state.ExpectedHardwareId;
		*acknowledgeToken = state.ExpectedAcknowledgeToken;
		return Kernel::System::Interrupts::InterruptArchitectureStatus::Success;
	}

	Kernel::System::Interrupts::InterruptArchitectureStatus FakeMaskInterruptSource(
		UINT32 hardwareId, VOID_PTR context)
	{
		auto& state = *static_cast<FakeInterruptControllerState*>(context);
		RecordFakeInterruptOperation(state, FakeInterruptOperation::Mask);
		++state.MaskCount;
		state.CallsValid = state.CallsValid && hardwareId == state.ExpectedHardwareId;
		return state.MaskStatus;
	}

	Kernel::System::Interrupts::InterruptArchitectureStatus FakeCompleteInterrupt(
		UINT32 hardwareId, UINT32 acknowledgeToken, VOID_PTR context)
	{
		auto& state = *static_cast<FakeInterruptControllerState*>(context);
		RecordFakeInterruptOperation(state, FakeInterruptOperation::Complete);
		++state.CompleteCount;
		state.CallsValid = state.CallsValid && hardwareId == state.ExpectedHardwareId &&
			acknowledgeToken == state.ExpectedAcknowledgeToken;
		return state.CompleteStatus;
	}

	BOOLEAN VerifyFakeCompletionCase(
		const Kernel::System::Interrupts::InterruptSourceDescriptor* source,
		BOOLEAN sourceKnown, BOOLEAN handlerSucceeded, BOOLEAN sourceCleared, BOOLEAN spurious,
		BOOLEAN readPending, Kernel::System::Interrupts::InterruptArchitectureStatus maskStatus,
		Kernel::System::Interrupts::InterruptArchitectureStatus expectedStatus,
		const UINT8* expectedOperations, UINTN expectedOperationCount,
		UINT32 expectedReads, UINT32 expectedMasks, UINT32 expectedCompletions)
	{
		using namespace Kernel::System::Interrupts;
		FakeInterruptControllerState state{};
		state.ExpectedHardwareId = sourceKnown && source != nullptr ? source->HardwareId : 0xA5700001;
		state.ExpectedAcknowledgeToken = 0x51A7;
		state.MaskStatus = maskStatus;
		InterruptControllerOperations operations{};
		operations.Mask = &FakeMaskInterruptSource;
		operations.Acknowledge = &FakeReadPendingInterrupt;
		operations.Complete = &FakeCompleteInterrupt;
		operations.Context = &state;
		UINT32 hardwareId = state.ExpectedHardwareId;
		UINT32 acknowledgeToken = state.ExpectedAcknowledgeToken;
		if (readPending && operations.Acknowledge(&hardwareId, &acknowledgeToken,
			operations.Context) != InterruptArchitectureStatus::Success)
			return FALSE;
		const InterruptCompletionPlan plan = BuildInterruptCompletionPlan(
			source, sourceKnown, handlerSucceeded, sourceCleared, spurious);
		const auto status = ApplyInterruptCompletionPlan(plan, hardwareId,
			acknowledgeToken, operations);
		if (status != expectedStatus)
			return FALSE;
		if (state.OperationCount != expectedOperationCount)
			return FALSE;
		for (UINTN index = 0; index < expectedOperationCount; ++index)
			if (state.Operations[index] != expectedOperations[index])
				return FALSE;
		return state.CallsValid && state.ReadPendingCount == expectedReads &&
			state.MaskCount == expectedMasks && state.CompleteCount == expectedCompletions;
	}

	BOOLEAN RunInterruptSourceDiagnostics()
	{
		using namespace Kernel::System::Interrupts;
		const InterruptControllerType controller = InterruptArchitecture::GetControllerType();
		if (controller == InterruptControllerType::Unknown)
			return FALSE;
		const BOOLEAN isGicController = controller == InterruptControllerType::ArmGicV2 ||
			controller == InterruptControllerType::ArmGicV3 ||
			controller == InterruptControllerType::ArmGicV3_1 ||
			controller == InterruptControllerType::ArmGicV4 ||
			controller == InterruptControllerType::ArmGicV5;
		const InterruptDeliveryType diagnosticDelivery = isGicController
			? InterruptDeliveryType::GicSpi : InterruptDeliveryType::Msi;
		const UINT32 diagnosticHardwareBase = isGicController ? 48u : 0xA5700000u;

		InterruptSourceDescriptor edgeSource{};
		edgeSource.Controller = controller;
		edgeSource.HardwareId = diagnosticHardwareBase + 1;
		edgeSource.Trigger = InterruptTriggerMode::Edge;
		edgeSource.Polarity = InterruptPolarity::ActiveHigh;
		edgeSource.Maskable = TRUE;
		edgeSource.AffinityMask = 1;
		edgeSource.DeviceOwner = 0xA57;
		edgeSource.Delivery = diagnosticDelivery;

		const InterruptStatus firstRegistration = InterruptDispatcher::RegisterSourceHandler(
			&edgeSource, &ExceptionDispatchDiagnosticHandler, nullptr);
		BOOLEAN sourceRegistryPassed = firstRegistration == InterruptStatus::Success &&
			edgeSource.Vector >= 32 && edgeSource.Vector < 48 &&
			edgeSource.Vector != edgeSource.HardwareId;
#if defined(KERNEL_ARCH_X64)
		constexpr UINTN reservedVectors[] = { 14, LocalTimerInterruptVector, 0x80, 0xFF };
		for (const UINTN vector : reservedVectors)
			sourceRegistryPassed = sourceRegistryPassed &&
				InterruptDispatcher::RegisterHandler(vector, &ExceptionDispatchDiagnosticHandler,
					nullptr) == InterruptStatus::ReservedVector;
#elif defined(KERNEL_ARCH_ARM64)
		for (UINTN vector = 0; vector < InterruptDispatcher::VectorCount; ++vector)
			if (InterruptArchitecture::IsLocalTimerInterrupt(static_cast<UINT32>(vector)))
				sourceRegistryPassed = sourceRegistryPassed &&
					InterruptDispatcher::RegisterHandler(vector, &ExceptionDispatchDiagnosticHandler,
						nullptr) == InterruptStatus::ReservedVector;
#endif
		UINTN resolvedVector = 0;
		InterruptSourceDescriptor storedSource{};
		sourceRegistryPassed = sourceRegistryPassed &&
			InterruptDispatcher::FindVectorForHardwareSource(edgeSource.HardwareId, &resolvedVector) &&
			resolvedVector == edgeSource.Vector &&
			InterruptDispatcher::GetSourceDescriptor(edgeSource.Vector, &storedSource) &&
			storedSource.DeviceOwner == edgeSource.DeviceOwner &&
			storedSource.HardwareId == edgeSource.HardwareId;
		InterruptSourceDescriptor duplicateSource = edgeSource;
		sourceRegistryPassed = sourceRegistryPassed &&
			InterruptDispatcher::RegisterSourceHandler(&duplicateSource,
				&ExceptionDispatchDiagnosticHandler, nullptr) == InterruptStatus::SourceAlreadyRegistered;

		InterruptSourceDescriptor invalidLevelSource = edgeSource;
		invalidLevelSource.HardwareId = diagnosticHardwareBase + 2;
		invalidLevelSource.Trigger = InterruptTriggerMode::Level;
		sourceRegistryPassed = sourceRegistryPassed &&
			InterruptDispatcher::RegisterSourceHandler(&invalidLevelSource,
				&ExceptionDispatchDiagnosticHandler, nullptr) == InterruptStatus::InvalidParameters;
		if (firstRegistration == InterruptStatus::Success)
			sourceRegistryPassed = InterruptDispatcher::UnregisterHandler(edgeSource.Vector) ==
				InterruptStatus::Success && sourceRegistryPassed;

		InterruptSourceDescriptor allocatedSources[16]{};
		UINTN allocatedCount = 0;
		for (UINTN index = 0; index < 16; ++index)
		{
			auto& source = allocatedSources[index];
			source.Controller = controller;
			source.HardwareId = diagnosticHardwareBase + 0x10 + static_cast<UINT32>(index);
			source.Maskable = TRUE;
			source.AffinityMask = 1;
			source.DeviceOwner = 0xA580 + index;
			source.Delivery = diagnosticDelivery;
			const auto status = InterruptDispatcher::RegisterSourceHandler(&source,
				&ExceptionDispatchDiagnosticHandler, nullptr);
			if (status == InterruptStatus::NoVectorAvailable)
				break;
			if (status != InterruptStatus::Success)
			{
				sourceRegistryPassed = FALSE;
				break;
			}
			for (UINTN previous = 0; previous < allocatedCount; ++previous)
				if (allocatedSources[previous].Vector == source.Vector)
					sourceRegistryPassed = FALSE;
			++allocatedCount;
		}
		InterruptSourceDescriptor exhaustedSource = edgeSource;
		exhaustedSource.HardwareId = diagnosticHardwareBase + 0x21;
		sourceRegistryPassed = sourceRegistryPassed && allocatedCount != 0 &&
			InterruptDispatcher::RegisterSourceHandler(&exhaustedSource,
				&ExceptionDispatchDiagnosticHandler, nullptr) == InterruptStatus::NoVectorAvailable;
		for (UINTN index = 0; index < allocatedCount; ++index)
			sourceRegistryPassed = InterruptDispatcher::UnregisterHandler(allocatedSources[index].Vector) ==
				InterruptStatus::Success && sourceRegistryPassed;
		InterruptSourceDescriptor reusedSource = edgeSource;
		reusedSource.HardwareId = diagnosticHardwareBase + 0x22;
		const auto reuseStatus = InterruptDispatcher::RegisterSourceHandler(&reusedSource,
			&ExceptionDispatchDiagnosticHandler, nullptr);
		sourceRegistryPassed = sourceRegistryPassed && reuseStatus == InterruptStatus::Success &&
			reusedSource.Vector >= 32 && reusedSource.Vector < 48;
		if (reuseStatus == InterruptStatus::Success)
			sourceRegistryPassed = InterruptDispatcher::UnregisterHandler(reusedSource.Vector) ==
				InterruptStatus::Success && sourceRegistryPassed;
		InterruptSourceDescriptor unsupportedDestination = edgeSource;
		unsupportedDestination.AffinityMask = 2;
		sourceRegistryPassed = sourceRegistryPassed &&
			InterruptDispatcher::RegisterSourceHandler(&unsupportedDestination,
				&ExceptionDispatchDiagnosticHandler, nullptr) == InterruptStatus::UnsupportedArchitecture;

		InterruptSourceDescriptor edgePolicySource{};
		edgePolicySource.HardwareId = 0xA5700001;
		edgePolicySource.Trigger = InterruptTriggerMode::Edge;
		InterruptSourceDescriptor levelPolicySource = edgePolicySource;
		levelPolicySource.HardwareId = 0xA5700002;
		levelPolicySource.Trigger = InterruptTriggerMode::Level;
		constexpr UINT8 edgeOperations[] = {
			static_cast<UINT8>(FakeInterruptOperation::ReadPending),
			static_cast<UINT8>(FakeInterruptOperation::Complete)
		};
		constexpr UINT8 levelFailureOperations[] = {
			static_cast<UINT8>(FakeInterruptOperation::ReadPending),
			static_cast<UINT8>(FakeInterruptOperation::Mask),
			static_cast<UINT8>(FakeInterruptOperation::Complete)
		};
		constexpr UINT8 maskFailureOperations[] = {
			static_cast<UINT8>(FakeInterruptOperation::ReadPending),
			static_cast<UINT8>(FakeInterruptOperation::Mask)
		};
		constexpr UINT8 spuriousOperations[] = {
			static_cast<UINT8>(FakeInterruptOperation::ReadPending)
		};
		const BOOLEAN completionPolicyPassed =
			VerifyFakeCompletionCase(&edgePolicySource, TRUE, TRUE, TRUE, FALSE, TRUE,
				InterruptArchitectureStatus::Success, InterruptArchitectureStatus::Success,
				edgeOperations, 2, 1, 0, 1) &&
			VerifyFakeCompletionCase(&levelPolicySource, TRUE, TRUE, TRUE, FALSE, TRUE,
				InterruptArchitectureStatus::Success, InterruptArchitectureStatus::Success,
				edgeOperations, 2, 1, 0, 1) &&
			VerifyFakeCompletionCase(&levelPolicySource, TRUE, TRUE, FALSE, FALSE, TRUE,
				InterruptArchitectureStatus::Success, InterruptArchitectureStatus::Success,
				levelFailureOperations, 3, 1, 1, 1) &&
			VerifyFakeCompletionCase(nullptr, FALSE, FALSE, FALSE, FALSE, TRUE,
				InterruptArchitectureStatus::Success, InterruptArchitectureStatus::Success,
				levelFailureOperations, 3, 1, 1, 1) &&
			VerifyFakeCompletionCase(&levelPolicySource, TRUE, FALSE, FALSE, FALSE, TRUE,
				InterruptArchitectureStatus::UnsupportedArchitecture,
				InterruptArchitectureStatus::UnsupportedArchitecture,
				maskFailureOperations, 2, 1, 1, 0) &&
			VerifyFakeCompletionCase(nullptr, FALSE, FALSE, FALSE, TRUE, TRUE,
				InterruptArchitectureStatus::Success, InterruptArchitectureStatus::Success,
				spuriousOperations, 1, 1, 0, 0) &&
			VerifyFakeCompletionCase(nullptr, FALSE, FALSE, FALSE, TRUE, FALSE,
				InterruptArchitectureStatus::Success, InterruptArchitectureStatus::Success,
				nullptr, 0, 0, 0, 0);
		return sourceRegistryPassed && completionPolicyPassed;
	}

	BOOLEAN VerifyGicInterruptIdBoundaries()
	{
		constexpr UINT32 validIds[] = { 0, 15, 16, 31, 32, 1019, 1056, 1119, 4096, 5119 };
		constexpr UINT32 invalidIds[] = { 1020, 1023, 1024, 1055, 1120, 4095, 5120, 8191, 8192 };
		for (const UINT32 interruptId : validIds)
			if (!Kernel::System::Interrupts::IsValidGicPhysicalInterruptId(interruptId))
				return FALSE;
		for (const UINT32 interruptId : invalidIds)
			if (Kernel::System::Interrupts::IsValidGicPhysicalInterruptId(interruptId))
				return FALSE;
		return Kernel::System::Interrupts::IsGicSpecialInterruptId(1020) &&
			Kernel::System::Interrupts::IsGicSpecialInterruptId(1023) &&
			!Kernel::System::Interrupts::IsGicSpecialInterruptId(1019) &&
			!Kernel::System::Interrupts::IsGicSpecialInterruptId(1024);
	}

#if defined(KERNEL_ARCH_ARM64)
	BOOLEAN VerifyArm64GicCapabilities()
	{
		using namespace Kernel::System::Interrupts;
		Arm64GicCapabilities capabilities{};
		if (InterruptArchitecture::GetArm64GicCapabilities(&capabilities) !=
			InterruptArchitectureStatus::Success || capabilities.StandardSpiLimitExclusive < 32 ||
			capabilities.StandardSpiLimitExclusive > 1020 ||
			(capabilities.ExtendedPpiAccessible && !capabilities.ExtendedPpiAdvertised) ||
			(capabilities.ExtendedSpiAccessible && !capabilities.ExtendedSpiAdvertised))
			return FALSE;

		if (InterruptArchitecture::GetControllerType() == InterruptControllerType::ArmGicV2)
			return capabilities.ArchitectureRevision == 2 && capabilities.PhysicalPriorityBits == 0 &&
				!capabilities.ExtendedPpiAdvertised && !capabilities.ExtendedSpiAdvertised &&
				!capabilities.SystemRegisterInterfaceEnabled &&
				(capabilities.StandardSpiLimitExclusive <= 48 ||
					InterruptArchitecture::IsInterruptSourceSupported(48) ==
						InterruptArchitectureStatus::Success);

		if (InterruptArchitecture::GetControllerType() != InterruptControllerType::ArmGicV3 ||
			(capabilities.ArchitectureRevision != 3 && capabilities.ArchitectureRevision != 4) ||
			capabilities.PhysicalPriorityBits < 4 || capabilities.PhysicalPriorityBits > 8 ||
			!capabilities.SystemRegisterInterfaceEnabled || !capabilities.NonSecureGroup1Enabled)
			return FALSE;
		if (capabilities.ExtendedPpiAdvertised &&
			capabilities.ExtendedPpiLimitExclusive != 1088 &&
			capabilities.ExtendedPpiLimitExclusive != 1120)
			return FALSE;
		if (!capabilities.ExtendedPpiAdvertised && capabilities.ExtendedPpiLimitExclusive != 0)
			return FALSE;
		if (capabilities.ExtendedSpiAdvertised &&
			(capabilities.ExtendedSpiLimitExclusive < 4128 ||
				capabilities.ExtendedSpiLimitExclusive > 5120 ||
				(capabilities.ExtendedSpiLimitExclusive - 4096) % 32 != 0))
			return FALSE;
		if (!capabilities.ExtendedSpiAdvertised && capabilities.ExtendedSpiLimitExclusive != 0)
			return FALSE;
		if (capabilities.StandardSpiLimitExclusive > 48 &&
			InterruptArchitecture::IsInterruptSourceSupported(48) !=
				InterruptArchitectureStatus::Success)
			return FALSE;
		if (capabilities.ExtendedPpiAdvertised)
		{
			BOOLEAN foundSupportedPpi = FALSE;
			for (UINT32 interruptId = 1056; interruptId < capabilities.ExtendedPpiLimitExclusive;
				++interruptId)
				foundSupportedPpi = foundSupportedPpi ||
					InterruptArchitecture::IsInterruptSourceSupported(interruptId) ==
						InterruptArchitectureStatus::Success;
			if (foundSupportedPpi != capabilities.ExtendedPpiAccessible)
				return FALSE;
		}
		if (capabilities.ExtendedSpiAdvertised)
		{
			BOOLEAN foundSupportedSpi = FALSE;
			for (UINT32 interruptId = 4096; interruptId < capabilities.ExtendedSpiLimitExclusive;
				++interruptId)
				foundSupportedSpi = foundSupportedSpi ||
					InterruptArchitecture::IsInterruptSourceSupported(interruptId) ==
						InterruptArchitectureStatus::Success;
			if (foundSupportedSpi != capabilities.ExtendedSpiAccessible)
				return FALSE;
		}
		return InterruptArchitecture::IsInterruptSourceSupported(1020) ==
			InterruptArchitectureStatus::InvalidParameters &&
			InterruptArchitecture::IsInterruptSourceSupported(1024) ==
			InterruptArchitectureStatus::InvalidParameters;
	}

	struct SelfSgiDiagnosticState
	{
		volatile UINT32 InvocationCount = 0;
		volatile UINT32 ObservedVector = 0xFFFFFFFF;
	};

	void SelfSgiDiagnosticHandler(UINTN vector, VOID_PTR, VOID_PTR context)
	{
		auto* state = static_cast<SelfSgiDiagnosticState*>(context);
		if (state == nullptr)
			return;
		state->ObservedVector = static_cast<UINT32>(vector);
		state->InvocationCount = state->InvocationCount + 1;
	}

	BOOLEAN RunArm64SelfSgiDeliveryDiagnostic(Console& console)
	{
		using namespace Kernel::System::Interrupts;
		constexpr UINT32 DiagnosticSgi = 15;
		UINT32 failureStage = 0;
		UINTN existingVector = 0;
		if (InterruptDispatcher::FindVectorForHardwareSource(DiagnosticSgi, &existingVector))
		{
			failureStage = 1;
			KTest::WriteDiagnosticText(console, u8"ARM64 SGI failure stage:");
			KTest::WriteDiagnosticHex64(console, failureStage);
			return FALSE;
		}

		Arm64GicInterruptSourceState previousState{};
		const auto captureStatus = InterruptArchitecture::CaptureGicInterruptSourceStateForTesting(
			DiagnosticSgi, &previousState);
		if (captureStatus != InterruptArchitectureStatus::Success ||
			previousState.Pending || previousState.Active)
		{
			failureStage = 2;
			KTest::WriteDiagnosticText(console, u8"ARM64 SGI failure stage/capture/pending/active:");
			KTest::WriteDiagnosticHex64(console, failureStage);
			KTest::WriteDiagnosticHex64(console, static_cast<UINT64>(captureStatus));
			KTest::WriteDiagnosticHex64(console, previousState.Pending);
			KTest::WriteDiagnosticHex64(console, previousState.Active);
			return FALSE;
		}

		const auto initialMaskStatus = previousState.Enabled
			? InterruptArchitectureStatus::Success
			: InterruptArchitecture::MaskInterruptSource(DiagnosticSgi);
		if (initialMaskStatus != InterruptArchitectureStatus::Success)
		{
			failureStage = 3;
			KTest::WriteDiagnosticText(console, u8"ARM64 SGI failure stage/initial-mask:");
			KTest::WriteDiagnosticHex64(console, failureStage);
			KTest::WriteDiagnosticHex64(console, static_cast<UINT64>(initialMaskStatus));
			return FALSE;
		}

		SelfSgiDiagnosticState handlerState{};
		InterruptSourceDescriptor source{};
		source.Controller = InterruptArchitecture::GetControllerType();
		source.HardwareId = DiagnosticSgi;
		source.Trigger = InterruptTriggerMode::Edge;
		source.Polarity = InterruptPolarity::ActiveHigh;
		source.Maskable = TRUE;
		source.AffinityMask = 1;
		source.DeviceOwner = 0x493130534749ULL;
		source.Delivery = InterruptDeliveryType::GicSgi;
		const auto registrationStatus = InterruptDispatcher::RegisterSourceHandler(
			&source, &SelfSgiDiagnosticHandler, &handlerState);
		BOOLEAN registered = registrationStatus == InterruptStatus::Success;
		const auto configureStatus = registered
			? InterruptArchitecture::ConfigureInterruptSource(source)
			: InterruptArchitectureStatus::InvalidParameters;
		BOOLEAN setupPassed = registered && configureStatus == InterruptArchitectureStatus::Success;
		if (!registered)
			failureStage = 4;
		else if (configureStatus != InterruptArchitectureStatus::Success)
			failureStage = 5;
		Arm64GicSgiCompletionEvidence beforeEvidence{};
		const BOOLEAN evidenceAvailable =
			InterruptArchitecture::GetGicSgiCompletionEvidenceForTesting(DiagnosticSgi, &beforeEvidence);
		setupPassed = setupPassed && evidenceAvailable;
		if (failureStage == 0 && !evidenceAvailable)
			failureStage = 6;
		InterruptArchitectureStatus unmaskStatus = InterruptArchitectureStatus::UnsupportedArchitecture;
		if (setupPassed)
		{
			unmaskStatus = InterruptArchitecture::UnmaskInterruptSource(DiagnosticSgi);
			setupPassed = unmaskStatus == InterruptArchitectureStatus::Success;
			if (!setupPassed)
				failureStage = 7;
		}

		BOOLEAN delivered = FALSE;
		InterruptArchitectureStatus sendStatus = InterruptArchitectureStatus::UnsupportedArchitecture;
		if (setupPassed)
			sendStatus = InterruptArchitecture::GenerateSelfDirectedSgi(DiagnosticSgi);
		if (setupPassed && sendStatus == InterruptArchitectureStatus::Success)
		{
			UINT64 startTicks = 0;
			UINT64 frequency = 0;
			if (Kernel::System::Architecture::CpuArchitecture::ReadMonotonicCounter(
				&startTicks, &frequency) == Kernel::System::Architecture::CpuArchitectureStatus::Success &&
				frequency != 0 && startTicks <= ~static_cast<UINT64>(0) - frequency)
			{
				const UINT64 deadline = startTicks + frequency;
				UINT64 currentTicks = startTicks;
				while (handlerState.InvocationCount == 0 && currentTicks < deadline &&
					Kernel::System::Architecture::CpuArchitecture::ReadMonotonicTicks(&currentTicks) ==
					Kernel::System::Architecture::CpuArchitectureStatus::Success)
				{}
				delivered = handlerState.InvocationCount == 1 &&
					handlerState.ObservedVector == source.Vector;
			}
			if (!delivered && failureStage == 0)
				failureStage = 9;
		}
		else if (setupPassed)
			failureStage = 8;

		Arm64GicSgiCompletionEvidence afterEvidence{};
		Arm64GicInterruptSourceState deliveredState{};
		const BOOLEAN afterEvidenceAvailable =
			InterruptArchitecture::GetGicSgiCompletionEvidenceForTesting(DiagnosticSgi, &afterEvidence);
		const BOOLEAN completionPassed = delivered && afterEvidenceAvailable &&
			afterEvidence.CompletionCount == beforeEvidence.CompletionCount + 1 &&
			afterEvidence.ReadToken == afterEvidence.CompletedToken &&
			(afterEvidence.CompletedToken & 0x3FF) == DiagnosticSgi &&
			InterruptArchitecture::CaptureGicInterruptSourceStateForTesting(
				DiagnosticSgi, &deliveredState) == InterruptArchitectureStatus::Success &&
			!deliveredState.Pending && !deliveredState.Active;
		if (delivered && !completionPassed && failureStage == 0)
			failureStage = 10;

		const auto maskStatus = previousState.Enabled
			? InterruptArchitectureStatus::Success
			: InterruptArchitecture::MaskInterruptSource(DiagnosticSgi);
		InterruptStatus unregisterStatus = InterruptStatus::Success;
		if (registered)
			unregisterStatus = InterruptDispatcher::UnregisterHandler(source.Vector);
		const auto restoreStatus = InterruptArchitecture::RestoreGicInterruptSourceStateForTesting(previousState);
		const BOOLEAN passed = setupPassed && delivered && completionPassed &&
			maskStatus == InterruptArchitectureStatus::Success &&
			unregisterStatus == InterruptStatus::Success &&
			restoreStatus == InterruptArchitectureStatus::Success;
		if (!passed)
		{
			KTest::WriteDiagnosticText(console,
				u8"ARM64 SGI failure stage/register/configure/unmask/send/delivered/completion/mask/unregister/restore:");
			KTest::WriteDiagnosticHex64(console, failureStage);
			KTest::WriteDiagnosticHex64(console, static_cast<UINT64>(registrationStatus));
			KTest::WriteDiagnosticHex64(console, static_cast<UINT64>(configureStatus));
			KTest::WriteDiagnosticHex64(console, static_cast<UINT64>(unmaskStatus));
			KTest::WriteDiagnosticHex64(console, static_cast<UINT64>(sendStatus));
			KTest::WriteDiagnosticHex64(console, delivered);
			KTest::WriteDiagnosticHex64(console, completionPassed);
			KTest::WriteDiagnosticHex64(console, static_cast<UINT64>(maskStatus));
			KTest::WriteDiagnosticHex64(console, static_cast<UINT64>(unregisterStatus));
			KTest::WriteDiagnosticHex64(console, static_cast<UINT64>(restoreStatus));
		}
		return passed;
	}
#endif
}

BOOLEAN RunExceptionDispatchDiagnostics(Console& console,
	const Kernel::System::Boot::BootInformation* bootInformation)
{
	using Kernel::System::Interrupts::ExceptionDispatcher;
	using Kernel::System::Interrupts::InterruptDispatcher;
	using Kernel::System::Interrupts::InterruptStatus;
	const BOOLEAN acpiFadtCmosRtcPassed = VerifyAcpiFadtCmosRtcPresenceDiagnostics();
	KTest::WriteResult(console, u8"ACPI FADT legacy CMOS RTC capability parsing",
		acpiFadtCmosRtcPassed ? u8"PASS" : u8"FAIL");
	const BOOLEAN classifierPassed = ExceptionDispatcher::VerifyClassifierDiagnostics();
	KTest::WriteResult(console, u8"synthetic native trap classifier boundaries",
		classifierPassed ? u8"PASS" : u8"FAIL");

	BOOLEAN registryPassed = FALSE;
#if defined(KERNEL_ARCH_X64)
	constexpr UINTN ReservedVectors[] = { 0, 2, 3, 8, 14, 31,
		Kernel::System::Interrupts::LocalTimerInterruptVector,
		Kernel::System::Processes::SyscallInterruptVector, 0xFF };
	registryPassed = TRUE;
	for (const UINTN vector : ReservedVectors)
		registryPassed = registryPassed &&
			InterruptDispatcher::RegisterHandler(vector, &ExceptionDispatchDiagnosticHandler, nullptr) ==
				InterruptStatus::ReservedVector &&
			InterruptDispatcher::UnregisterHandler(vector) == InterruptStatus::ReservedVector;
	KTest::WriteResult(console, u8"x64 exceptions, syscall, scheduler and spurious vectors stay out of the IRQ registry",
		registryPassed ? u8"PASS" : u8"FAIL");
#elif defined(KERNEL_ARCH_ARM64)
	UINTN localTimerId = InterruptDispatcher::VectorCount;
	for (UINTN interruptId = 0; interruptId < InterruptDispatcher::VectorCount; ++interruptId)
		if (Kernel::System::Interrupts::InterruptArchitecture::IsLocalTimerInterrupt(
			static_cast<UINT32>(interruptId)))
		{
			localTimerId = interruptId;
			break;
		}
	const InterruptStatus timerRegisterStatus = localTimerId < InterruptDispatcher::VectorCount
		? InterruptDispatcher::RegisterHandler(localTimerId, &ExceptionDispatchDiagnosticHandler, nullptr)
		: InterruptStatus::HandlerNotRegistered;
	const InterruptStatus timerRemoveStatus = localTimerId < InterruptDispatcher::VectorCount &&
		(timerRegisterStatus == InterruptStatus::Success ||
			timerRegisterStatus == InterruptStatus::ReservedVector)
		? InterruptDispatcher::UnregisterHandler(localTimerId)
		: InterruptStatus::HandlerNotRegistered;
	const InterruptStatus registerStatus = InterruptDispatcher::RegisterHandler(
		48, &ExceptionDispatchDiagnosticHandler, nullptr);
	const InterruptStatus removeStatus = registerStatus == InterruptStatus::Success
		? InterruptDispatcher::UnregisterHandler(48) : InterruptStatus::HandlerNotRegistered;
	registryPassed = localTimerId < InterruptDispatcher::VectorCount &&
		timerRegisterStatus == InterruptStatus::ReservedVector &&
		timerRemoveStatus == InterruptStatus::ReservedVector &&
		registerStatus == InterruptStatus::Success &&
		removeStatus == InterruptStatus::Success;
	KTest::WriteResult(console, u8"ARM64 local timer PPI is core-owned and GIC SPI 48 remains registerable",
		registryPassed ? u8"PASS" : u8"FAIL");
#endif
	const BOOLEAN sourcePolicyPassed = RunInterruptSourceDiagnostics();
	KTest::WriteResult(console, u8"source-aware interrupt allocation and completion policy",
		sourcePolicyPassed ? u8"PASS" : u8"FAIL");
	BOOLEAN x64IoApicRoutingPassed = TRUE;
	BOOLEAN x64RtcDeliveryPassed = TRUE;
	BOOLEAN rtcFailurePropagationPassed = TRUE;
#if defined(KERNEL_ARCH_X64)
	UINT32 ioApicFailureStage = 0;
	UINT32 ioApicExpectedValue = 0;
	UINT32 ioApicObservedValue = 0;
	const auto ioApicTestStatus = Kernel::System::Interrupts::InterruptArchitecture::
		VerifyX64IoApicRoutingForTesting(&ioApicFailureStage,
			&ioApicExpectedValue, &ioApicObservedValue);
	x64IoApicRoutingPassed = ioApicTestStatus ==
		Kernel::System::Interrupts::InterruptArchitectureStatus::Success;
	if (!x64IoApicRoutingPassed)
	{
		KTest::WriteDiagnosticText(console, u8"x64 IOAPIC test stage/status:");
		KTest::WriteDiagnosticHex64(console, ioApicFailureStage);
		KTest::WriteDiagnosticHex64(console, ioApicExpectedValue);
		KTest::WriteDiagnosticHex64(console, ioApicObservedValue);
		KTest::WriteDiagnosticHex64(console, static_cast<UINT64>(ioApicTestStatus));
	}
	KTest::WriteResult(console, u8"x64 IOAPIC routing configuration, readback rollback, and mask/query",
		x64IoApicRoutingPassed ? u8"PASS" : u8"FAIL");
	x64RtcDeliveryPassed = RunX64RtcIoApicDeliveryDiagnostic(console, bootInformation);
	KTest::WriteResult(console, u8"x64 RTC IRQ8 live IOAPIC delivery and RTC/route cleanup",
		x64RtcDeliveryPassed ? u8"PASS" : u8"FAIL");
	rtcFailurePropagationPassed = !CombineRtcDeliveryDiagnosticResult(TRUE, FALSE);
	KTest::WriteResult(console, u8"RTC delivery failure propagates to exception/interrupt aggregate",
		rtcFailurePropagationPassed ? u8"PASS" : u8"FAIL");
#endif
	BOOLEAN selfSgiPassed = TRUE;
#if defined(KERNEL_ARCH_ARM64)
	selfSgiPassed = RunArm64SelfSgiDeliveryDiagnostic(console);
	KTest::WriteResult(console, u8"ARM64 self-directed SGI delivery and full-token completion",
		selfSgiPassed ? u8"PASS" : u8"FAIL");
#endif
	const BOOLEAN gicIdBoundariesPassed = VerifyGicInterruptIdBoundaries();
	KTest::WriteResult(console, u8"GIC physical INTID class boundaries",
		gicIdBoundariesPassed ? u8"PASS" : u8"FAIL");
	BOOLEAN gicCapabilitiesPassed = TRUE;
#if defined(KERNEL_ARCH_ARM64)
	gicCapabilitiesPassed = VerifyArm64GicCapabilities();
	KTest::WriteResult(console, u8"ARM64 GIC discovered revision and physical source capabilities",
		gicCapabilitiesPassed ? u8"PASS" : u8"FAIL");
	Kernel::System::Interrupts::Arm64GicCapabilities capabilities{};
	const BOOLEAN hasGicCapabilities = Kernel::System::Interrupts::InterruptArchitecture::
		GetArm64GicCapabilities(&capabilities) ==
		Kernel::System::Interrupts::InterruptArchitectureStatus::Success;
	if (hasGicCapabilities)
	{
		console.Write(capabilities.ExtendedPpiAdvertised
			? u8"[ARM64 GIC] EPPI capability advertised\r\n"
			: u8"[ARM64 GIC] EPPI capability not advertised\r\n");
		console.Write(capabilities.ExtendedPpiAccessible
			? u8"[ARM64 GIC] EPPI register range accessible\r\n"
			: u8"[ARM64 GIC] EPPI register range not accessible\r\n");
		console.Write(capabilities.ExtendedSpiAdvertised
			? u8"[ARM64 GIC] ESPI capability advertised\r\n"
			: u8"[ARM64 GIC] ESPI capability not advertised\r\n");
		console.Write(capabilities.ExtendedSpiAccessible
			? u8"[ARM64 GIC] ESPI register range accessible\r\n"
			: u8"[ARM64 GIC] ESPI register range not accessible\r\n");
	}
	if (hasGicCapabilities && capabilities.FirmwareReportedVersion == 4)
	{
		const BOOLEAN gicV4PhysicalPathPassed = gicCapabilitiesPassed &&
			capabilities.ArchitectureRevision == 4 &&
			Kernel::System::Interrupts::InterruptArchitecture::GetControllerType() ==
			Kernel::System::Interrupts::InterruptControllerType::ArmGicV3 &&
			capabilities.SystemRegisterInterfaceEnabled && capabilities.NonSecureGroup1Enabled;
		KTest::WriteResult(console, u8"ARM64 GICv4 firmware and physical revision evidence",
			gicV4PhysicalPathPassed ? u8"PASS" : u8"FAIL");
		gicCapabilitiesPassed = gicV4PhysicalPathPassed;
	}
#endif

	BOOLEAN breakpointPassed = FALSE;
#if defined(KERNEL_ARCH_X64)
	const UINT64 expectedProgramCounter = static_cast<UINT64>(
		reinterpret_cast<UINTN>(&TriggerKernelBreakpoint)) + 1;
	const BOOLEAN armed = ExceptionDispatcher::ArmBreakpointRecoveryForTesting(
		expectedProgramCounter, 0, 0);
	if (armed)
		TriggerKernelBreakpoint();
	breakpointPassed = armed && ExceptionDispatcher::WasBreakpointRecoverySuccessfulForTesting();
#elif defined(KERNEL_ARCH_ARM64)
	const UINT64 expectedProgramCounter = static_cast<UINT64>(
		reinterpret_cast<UINTN>(&Arm64RunKnownBreakpointDiagnostic));
	const BOOLEAN armed = ExceptionDispatcher::ArmBreakpointRecoveryForTesting(
		expectedProgramCounter, 0x51, 4);
	const UINT32 diagnosticResult = armed ? Arm64RunKnownBreakpointDiagnostic() : 0;
	breakpointPassed = armed && diagnosticResult == 1 &&
		ExceptionDispatcher::WasBreakpointRecoverySuccessfulForTesting();
#endif
	ExceptionDispatcher::ClearBreakpointRecoveryForTesting();
	KTest::WriteResult(console, u8"controlled breakpoint resumes only at the allowlisted instruction",
		breakpointPassed ? u8"PASS" : u8"FAIL");

	const BOOLEAN requiredDiagnosticsPassed = acpiFadtCmosRtcPassed && classifierPassed &&
		registryPassed && sourcePolicyPassed &&
		x64IoApicRoutingPassed && selfSgiPassed &&
		gicIdBoundariesPassed && gicCapabilitiesPassed && breakpointPassed &&
		rtcFailurePropagationPassed;
	const BOOLEAN passed = CombineRtcDeliveryDiagnosticResult(requiredDiagnosticsPassed,
		x64RtcDeliveryPassed);
	KTest::WriteResult(console, u8"exception/interrupt dispatch separation",
		passed ? u8"PASS" : u8"FAIL");
	return passed;
}
}
#endif