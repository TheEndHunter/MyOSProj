#include "X64SyscallDiagnostics.h"

#if defined(_DEBUG) && defined(KERNEL_ARCH_X64)
#include <KTest/KTest.h>
#include <System/Interrupts/InterruptDispatcher.h>
#include <System/Processes/SyscallDispatcher.h>

namespace Kernel::System::Diagnostics
{
namespace
{
	Kernel::System::Processes::SyscallStatus SyscallDiagnosticHandler(
		const Kernel::System::Processes::SyscallContext&, UINT64*, VOID_PTR)
	{
		return Kernel::System::Processes::SyscallStatus::Success;
	}

	void ReservedVectorDiagnosticHandler(UINTN, VOID_PTR, VOID_PTR)
	{}
}

BOOLEAN RunSyscallSafetyDiagnostics(Console& console)
{
	using Kernel::System::Interrupts::InterruptDispatcher;
	using Kernel::System::Interrupts::InterruptStatus;
	using Kernel::System::Processes::SyscallAbi;
	using Kernel::System::Processes::SyscallDispatcher;
	using Kernel::System::Processes::SyscallStatus;
	const SyscallStatus entryDisabled = SyscallDispatcher::InstallAbiHandler(
		SyscallAbi::NativeMyOS, &SyscallDiagnosticHandler, nullptr);
	const SyscallStatus invalidAbi = SyscallDispatcher::InstallAbiHandler(
		static_cast<SyscallAbi>(0xFF), &SyscallDiagnosticHandler, nullptr);
	const InterruptStatus reservedRegistration = InterruptDispatcher::RegisterHandler(
		Kernel::System::Processes::SyscallInterruptVector, &ReservedVectorDiagnosticHandler, nullptr);
	const InterruptStatus reservedRemoval = InterruptDispatcher::UnregisterHandler(
		Kernel::System::Processes::SyscallInterruptVector);
	const BOOLEAN passed = entryDisabled == SyscallStatus::EntryDisabled &&
		invalidAbi == SyscallStatus::InvalidParameters &&
		reservedRegistration == InterruptStatus::ReservedVector &&
		reservedRemoval == InterruptStatus::ReservedVector;
	KTest::WriteResult(console, u8"user syscall entry remains disabled and vector 0x80 is reserved",
		passed ? u8"PASS" : u8"FAIL");
	return passed;
}
}
#endif