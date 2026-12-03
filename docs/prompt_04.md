# Implementation Phase 4 — Executable Identity and Capability-Based Security

Read the repository instructions and existing architecture documentation.

Implement the foundational executable identity and security infrastructure required before enabling unrestricted user-mode execution.

## Logical privilege model

Implement four logical privilege categories:

- R0: Kernel.
- R1: Drivers.
- R2: Subsystems and Restricted Drivers.
- R3: Userland applications, libraries, services and user-mode drivers.

Maintain logical privilege separately from actual CPU execution mode.

Default mapping:

- R0 and R1 execute in hardware supervisor mode.
- R2 and R3 execute in hardware user mode with isolated address spaces.

Do not treat R0/R1 separation as a hardware security boundary.

Do not automatically grant capabilities based on ring membership.

## Executable identity

Extend existing PE32, PE32+, ELF32 and ELF64 inspection interfaces.

Use the proposed native identifiers:

PE Subsystem:

- 0x4D01: KernelMode.
- 0x4D02: RestrictedMode.
- 0x4D03: UserMode.

ELF EI_OSABI:

- 0xE1: KernelMode.
- 0xE2: RestrictedMode.
- 0xE3: UserMode.

Verify relevant identifier collisions and toolchain limitations before adopting these values as final.

Retain standard format identifiers.

Do not modify the UEFI bootloader's standard EFI application subsystem identifier.

The kernel and R1 drivers use the same KernelMode identity.

Authorised loading context determines their assigned logical ring.

## Executable classification

Preserve independently:

- Executable format.
- Machine architecture.
- Binary purpose.
- Target platform.
- Declared execution environment.
- ABI version.
- Original PE subsystem.
- Original ELF OS ABI and ABI version.
- Classification confidence.
- Required execution subsystem.

Do not assume PE always means Windows or ELF always means Linux.

Generic System V ELF binaries may require interpreter inspection, ABI notes, explicit launch policy or additional evidence.

Do not automatically assign unknown binaries to the native MyOS subsystem.

Do not grant kernel execution based on executable headers.

## Host-side ImageTool

Introduce or extend a C# host-side ImageTool compatible with existing ImageBuilder workflows.

Support commands for:

- Inspecting PE and ELF files.
- Validating architecture.
- Stamping native execution environment identifiers.
- Setting native ABI versions.
- Embedding permission manifests.
- Inspecting permission manifests.

Use one authoritative specification for shared numeric identifiers between C++ and C#.

Validate complete header structures and file bounds before modifying binaries.

Apply stamping before executable signing.

Recalculate PE checksums where appropriate.

Do not modify already signed executable contents without invalidating or explicitly replacing the signature.

## Security manifest

Define a compact, versioned binary permission manifest.

Permit developers to maintain manifests using a human-readable representation such as JSON, compiled by host-side tooling.

Do not add a general-purpose JSON parser to the kernel.

Support:

- Application or module identity.
- Required capabilities.
- Optional capabilities.
- Requested resource scopes.
- Requested access masks.
- Manifest version.
- Security policy requirements.

Embed manifests using appropriate PE sections or resources and ELF notes.

Validate all manifest sizes, counts, offsets and strings.

A malformed manifest must never cause permissions to be granted.

A native executable without a manifest receives no optional capabilities.

## Permission registry

Implement an extensible permission registry.

Use stable permission identifiers with human-readable names.

Support categories such as:

- filesystem.read
- filesystem.write
- filesystem.raw
- network.internet
- network.local
- camera.capture
- microphone.capture
- screen.capture
- process.create
- process.inspect
- process.debug
- device.memory.map
- device.interrupt.receive
- device.dma.allocate
- driver.load
- subsystem.register
- syscall.observe
- syscall.filter
- syscall.redirect
- syscall.result.modify

Do not restrict the extensible registry to a single fixed 64-bit bitmask.

Do not automatically grant child permissions based on hierarchical naming.

Only authorised components may register new permission definitions.

## Permission protection levels

Support:

- Baseline.
- Normal.
- Sensitive.
- Administrative.
- TrustedComponent.
- KernelOnly.

Baseline rights must be narrowly defined and limited to essential operations involving the calling process.

Optional security-sensitive capabilities are denied unless explicitly requested and granted.

## Security tokens

Implement kernel-owned security tokens containing:

- Subject identity.
- Process identity.
- Logical privilege ring.
- Execution subsystem.
- User and group identity where implemented.
- Granted capability set.
- Applicable security policy.
- Token generation and lifetime information.

Applications must not directly modify token contents.

## Scoped capability grants

Support grants scoped to:

- Kernel objects.
- Files and directories.
- Storage volumes.
- Devices.
- Processes and threads.
- IPC endpoints.
- Memory regions.
- Network resources.
- Syscalls and native kernel operations.

Track subject, resource, access mask, grant lifetime and revocation state.

Avoid using filenames or raw kernel pointers as security credentials.

Provide opaque, validated kernel handles where appropriate.

## Mandatory authorisation

Implement a common SecurityManager or equivalent interface.

Access decisions must consider:

- Explicit permission request.
- Approved capability grant.
- Logical ring eligibility.
- Resource scope.
- Object access rights.
- Security policy.
- Grant expiry and revocation.

Do not implement authorisation as a simple comparison of ring numbers.

Administrator status must not automatically grant application capabilities.

## Inheritance and delegation

Do not automatically inherit all capabilities when creating a child process.

Support explicitly authorised, attenuated delegation.

Reevaluate security requirements when replacing a process executable.

Loaded libraries must not automatically elevate their host process.

Account for the fact that libraries sharing one address space are not independently isolated security principals.

## Initial approval policy

Do not depend on a graphical permission approval service during early kernel development.

Implement a small trusted configuration-based approval policy initially.

Fail closed when permission approval is unavailable.

Prepare interfaces for a future trusted permission broker.

## Acceptance criteria

- PE and ELF identities normalise consistently.
- Header modifications cannot grant privileges.
- An application without optional grants is denied protected operations.
- A requested but unapproved permission remains denied.
- Granted capabilities cannot access resources outside their scope.
- A process cannot alter its own security token.
- Child processes cannot silently inherit privileged capabilities.
- Ordinary applications cannot acquire kernel-module privileges.
- Malformed permission manifests are rejected safely.
- Existing kernel functionality remains operational.

Document private identifier decisions, manifest format and security guarantees.

Do not claim protection against arbitrary malicious R1 native code sharing supervisor mode with the kernel.

Stop at a stable checkpoint.