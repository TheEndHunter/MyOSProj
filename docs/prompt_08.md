# Implementation Phase 8 — Driver Isolation and Runtime Permission Management

Read the repository instructions and verify that process isolation, subsystem registration, capabilities and syscall interception are operational.

Implement the remaining infrastructure required to support the four-ring driver and application security architecture.

## Driver execution classes

Support three driver execution environments:

R1 — Trusted kernel-mode drivers.

R2 — Isolated restricted drivers and system providers.

R3 — Ordinary user-mode drivers operating within explicitly granted permissions.

Do not assume every driver requires kernel-mode execution.

Retain boot-critical drivers in the kernel until their dependencies can be satisfied safely.

## Driver manager

Implement driver registration and lifecycle management.

Track:

- Driver identity.
- Module identity.
- Execution environment.
- Assigned logical ring.
- Required and granted permissions.
- Assigned devices.
- Active hardware resources.
- Interrupt registrations.
- DMA mappings.
- IPC endpoints.
- Outstanding operations.
- Dependent services.
- Driver state and lifetime.

Use a versioned driver ABI.

Keep environment-specific interfaces separate from portable driver operations.

## Restricted hardware access

Provide controlled access to:

- Assigned devices.
- Explicit MMIO ranges.
- Device configuration operations.
- Interrupt notifications.
- DMA-capable buffers.
- Device-specific IPC endpoints.

Do not grant unrestricted physical memory mapping.

Do not expose arbitrary I/O ports to untrusted user processes.

Constrain mappings to the actual assigned device resources.

Ensure device capabilities cannot be reused after reassignment or removal.

## DMA isolation

Introduce an architecture-independent IOMMU interface.

Prepare implementations for supported:

- Intel VT-d.
- AMD IOMMU.
- ARM SMMU.
- Future RISC-V IOMMU.

Detect hardware availability.

Do not allow untrusted drivers to control unrestricted DMA-capable devices without adequate isolation.

Where isolation is unavailable, use trusted kernel-mediated operations or deny unsafe device assignment.

Do not treat ordinary virtual address-space isolation as protection against arbitrary DMA.

## Driver failure and restart

Support controlled termination of restricted and user-mode driver processes.

Handle:

- Outstanding I/O cancellation.
- Interrupt masking and release.
- DMA teardown.
- Device quiescing or reset.
- Shared-memory revocation.
- Handle closure.
- Dependent service notification.

Do not reuse DMA buffers while devices may still access them.

Do not claim arbitrary R1 kernel faults can be recovered safely.

## Runtime permission requests

Implement a kernel-managed permission request mechanism.

Support requests initiated by:

- Native applications.
- Authorised compatibility subsystems.
- Restricted drivers.
- Trusted system providers.

Identify the original requesting security subject.

Distinguish required and optional permissions.

Do not automatically grant permissions because they have been requested.

Permit only policy-authorised capabilities to reach the approval stage.

## Trusted permission broker

Introduce a trusted R2 permission broker or equivalent service.

The kernel remains responsible for creating, validating and enforcing permission decisions.

The broker may obtain user or administrator approval but must not independently modify kernel security tokens.

Support approval outcomes such as:

- Deny.
- Allow once.
- Allow for process lifetime.
- Allow for login session.
- Allow temporarily.
- Allow persistently.
- Allow for assigned device lifetime.

Prevent requesting applications from spoofing or approving their own permission requests.

Avoid permission prompts while holding kernel locks or resources required by the broker.

If approval is unavailable, fail closed.

## Permission persistence

Implement protected persistent permission storage.

Associate permissions with verified application or module identity, not merely filename or path.

Distinguish user-specific permissions from administrator and system policy.

Prevent unauthorised modification of stored grants.

Reevaluate grants when executable identity or relevant security metadata changes.

## Capability revocation

Implement runtime revocation.

Track active handles, operations and resource mappings associated with a grant.

Prevent revoked capabilities from authorising new operations.

Cancel or terminate ongoing operations where the resource supports revocation.

Define resource-specific behaviour for operations that cannot safely be reversed.

Ensure revocation propagates to delegated grants where required.

## Executable and module trust

Prepare executable and manifest integrity verification.

Introduce trusted publisher or installation policy interfaces.

Signatures must cover executable contents and permission declarations.

A valid signature establishes identity and integrity, not automatic permission grants.

Require appropriate trust policy for R1 privileged native modules.

Do not enable unrestricted loading of unverified kernel drivers.

## Security auditing

Record relevant events, including:

- Permission requests.
- Approval and denial.
- Capability grants.
- Capability delegation.
- Revocation.
- Driver loading and unloading.
- Subsystem registration.
- Privileged interception registration.
- Syscall redirection.
- Device assignment.
- Security violations.

Protect audit records from ordinary application modification.

Avoid excessive collection of sensitive user data.

## Acceptance criteria

- Restricted drivers run outside hardware supervisor mode.
- Drivers cannot access unassigned device resources.
- Ordinary user-mode drivers receive no implicit system-wide permissions.
- Applications can request additional permitted capabilities.
- Denied permissions remain denied.
- Compatibility providers cannot grant permissions to themselves or their clients.
- Revocation prevents further protected access.
- Persistent grants cannot be inherited by an unrelated replacement executable.
- Driver failure does not automatically destabilise the kernel.
- DMA isolation limitations are accurately reported.
- Unverified privileged modules are rejected according to the configured trust policy.

Document the final logical privilege model, security guarantees, remaining limitations and supported hardware.

Stop at a stable checkpoint.