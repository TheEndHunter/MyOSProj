# Implementation Phase 6 — Extensible Execution Subsystems

Read the repository instructions and verify that isolated native user-mode execution is operational.

Implement an extensible execution subsystem architecture supporting native MyOS and future foreign operating system compatibility.

## Core principle

All processes and threads remain native MyOS kernel objects.

Compatibility subsystems must not implement independent schedulers, physical memory managers, interrupt systems or process trees.

They translate foreign operating system semantics into common MyOS kernel operations.

## Subsystem registry

Introduce a versioned subsystem registration interface.

Support registration metadata for:

- Subsystem identifier.
- Target platform.
- Supported executable formats.
- Supported machine architectures.
- Supported ABI identifiers and versions.
- Required capabilities.
- Supported execution operations.
- Provider identity.
- Lifecycle state.

The kernel must independently authorise subsystem registration.

Only explicitly authorised components may provide a compatibility subsystem.

Prevent conflicting registrations from silently replacing existing providers.

## Execution environment resolution

Integrate the subsystem registry with executable inspection.

Determine execution environment using:

- PE subsystem identity.
- ELF OS ABI.
- Machine architecture.
- Image purpose.
- Native MyOS identifiers.
- ABI notes.
- Interpreter paths.
- Dynamic dependencies where relevant.
- Explicit administrator or launch policy.

Treat inferred classification as evidence, not proof.

Return explicit errors for ambiguous platforms, unavailable subsystems, unsupported ABIs and unsupported architectures.

Bind the selected execution environment to the process using kernel-owned state.

Do not allow a process to arbitrarily change its syscall personality.

## Subsystem operations

Define interfaces for:

- Process preparation.
- Process creation and destruction notifications.
- Thread creation and destruction notifications.
- Syscall argument decoding.
- Foreign syscall translation.
- Result and error translation.
- Process startup ABI.
- Exception delivery.
- Signal delivery where supported.
- Subsystem-specific resource management.

Preserve the common kernel security model.

## ABI separation

Keep executable format, machine architecture and syscall ABI independent.

Support separate syscall identities for:

- Native MyOS.
- Linux x64.
- Linux i386.
- Linux ARM64.
- Future Linux RISC-V64.
- Windows architecture-specific and version-specific ABIs.

Do not assume Windows syscall numbers are stable across all Windows versions.

Do not dispatch a foreign syscall through the native syscall table solely because the numeric identifier matches.

## Linux compatibility foundation

Introduce a minimal Linux compatibility provider.

Begin with simple statically linked test binaries.

Implement a deliberately limited, documented set of operations such as:

- Process and thread identity.
- Process exit.
- Basic write operations.
- Supported virtual memory operations.
- Basic time queries where available.

Prepare for Linux process startup conventions, auxiliary vectors, signals, file descriptors and futex semantics.

Translate errors into appropriate Linux ABI representations.

Do not claim general Linux binary compatibility.

## Windows compatibility foundation

Introduce a minimal Windows-compatible native API provider.

Design around MyOS-provided compatibility libraries, including a future ntdll-compatible layer.

Keep high-level Win32 functionality in user space where practical.

Prepare for:

- NTSTATUS translation.
- Windows-style object handles.
- Process and thread environment structures.
- Native memory operations.
- Native file operations.
- Windows exception delivery.
- Version-specific syscall tables where necessary.

Do not assume that mapping a PE image and resolving imports is sufficient to run an arbitrary Windows application.

Do not claim full Windows compatibility.

## R2 isolated subsystem providers

Support compatibility providers executing as authorised R2 processes.

Use kernel-mediated IPC and controlled shared memory where appropriate.

Keep mandatory security enforcement in R0.

Use scoped, kernel-issued request identities when a subsystem acts on behalf of another process.

Prevent providers from substituting their own privileges for the originating application's privileges.

Implement bounded request lifetimes, cancellation and provider failure handling.

Do not expose raw kernel pointers through IPC.

Avoid dependency cycles where a compatibility provider requires its own blocked request to complete.

## Foreign application permissions

Allow authorised compatibility providers to request permissions on behalf of foreign applications.

Support launch-time baseline profiles and runtime permission requests.

Requests must identify:

- Original application identity.
- Original process.
- Requested permission.
- Resource scope.
- Reason for the request.
- Requesting subsystem.

The security manager independently evaluates each request.

Do not automatically grant a foreign application all permissions normally available on its original operating system.

Translate permission denials into appropriate foreign ABI errors.

## Acceptance criteria

- Native and foreign execution identities coexist in the same process infrastructure.
- Syscalls with identical numeric identifiers can resolve differently by ABI.
- Unknown or unavailable subsystems cause controlled launch failures.
- Applications cannot forge subsystem identity.
- Compatibility providers cannot grant themselves arbitrary permissions.
- Foreign operations remain subject to common resource access checks.
- A minimal supported Linux test executable runs where the ELF loader permits.
- A minimal supported Windows-oriented test executable runs where the PE loader and compatibility runtime permit.
- Unsupported calls fail explicitly.
- Provider failure does not silently grant access or destabilise the kernel.

Document exact implemented compatibility coverage.

Stop at a stable checkpoint.