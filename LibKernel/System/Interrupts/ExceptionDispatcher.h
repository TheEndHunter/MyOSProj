#pragma once

#include <TypeDefs.h>

namespace Kernel::System::Interrupts
{
	struct TrapFrameX64;
	struct TrapFrameARM64;
}

namespace Kernel::System::Interrupts
{
	enum class TrapDisposition : UINT8
	{
		SynchronousException,
		MaskableInterrupt,
		Emergency,
		SystemCall,
		Spurious,
		Unknown
	};

	enum class ExceptionClass : UINT8
	{
		None,
		DivideError,
		Debug,
		NonMaskableInterrupt,
		Breakpoint,
		Overflow,
		BoundRange,
		InvalidOpcode,
		DeviceUnavailable,
		DoubleFault,
		InvalidTaskState,
		SegmentNotPresent,
		StackSegmentFault,
		GeneralProtection,
		PageFault,
		X87FloatingPoint,
		AlignmentFault,
		MachineCheck,
		SimdFloatingPoint,
		Virtualization,
		ControlProtection,
		VmmCommunication,
		Security,
		SupervisorCall,
		FastInterrupt,
		SystemError,
		Unknown
	};

	enum class ExceptionOrigin : UINT8
	{
		Unknown,
		Kernel,
		User
	};

	enum ExceptionAccessFlag : UINT8
	{
		ExceptionAccessPresent = 1u << 0,
		ExceptionAccessWrite = 1u << 1,
		ExceptionAccessUser = 1u << 2,
		ExceptionAccessReserved = 1u << 3,
		ExceptionAccessInstruction = 1u << 4
	};

	struct TrapClassification
	{
		TrapDisposition Disposition = TrapDisposition::Unknown;
		ExceptionClass Class = ExceptionClass::Unknown;
		ExceptionOrigin Origin = ExceptionOrigin::Unknown;
		UINT64 Vector = 0;
		UINT64 ErrorCode = 0;
		UINT64 FaultAddress = 0;
		UINT8 AccessFlags = 0;
		BOOLEAN ErrorCodeValid = FALSE;
		BOOLEAN FaultAddressValid = FALSE;
		BOOLEAN UserStackFieldsValid = FALSE;
	};

	class ExceptionDispatcher
	{
	public:
#if defined(KERNEL_ARCH_X64)
		static TrapClassification ClassifyX64(const TrapFrameX64& frame,
			UINT64 faultAddress, BOOLEAN faultAddressValid);
#elif defined(KERNEL_ARCH_ARM64)
		static TrapClassification ClassifyArm64(const TrapFrameARM64& frame);
#endif
		static BOOLEAN VerifyClassifierDiagnostics();

#if defined(_DEBUG)
		static BOOLEAN ArmBreakpointRecoveryForTesting(UINT64 expectedProgramCounter,
			UINT16 arm64Immediate, UINT32 instructionAdvance);
		static BOOLEAN WasBreakpointRecoverySuccessfulForTesting();
		static void ClearBreakpointRecoveryForTesting();
#if defined(KERNEL_ARCH_X64)
		static BOOLEAN TryRecoverX64BreakpointForTesting(TrapFrameX64& frame);
#elif defined(KERNEL_ARCH_ARM64)
		static BOOLEAN TryRecoverArm64BreakpointForTesting(TrapFrameARM64& frame);
#endif
#endif
	};
}