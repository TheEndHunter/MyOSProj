# MyOSProj — Kernel, Execution and Security Architecture

Extend the existing MyOSProj architecture while retaining the previously established bootloader, filesystem, executable loading and project organisation requirements.

## Fundamental architecture

- Use a modular monolithic kernel with support for isolated user-mode drivers and compatibility subsystems.
- Maintain one common process manager, thread manager, scheduler, process tree, memory manager, object manager and security manager.
- Do not create independent schedulers or process infrastructures for Linux, Windows or other compatibility subsystems.
- Keep architecture-independent mechanisms separate from architecture-specific implementations.
- Prioritise x64 and ARM64, with future RISC-V64 support.
- Preserve existing x86 compatibility where reasonably practical.
- Continue using MSVC wherever supported.
- Do not introduce an initrd, initramfs or unnecessary second-stage bootloader.
- Preserve the separate EFI, SYS and LIBS volumes.
- Do not move kernel responsibilities back into the bootloader.

## Logical privilege rings

MyOS defines four logical privilege rings:

- R0 — Kernel: core kernel mechanisms and mandatory security enforcement.
- R1 — Drivers: trusted privileged drivers, kernel modules and kernel extensions.
- R2 — Subsystems and Restricted Drivers: isolated system providers, compatibility subsystems and restricted drivers.
- R3 — Userland: applications, shared libraries, ordinary services and user-mode drivers.

These are logical trust and execution categories, not necessarily physical CPU privilege levels.

Default hardware mapping:

- x64: R0/R1 use CPL0; R2/R3 use CPL3.
- ARM64: R0/R1 use EL1; R2/R3 use EL0.
- RISC-V64: R0/R1 use S-mode; R2/R3 use U-mode.

Do not require physical x86 rings 1 and 2.

Do not repurpose ARM EL2/EL3 or RISC-V M-mode for ordinary drivers.

Recognise that unrestricted R1 native code sharing supervisor mode with R0 is part of the trusted computing base. Logical permissions alone cannot isolate malicious privileged native code.

## Native executable identity

Use three custom MyOS execution environment identifiers.

Proposed PE Subsystem values:

- 0x4D01 — KernelMode
- 0x4D02 — RestrictedMode
- 0x4D03 — UserMode

Proposed ELF EI_OSABI values:

- 0xE1 — KernelMode
- 0xE2 — RestrictedMode
- 0xE3 — UserMode

Keep these values consistent across architectures.

Reserve 0x4D00 and 0xE0.

Validate these proposed private identifiers against relevant format and architecture specifications before finalising them. Do not silently change agreed identifiers.

The kernel and kernel drivers share the KernelMode identity. The authorised loading context determines whether an image belongs to R0 or R1.

Keep executable format, architecture, binary purpose, target platform, syscall ABI, declared execution environment and granted privilege independent.

Executable headers are untrusted declarations and must never automatically grant privileges.

Preserve standard PE and ELF identifiers for foreign executable compatibility.

## Security model

Implement default-deny, declarative, capability-based security.

Every optional security-sensitive capability must be explicitly requested and independently authorised.

A permission request may originate from:

- An executable's permission manifest.
- An authorised runtime permission request.
- A compatibility subsystem acting on behalf of an application.
- An authorised capability delegation.

Requesting a capability does not grant it.

Logical rings establish eligibility and maximum authority, not automatic permission grants.

Administrator status must not automatically bypass application capability restrictions.

Use kernel-owned security tokens and scoped capability grants.

Enforce resource ownership, access masks, capability scope, expiry and revocation.

Do not allow child processes, loaded libraries or compatibility subsystems to silently elevate application permissions.

Mandatory security checks must exist within common kernel services, not exclusively at syscall entry.

## Compatibility subsystems

Support extensible execution personalities, including:

- Native MyOS.
- Linux-compatible ABIs.
- Windows-compatible ABIs.
- Future compatibility environments.

Bind an authorised execution environment and syscall ABI to each process.

Do not select syscall tables solely from an application-supplied syscall number, executable format or register value.

Compatibility subsystems translate foreign operating system semantics into common MyOS kernel services.

Keep high-level compatibility code in isolated user space where practical.

Compatibility subsystems must operate using the requesting application's security context when acting on its behalf.

## Syscall interception

Provide managed pre-call and post-call interception facilities at two layers:

1. ABI-specific syscall interception.
2. Common native kernel operation interception.

Support independent permissions for observation, auditing, filtering, argument modification, redirection and result transformation.

Only authorised kernel components and drivers may register privileged native callbacks.

Authorised R2 providers may submit scoped interception decisions through kernel-mediated IPC.

R3 applications cannot install privileged callbacks or arbitrary syscall redirections.

Do not implement interception by patching syscall tables, interrupt descriptor tables, executable kernel memory or arbitrary function pointers.

Preserve original caller identity throughout translation and redirection.

Revalidate the final effective operation, resource and security context after any permitted modification.

Post-call interception must not reverse mandatory security denials or misrepresent irreversible side effects.

## Implementation rules

Work incrementally.

Inspect the current working tree before editing.

Preserve existing functionality and build configurations.

Do not introduce hosted runtime dependencies into kernel code.

Do not implement unsupported architectures using success-returning placeholder functions.

Document unsupported functionality explicitly.

Build and test each implementation phase wherever possible.

Do not claim unperformed tests.

Do not automatically commit or push changes.

Maintain docs/ARCHITECTURE_ROADMAP.md and docs/KERNEL_EXECUTION_ROADMAP.md as implementation records.