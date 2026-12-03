# MyOSProj — ABI Standardisation and Unified CPU Context Infrastructure

Extend the existing architecture roadmap with the following ABI, CPU register preservation and system call requirements.

## Native function ABI

Use standard architecture-specific calling conventions for internal MyOS code.

- x86: Microsoft Cdecl.
- x64: Microsoft x64 ABI.
- ARM64: AAPCS64 with explicitly documented MyOS platform conventions compatible with the selected compiler.
- RISC-V64: Standard RISC-V psABI, initially LP64D where supported.

Keep function-calling conventions independent of system-call conventions and executable formats.

Introduce modular ABI adapters where genuinely required.

Support or prepare for:

- Cdecl.
- Stdcall.
- Thiscall.
- Fastcall.
- Vectorcall.
- Microsoft x64.
- System V AMD64.
- AAPCS64 variants.
- RISC-V standard and vector calling conventions.

Do not implement unnecessary adapters for calling convention keywords that map to the same architecture ABI.

Support typed function-signature information for argument conversion.

Account for:

- Integer arguments.
- Floating-point arguments.
- Vector arguments.
- Stack arguments.
- Stack alignment.
- Shadow space.
- Red-zone requirements.
- Structure passing and return.
- Hidden return-buffer pointers.
- Register preservation.
- Variadic functions where explicitly supported.
- Unwind metadata where required.

Do not assume arbitrary C++ binary interfaces become compatible solely through calling convention translation.

Retain versioned C-compatible interfaces at kernel module and subsystem boundaries.

Perform ordinary user-space function translation in user space.

Do not use ABI adapters as a substitute for foreign CPU architecture emulation.

## Unified CPU execution context

Implement architecture-specific typed register contexts for x86, x64, ARM64 and future RISC-V64.

Use these structures as the foundation for:

- Interrupt handling.
- Exception handling.
- System call handling.
- Thread context switching.
- Debugging.
- User exception delivery.
- Signal delivery.
- Thread suspension and resumption.

Keep architecture-specific frame layouts separate where hardware entry mechanisms differ.

Use shared assembly offset definitions and compile-time layout assertions.

## Register preservation

On entry from user space, preserve all architecturally recoverable application execution state before invoking ordinary C++ code or subsystem-specific handlers.

Perform only the minimal architecture-specific operations required to establish trusted kernel execution and safely capture the original context.

Never use an untrusted application stack as a privileged kernel stack.

Account for hardware modifications performed by the entry instruction itself.

In particular:

- x64 SYSCALL overwrites RCX and R11 and does not automatically switch stacks.
- ARM64 SVC uses exception return and saved processor status registers.
- RISC-V ECALL requires software-managed stack transition and return-address advancement.

Capture all required general-purpose registers, instruction addresses, stack pointers, processor status and thread-local execution state.

Preserve floating-point, SIMD and supported vector state using architecture-appropriate per-thread buffers.

Do not allocate unbounded extended register frames on kernel stacks.

Keep privileged processor control registers under exclusive kernel management.

## System call entry

The architecture entry assembly must not select a Windows, Linux or MyOS syscall implementation before capturing the recoverable CPU context.

After establishing the saved context:

1. Identify the current thread through trusted kernel state.
2. Identify its owning process.
3. Retrieve the assigned execution subsystem and ABI.
4. Retrieve the original caller's security context.
5. Decode arguments using the selected ABI.
6. Validate the original request.
7. Invoke authorised pre-call filters.
8. Resolve the effective native, subsystem or redirected operation.
9. Perform mandatory security validation.
10. Execute the operation.
11. Invoke authorised post-call filters.
12. Encode and validate the result.
13. Apply permitted register changes.
14. Restore the execution context.
15. Return to the originating thread where applicable.

Support blocking system calls and context switching while a syscall remains active.

Account for termination, executable replacement, cancellation, interrupted syscalls and syscall restart behaviour.

## Native syscall ABI

Define an architecture-specific register ABI with architecture-independent operation semantics.

Initially propose:

x64:
- RAX: Syscall number and primary result.
- RDI, RSI, RDX, R10, R8, R9: Arguments.

ARM64:
- X8: Syscall number.
- X0-X5: Arguments.
- X0: Primary result.

RISC-V64:
- A7: Syscall number.
- A0-A5: Arguments.
- A0: Primary result.

Finalise and document status reporting, error conventions, secondary results and preserved register requirements before exposing a stable native SDK.

These assignments are native MyOS conventions and do not imply Linux syscall numbers or semantics.

Support versioned argument structures for complex operations.

## Register snapshot ownership

Maintain three logically separate contexts:

- Immutable original register snapshot.
- Validated working syscall context.
- Kernel-owned return register context.

Do not expose writable pointers to the original trap frame to untrusted components.

R2 subsystem providers receive sanitised copies or structured request representations through kernel-mediated IPC.

Keep the original process identity and security token immutable throughout dispatch.

## Hook result handling

Allow authorised hooks and subsystems to return structured register modification requests.

The kernel must validate all modifications against:

- Assigned syscall ABI.
- Operation-specific output schema.
- Granted permissions.
- Register modification policy.
- Original caller identity.
- Required preserved execution state.

By default, hooks may modify only explicitly authorised arguments and result registers.

Do not allow ordinary syscall hooks to modify instruction pointers, stack pointers, privilege flags, page-table state, kernel memory addresses or other protected control information.

Implement wider execution-context modifications through dedicated authorised debugger, exception and thread-context interfaces.

Never directly restore an arbitrary register frame supplied by an application or R2 provider.

## Context restoration

Restore the preserved execution state according to the selected ABI.

Ensure that only validated syscall outputs differ from the original state, except for architecturally defined clobbers and explicitly authorised execution-context changes.

Validate:

- User instruction addresses.
- User stack addresses.
- Hardware privilege state.
- Processor status flags.
- Segment state where applicable.
- Extended CPU state.
- Return instruction requirements.

Select a safe architecture-specific return mechanism.

Ensure that context restoration cannot elevate a user process into hardware supervisor mode.

## Acceptance tests

Implement tests covering:

- Microsoft x64 and System V ABI translation.
- Stack alignment and shadow-space requirements.
- Integer, floating-point and vector argument preservation.
- Complete recoverable register capture.
- Correct documented syscall clobbers.
- Separate native, Linux and Windows ABI decoding.
- Syscall number collisions between different ABIs.
- Register preservation across blocking syscalls.
- Thread switching while syscall frames remain active.
- Extended CPU state isolation.
- Nested interrupts during kernel execution.
- Rejection of unauthorised register modifications.
- Rejection of forged privilege transitions.
- Preservation of the original caller's security context.
- Correct syscall return after authorised redirection.
- Safe handling of process termination and executable replacement.

Keep architecture-specific implementations separate from common scheduling, security and syscall policy.

Do not modify the bootloader to implement any of these runtime mechanisms.

Implement incrementally within the existing roadmap phases, preserve working functionality and report actual build and test results.