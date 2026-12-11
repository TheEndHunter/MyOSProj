#include <System/Interrupts/ExceptionDispatcher.h>
#if defined(KERNEL_ARCH_X64)
#include <System/Interrupts/TrapFrameX64.h>
#elif defined(KERNEL_ARCH_ARM64)
#include <System/Interrupts/TrapFrameARM64.h>
#endif

namespace
{
#if defined(KERNEL_ARCH_X64)
	constexpr UINT64 X64PageFaultPresent = 1u << 0;
	constexpr UINT64 X64PageFaultWrite = 1u << 1;
	constexpr UINT64 X64PageFaultUser = 1u << 2;
	constexpr UINT64 X64PageFaultReserved = 1u << 3;
	constexpr UINT64 X64PageFaultInstruction = 1u << 4;
#elif defined(KERNEL_ARCH_ARM64)
	constexpr UINT64 Arm64ExceptionClassMask = 0x3F;
	constexpr UINT64 Arm64ExceptionClassShift = 26;
	constexpr UINT64 Arm64BreakpointClass = 0x3C;
	constexpr UINT64 Arm64SupervisorCallClass = 0x15;
	constexpr UINT64 Arm64FaultAddressNotValid = 1u << 10;
	constexpr UINT64 Arm64FaultWriteNotRead = 1u << 6;
#endif

#if defined(KERNEL_ARCH_X64)
	BOOLEAN IsX64ErrorCodeVector(UINT64 vector)
	{
		switch (vector)
		{
		case 8:
		case 10:
		case 11:
		case 12:
		case 13:
		case 14:
		case 17:
		case 21:
		case 29:
		case 30:
			return TRUE;
		default:
			return FALSE;
		}
	}

	BOOLEAN IsX64IstVector(UINT64 vector)
	{
		return vector == 2 || vector == 8 || vector == 14 || vector == 18;
	}

	Kernel::System::Interrupts::ExceptionClass ClassifyX64Exception(UINT64 vector)
	{
		using Kernel::System::Interrupts::ExceptionClass;
		switch (vector)
		{
		case 0: return ExceptionClass::DivideError;
		case 1: return ExceptionClass::Debug;
		case 2: return ExceptionClass::NonMaskableInterrupt;
		case 3: return ExceptionClass::Breakpoint;
		case 4: return ExceptionClass::Overflow;
		case 5: return ExceptionClass::BoundRange;
		case 6: return ExceptionClass::InvalidOpcode;
		case 7: return ExceptionClass::DeviceUnavailable;
		case 8: return ExceptionClass::DoubleFault;
		case 10: return ExceptionClass::InvalidTaskState;
		case 11: return ExceptionClass::SegmentNotPresent;
		case 12: return ExceptionClass::StackSegmentFault;
		case 13: return ExceptionClass::GeneralProtection;
		case 14: return ExceptionClass::PageFault;
		case 16: return ExceptionClass::X87FloatingPoint;
		case 17: return ExceptionClass::AlignmentFault;
		case 18: return ExceptionClass::MachineCheck;
		case 19: return ExceptionClass::SimdFloatingPoint;
		case 20: return ExceptionClass::Virtualization;
		case 21: return ExceptionClass::ControlProtection;
		case 29: return ExceptionClass::VmmCommunication;
		case 30: return ExceptionClass::Security;
		default: return ExceptionClass::Unknown;
		}
	}
#elif defined(KERNEL_ARCH_ARM64)

	Kernel::System::Interrupts::ExceptionClass ClassifyArm64Exception(UINT64 syndrome)
	{
		using Kernel::System::Interrupts::ExceptionClass;
		const UINT64 exceptionClass = (syndrome >> Arm64ExceptionClassShift) & Arm64ExceptionClassMask;
		switch (exceptionClass)
		{
		case 0x0E: return ExceptionClass::InvalidOpcode;
		case 0x15: return ExceptionClass::SupervisorCall;
		case 0x20:
		case 0x21:
		case 0x24:
		case 0x25:
			return ExceptionClass::PageFault;
		case 0x22:
		case 0x26:
			return ExceptionClass::AlignmentFault;
		case 0x3C: return ExceptionClass::Breakpoint;
		default: return ExceptionClass::Unknown;
		}
	}
#endif

#if defined(KERNEL_ARCH_ARM64)
	Kernel::System::Interrupts::ExceptionOrigin ClassifyArm64Origin(UINT64 savedProgramStatus)
	{
		using Kernel::System::Interrupts::ExceptionOrigin;
		switch (savedProgramStatus & 0xF)
		{
		case 0: return ExceptionOrigin::User;
		case 4:
		case 5:
			return ExceptionOrigin::Kernel;
		default: return ExceptionOrigin::Unknown;
		}
	}
#endif

#if defined(_DEBUG)
	UINT64 ExpectedBreakpointProgramCounter = 0;
	UINT16 ExpectedArm64BreakpointImmediate = 0;
	UINT32 ExpectedBreakpointInstructionAdvance = 0;
	BOOLEAN BreakpointRecoverySucceeded = FALSE;

	void ClearExpectedBreakpoint()
	{
		ExpectedBreakpointProgramCounter = 0;
		ExpectedArm64BreakpointImmediate = 0;
		ExpectedBreakpointInstructionAdvance = 0;
	}
#endif
}

namespace Kernel::System::Interrupts
{
#if defined(KERNEL_ARCH_X64)
	TrapClassification ExceptionDispatcher::ClassifyX64(const TrapFrameX64& frame,
		UINT64 faultAddress, BOOLEAN faultAddressValid)
	{
		TrapClassification result{};
		result.Vector = frame.Vector;
		if (frame.Vector >= 0x100)
			return result;

		if (frame.Vector == 0xFF)
			result.Disposition = TrapDisposition::Spurious;
		else if (frame.Vector == 0x80)
			result.Disposition = TrapDisposition::SystemCall;
		else if (frame.Vector < 32)
		{
			result.Class = ClassifyX64Exception(frame.Vector);
			result.Disposition = IsX64IstVector(frame.Vector) &&
				(frame.Vector == 2 || frame.Vector == 8 || frame.Vector == 18)
				? TrapDisposition::Emergency : TrapDisposition::SynchronousException;
			result.ErrorCodeValid = IsX64ErrorCodeVector(frame.Vector);
			if (result.ErrorCodeValid)
				result.ErrorCode = frame.ErrorCode;
			if (frame.Vector == 14)
			{
				if (faultAddressValid)
				{
					result.FaultAddress = faultAddress;
					result.FaultAddressValid = TRUE;
				}
				if ((frame.ErrorCode & X64PageFaultPresent) != 0)
					result.AccessFlags |= ExceptionAccessPresent;
				if ((frame.ErrorCode & X64PageFaultWrite) != 0)
					result.AccessFlags |= ExceptionAccessWrite;
				if ((frame.ErrorCode & X64PageFaultUser) != 0)
					result.AccessFlags |= ExceptionAccessUser;
				if ((frame.ErrorCode & X64PageFaultReserved) != 0)
					result.AccessFlags |= ExceptionAccessReserved;
				if ((frame.ErrorCode & X64PageFaultInstruction) != 0)
					result.AccessFlags |= ExceptionAccessInstruction;
			}
			const UINT64 privilegeLevel = frame.CodeSegment & 3;
			result.Origin = privilegeLevel == 0 ? ExceptionOrigin::Kernel :
				privilegeLevel == 3 ? ExceptionOrigin::User : ExceptionOrigin::Unknown;
			result.UserStackFieldsValid = privilegeLevel == 3 || IsX64IstVector(frame.Vector);
		}
		else if (frame.Vector < 0xFF)
			result.Disposition = TrapDisposition::MaskableInterrupt;
		return result;
	}
#elif defined(KERNEL_ARCH_ARM64)
	TrapClassification ExceptionDispatcher::ClassifyArm64(const TrapFrameARM64& frame)
	{
		TrapClassification result{};
		result.Vector = frame.ExceptionVector;
		if (frame.ExceptionVector >= 16)
			return result;

		result.Origin = ClassifyArm64Origin(frame.SavedProgramStatus);
		switch (frame.ExceptionVector & 3)
		{
		case 1:
			result.Disposition = TrapDisposition::MaskableInterrupt;
			return result;
		case 2:
			result.Disposition = TrapDisposition::Emergency;
			result.Class = ExceptionClass::FastInterrupt;
			return result;
		case 3:
			result.Disposition = TrapDisposition::Emergency;
			result.Class = ExceptionClass::SystemError;
			return result;
		default:
			break;
		}

		result.Class = ClassifyArm64Exception(frame.ExceptionSyndrome);
		result.Disposition = result.Class == ExceptionClass::SupervisorCall
			? TrapDisposition::SystemCall : TrapDisposition::SynchronousException;
		result.ErrorCode = frame.ExceptionSyndrome;
		result.ErrorCodeValid = TRUE;
		if (result.Class == ExceptionClass::PageFault)
		{
			result.FaultAddressValid = (frame.ExceptionSyndrome & Arm64FaultAddressNotValid) == 0;
			if (result.FaultAddressValid)
				result.FaultAddress = frame.FaultAddress;
			if ((frame.ExceptionSyndrome & Arm64FaultWriteNotRead) != 0)
				result.AccessFlags |= ExceptionAccessWrite;
		}
		return result;
	}
#endif

	BOOLEAN ExceptionDispatcher::VerifyClassifierDiagnostics()
	{
#if defined(KERNEL_ARCH_X64)
		TrapFrameX64 x64Frame{};
		x64Frame.Vector = 14;
		x64Frame.ErrorCode = X64PageFaultPresent | X64PageFaultWrite | X64PageFaultUser |
			X64PageFaultInstruction;
		x64Frame.CodeSegment = 0x8;
		const TrapClassification x64PageFault = ClassifyX64(x64Frame, 0xFFFF800000001234ULL, TRUE);
		const BOOLEAN x64PageFaultPassed =
			x64PageFault.Disposition == TrapDisposition::SynchronousException &&
			x64PageFault.Class == ExceptionClass::PageFault &&
			x64PageFault.Origin == ExceptionOrigin::Kernel && x64PageFault.ErrorCodeValid &&
			x64PageFault.FaultAddressValid && x64PageFault.FaultAddress == 0xFFFF800000001234ULL &&
			(x64PageFault.AccessFlags & (ExceptionAccessPresent | ExceptionAccessWrite |
				ExceptionAccessUser | ExceptionAccessInstruction)) ==
				(ExceptionAccessPresent | ExceptionAccessWrite | ExceptionAccessUser |
					ExceptionAccessInstruction) && x64PageFault.UserStackFieldsValid;

		x64Frame = {};
		x64Frame.Vector = 13;
		x64Frame.CodeSegment = 0x23;
		x64Frame.ErrorCode = 0x28;
		const TrapClassification x64GeneralProtection = ClassifyX64(x64Frame, 0, FALSE);
		x64Frame.Vector = 6;
		const TrapClassification x64InvalidOpcode = ClassifyX64(x64Frame, 0, FALSE);
		x64Frame.Vector = 3;
		const TrapClassification x64Breakpoint = ClassifyX64(x64Frame, 0, FALSE);
		x64Frame.Vector = 31;
		const TrapClassification x64Unknown = ClassifyX64(x64Frame, 0, FALSE);
		x64Frame.Vector = 2;
		const TrapClassification x64Nmi = ClassifyX64(x64Frame, 0, FALSE);
		x64Frame.Vector = 0x80;
		const TrapClassification x64Syscall = ClassifyX64(x64Frame, 0, FALSE);
		x64Frame.Vector = 0xFF;
		const TrapClassification x64Spurious = ClassifyX64(x64Frame, 0, FALSE);
		x64Frame.Vector = 0x30;
		const TrapClassification x64Timer = ClassifyX64(x64Frame, 0, FALSE);
		const BOOLEAN x64OtherCasesPassed =
			x64GeneralProtection.Class == ExceptionClass::GeneralProtection &&
			x64GeneralProtection.Origin == ExceptionOrigin::User &&
			x64GeneralProtection.ErrorCodeValid && x64GeneralProtection.UserStackFieldsValid &&
			x64InvalidOpcode.Class == ExceptionClass::InvalidOpcode &&
			x64Breakpoint.Class == ExceptionClass::Breakpoint &&
			x64Unknown.Class == ExceptionClass::Unknown &&
			x64Nmi.Disposition == TrapDisposition::Emergency &&
			x64Syscall.Disposition == TrapDisposition::SystemCall &&
			x64Spurious.Disposition == TrapDisposition::Spurious &&
			x64Timer.Disposition == TrapDisposition::MaskableInterrupt;

		return x64PageFaultPassed && x64OtherCasesPassed;
#elif defined(KERNEL_ARCH_ARM64)
		TrapFrameARM64 frame{};
		frame.ExceptionVector = 4;
		frame.SavedProgramStatus = 5;
		frame.ExceptionSyndrome = (Arm64SupervisorCallClass << Arm64ExceptionClassShift) | 0x51;
		const TrapClassification supervisorCall = ClassifyArm64(frame);
		frame.ExceptionVector = 8;
		frame.SavedProgramStatus = 0;
		frame.ExceptionSyndrome = (0x24ULL << Arm64ExceptionClassShift) | Arm64FaultWriteNotRead;
		frame.FaultAddress = 0x12345000;
		const TrapClassification pageFault = ClassifyArm64(frame);
		frame.ExceptionVector = 4;
		frame.ExceptionSyndrome = (Arm64BreakpointClass << Arm64ExceptionClassShift) | 0x51;
		const TrapClassification breakpoint = ClassifyArm64(frame);
		frame.ExceptionVector = 5;
		const TrapClassification irq = ClassifyArm64(frame);
		frame.ExceptionVector = 6;
		const TrapClassification fiq = ClassifyArm64(frame);
		frame.ExceptionVector = 16;
		const TrapClassification unknown = ClassifyArm64(frame);
		return supervisorCall.Disposition == TrapDisposition::SystemCall &&
			supervisorCall.Class == ExceptionClass::SupervisorCall &&
			supervisorCall.Origin == ExceptionOrigin::Kernel &&
			pageFault.Disposition == TrapDisposition::SynchronousException &&
			pageFault.Class == ExceptionClass::PageFault &&
			pageFault.Origin == ExceptionOrigin::User && pageFault.ErrorCodeValid &&
			pageFault.FaultAddressValid && pageFault.FaultAddress == 0x12345000 &&
			(pageFault.AccessFlags & ExceptionAccessWrite) != 0 &&
			breakpoint.Class == ExceptionClass::Breakpoint &&
			irq.Disposition == TrapDisposition::MaskableInterrupt &&
			fiq.Disposition == TrapDisposition::Emergency &&
			fiq.Class == ExceptionClass::FastInterrupt &&
			unknown.Disposition == TrapDisposition::Unknown;
#else
		return FALSE;
#endif
	}

#if defined(_DEBUG)
	BOOLEAN ExceptionDispatcher::ArmBreakpointRecoveryForTesting(UINT64 expectedProgramCounter,
		UINT16 arm64Immediate, UINT32 instructionAdvance)
	{
		if (expectedProgramCounter == 0 || ExpectedBreakpointProgramCounter != 0 ||
			(instructionAdvance != 0 && instructionAdvance != 4))
			return FALSE;
		ExpectedBreakpointProgramCounter = expectedProgramCounter;
		ExpectedArm64BreakpointImmediate = arm64Immediate;
		ExpectedBreakpointInstructionAdvance = instructionAdvance;
		BreakpointRecoverySucceeded = FALSE;
		return TRUE;
	}

	BOOLEAN ExceptionDispatcher::WasBreakpointRecoverySuccessfulForTesting()
	{
		return BreakpointRecoverySucceeded;
	}

	void ExceptionDispatcher::ClearBreakpointRecoveryForTesting()
	{
		ClearExpectedBreakpoint();
		BreakpointRecoverySucceeded = FALSE;
	}

#if defined(KERNEL_ARCH_X64)
	BOOLEAN ExceptionDispatcher::TryRecoverX64BreakpointForTesting(TrapFrameX64& frame)
	{
		if (ExpectedBreakpointProgramCounter == 0 || ExpectedBreakpointInstructionAdvance != 0 ||
			frame.Vector != 3 || frame.InstructionPointer != ExpectedBreakpointProgramCounter ||
			(frame.CodeSegment & 3) != 0)
			return FALSE;
		ClearExpectedBreakpoint();
		BreakpointRecoverySucceeded = TRUE;
		return TRUE;
	}

#elif defined(KERNEL_ARCH_ARM64)
	BOOLEAN ExceptionDispatcher::TryRecoverArm64BreakpointForTesting(TrapFrameARM64& frame)
	{
		const UINT64 exceptionClass = (frame.ExceptionSyndrome >> Arm64ExceptionClassShift) &
			Arm64ExceptionClassMask;
		if (ExpectedBreakpointProgramCounter == 0 || ExpectedBreakpointInstructionAdvance != 4 ||
			(frame.ExceptionVector & 3) != 0 || exceptionClass != Arm64BreakpointClass ||
			(frame.ExceptionSyndrome & 0xFFFF) != ExpectedArm64BreakpointImmediate ||
			frame.ExceptionLinkRegister != ExpectedBreakpointProgramCounter ||
			ClassifyArm64Origin(frame.SavedProgramStatus) != ExceptionOrigin::Kernel ||
			frame.ExceptionLinkRegister > static_cast<UINT64>(-1) - 4)
			return FALSE;
		frame.ExceptionLinkRegister += 4;
		ClearExpectedBreakpoint();
		BreakpointRecoverySucceeded = TRUE;
		return TRUE;
	}
#endif
#endif
}