# Implementation Phase 5 — Native User-Mode Processes and System Calls

Read the repository instructions and verify that process management, memory protection, exception handling and default-deny security are operational.

Implement the first isolated native MyOS user-space execution environment.

## User-mode process creation

Integrate the common executable loader with the process manager.

Support initial native PE executables, followed by ELF executables when the corresponding loader is sufficiently complete.

Validate architecture, image purpose, declared execution environment and ABI compatibility.

Create isolated address spaces.

Map executable segments with appropriate permissions.

Create guarded user stacks and private kernel stacks.

Initialise thread-local storage and required process startup state.

Do not expose kernel pointers or uninitialised memory to applications.

Assign an authorised execution environment and security token before scheduling the process.

## Architecture-specific syscall entry

Implement syscall entry and return mechanisms behind common interfaces.

Use the appropriate architecture mechanism:

- x64: SYSCALL, with a validated return path.
- x86: Supported INT or SYSENTER mechanisms.
- ARM64: SVC.
- RISC-V64: ECALL in future.

Define the native MyOS syscall ABI explicitly.

Document register usage, argument passing, return values, preserved state and error reporting.

For x64, establish the correct syscall-related MSRs, trusted kernel stack transition and entry-state handling.

Account for the fact that SYSCALL does not automatically switch to a trusted kernel stack.

Never trust the incoming user stack for privileged execution.

Preserve user execution state correctly.

Validate user return addresses, stack addresses, privilege state and flags.

Use a safe return path when fast return instructions cannot be used safely.

Do not confuse the external MyOS syscall ABI with the internal Microsoft x64 C++ calling convention.

## Common syscall context

Introduce a kernel-owned SyscallContext containing:

- Current process.
- Current thread.
- Original caller security token.
- Execution subsystem.
- Syscall ABI.
- Architecture.
- Syscall identifier.
- Captured arguments.
- Relevant architecture context.
- Result state.
- Cancellation and restart information where required.

Derive caller identity and subsystem from trusted kernel state.

Do not accept application-supplied process identity as proof of authority.

## Syscall registry and dispatcher

Implement versioned syscall tables.

Keep syscall identifiers stable within each defined ABI version.

Provide meaningful errors for unsupported syscall numbers.

Separate architecture argument decoding from common dispatch.

Define syscall descriptors containing information such as:

- Argument schema.
- Required permissions.
- Applicable execution context.
- Blocking behaviour.
- Supported ABI versions.
- Handler identity.

Keep syscall tables under kernel control.

Do not expose writable syscall dispatch tables to applications or drivers.

## Initial native syscall set

Implement a minimal useful syscall set, such as:

- ProcessExit.
- ThreadExit.
- GetProcessId.
- GetThreadId.
- ThreadYield.
- ThreadSleep.
- AllocateVirtualMemory.
- FreeVirtualMemory.
- CloseHandle.
- Write to an explicitly granted diagnostic or standard-output handle.

Implement additional operations only when their required kernel services and security checks are available.

Avoid creating unrestricted diagnostic syscalls capable of accessing arbitrary physical memory or hardware.

## Security enforcement

Validate every syscall argument.

Use controlled user-memory access routines.

Resolve handles through the kernel object manager.

Check access rights at the point of resource use.

Reject undeclared or ungranted optional capabilities.

Maintain original caller identity through nested kernel service operations.

Do not perform privileged operations solely because the request came from a compatibility provider.

## User exception delivery

Extend the existing exception manager to distinguish kernel and user faults.

Attempt valid virtual memory recovery first.

Deliver unrecoverable user exceptions through the process's assigned execution environment.

Initially support native diagnostic reporting and process termination.

Ensure user exceptions do not panic the entire kernel.

Prepare validated user exception frames and future exception-handler registration.

Validate all user-supplied execution contexts before resuming execution.

## Native user-space SDK

Introduce a minimal native SDK or runtime library.

Provide:

- Syscall identifiers.
- Architecture-specific syscall wrappers.
- Native status codes.
- Process startup conventions.
- Basic memory and handle APIs.
- Application exit support.

Keep the syscall implementation separate from application-facing convenience APIs.

## Acceptance criteria

- A native user-mode application starts successfully.
- It executes outside supervisor mode.
- It can invoke supported native syscalls.
- It can terminate without destabilising the kernel.
- Invalid syscall numbers return controlled errors.
- Invalid pointers do not expose kernel memory.
- Protected operations are denied without an appropriate capability.
- Privileged CPU instructions cannot be executed successfully by user applications.
- An application page fault terminates or safely notifies that application.
- Multiple user processes can execute using the common scheduler.
- Kernel and user stacks remain isolated.

Do not implement full Linux or Windows compatibility in this phase.

Document the initial native ABI and all supported syscalls.

Stop at a stable checkpoint.