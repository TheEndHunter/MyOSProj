#pragma once

#include <System/Processes/ProcessManager.h>
#include <TypeDefs.h>

namespace Kernel::System::Processes
{
	inline constexpr UINTN SyscallInterruptVector = 0x80;

	enum class SyscallStatus : UINT64
	{
		Success,
		NotInitialized,
		AlreadyInitialized,
		InvalidParameters,
		InvalidCaller,
		ProcessContextUnavailable,
		HandlerNotRegistered,
		HandlerAlreadyRegistered,
		HandlerRegistrationFailed,
		UnsupportedArchitecture,
		ServiceFailed,
		EntryDisabled
	};

	struct SyscallContext
	{
		ProcessId Process = 0;
		ProcessEnvironment Environment = ProcessEnvironment::UserMode;
		SyscallAbi Abi = SyscallAbi::NativeMyOS;
		UINT64 Number = 0;
		// Native order: RDI, RSI, RDX, R10, R8, R9.
		UINT64 NativeArguments[6]{};
		// Windows register arguments: RCX, RDX, R8, R9.
		UINT64 WindowsArguments[4]{};
		UINT64 UserInstructionPointer = 0;
		UINT64 UserStackPointer = 0;
	};

	using SyscallAbiHandler = SyscallStatus (*)(const SyscallContext& context,
		UINT64* result, VOID_PTR handlerContext);

	class SyscallDispatcher
	{
	public:
		static SyscallStatus Initialize();
		// Handlers run with maskable interrupts disabled and must validate user pointers through kernel memory services.
		// Only trusted kernel components may install ABI dispatchers; handler context must outlive the dispatcher.
		// Registration remains disabled until architecture entry captures and validates a complete context.
		static SyscallStatus InstallAbiHandler(SyscallAbi abi, SyscallAbiHandler handler,
			VOID_PTR handlerContext);
	};
}