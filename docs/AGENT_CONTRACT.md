# Agent execution contract

Implement exactly one assigned task from `Tasks/`. Use the repository checkout, this short contract and the task file. Read only the architecture sections needed for this task; do not load the entire backlog.

1. Read `docs/task-manifest.json`, its `parityPolicy`, `verificationPolicy`, and the complete assigned task entry. Use `architectureScope`, `requiredArchitectures`, `architectureStatus`, `parityScopeNote`, `parityRelatedTasks`, `parityGaps`, and any edge-specific `prerequisiteGates` together with the task file. `parityScopeNote` supplements and overrides conflicting older architecture-only wording, but does not change unrelated task boundaries. Only `prerequisites` define the execution DAG; `prerequisiteGates` may narrow the evidence required on an existing edge, never remove it. Parity links are tracking links. A backend task may pass within its named architecture without passing its shared checkpoint.
2. Run `git rev-parse HEAD` and `git status --short`. Verify task prerequisites by merged code and evidence. Start from pinned baseline or a descendant; preserve local changes. If already implemented, run the acceptance checks and report VERIFIED, not a rewrite.
3. Inspect named source anchors and actual `.vcxproj`/filters; proposed names are not existing APIs. Before editing, inspect both x64 and ARM64 implementations and decide what is shared, backend-specific, hardware-conditional or architecture-exclusive. Use common policy where practical and native mechanisms behind common interfaces. Use freestanding C++/assembly and existing status/ownership/locking conventions. Add architecture-conditioned project inputs as needed. No hosted dependencies in kernel.
4. Follow numbered steps in order. Keep kernel-owned descriptor/page/syscall tables private, identity kernel-derived, grants scoped/default-deny, W^X, user copies validated, IRQ paths bounded and allocation-free as appropriate. Never publish before validation or reclaim while CPU, DMA, callback, mapping or IPC references remain. Unsupported must be explicit, not fake success.
5. Test the task's acceptance cases on every `requiredArchitectures` entry. Shared and hardware-conditional tasks require applicable x64 and ARM64 evidence; paired-backend tasks require only their named architecture, with overall parity left to the manifest checkpoint gate. Design-only tasks must state why runtime is not required. B01/B02 define the native VS MSBuild and runtime workflows; distinguish builds from runtime, hardware SKIPs from PASS, and historical from fresh evidence. Record exact configuration, artifacts, results, blockers and logs. Do not run full integration matrices on every small task unless its gate requires them.
6. Stop when scoped acceptance checks are complete. If a prerequisite is absent or a decision changes public ABI/security, report BLOCKED instead of inventing a second interface. Do not mark a shared feature VERIFIED until both required architectures meet applicable acceptance criteria; do not push/merge without permission.

Report: task ID; base/final SHA; files changed; steps completed; architecture-independent functionality; per-architecture implementation/build/runtime status; exact commands and results (PASS/FAIL/SKIP/BLOCKED); architecture-exclusive or hardware-dependent limits; remaining `parityGaps`; API or ownership changes; follow-up task IDs. Status: READY only when prerequisites are verified, IMPLEMENTED_UNVALIDATED if required evidence is missing, VERIFIED only when scoped criteria pass. A backend VERIFIED status does not close its shared parity checkpoint.

## Capability-specific implementation and activation gates

- The top-level task status remains authoritative for complete task verification. By default, every prerequisite edge requires the prerequisite task to be `VERIFIED`. A task may relax only a named existing edge through an explicit `prerequisiteGates` entry; omitted edges remain strict.
- Supported gate types are `completeTask` and `capabilityEvidence`; prerequisite gates explicitly declare the `implementation` purpose. A `completeTask` gate requires `VERIFIED`. A `capabilityEvidence` gate names the exact capability, provider task, architecture and required evidence levels. Evidence from a different architecture or capability cannot satisfy it.
- Keep implementation completeness (`architectureStatus.implementation`) distinct from interface, build, synthetic, emulator-runtime, physical-hardware and security evidence. A hardware `SKIP` and a synthetic PASS are never physical-hardware PASS. `NOT_ASSESSED`, `PARTIAL`, `BLOCKED` and failed evidence do not satisfy a passing gate.
- Passing an implementation gate grants permission to implement only. It does not activate or authorize use of the feature. Production activation defaults to `DISABLED`; security-sensitive functionality additionally requires every applicable runtime and security gate for its required architectures, plus explicit activation review. These gates do not grant privilege, capabilities, mappings, DMA authority or interrupt ownership.
- Record deferred verification with the task, architecture, exact capability, current status and evidence, missing evidence, reason, required environment, acceptance criteria, affected functionality, activation restrictions and a follow-up task or verification record. Preserve the deferred criteria in the owning task document.
- Validate task IDs, prerequisite references, capabilities, gate types/purposes, architecture scopes/statuses, dependency cycles/waves, evidence applicability and deferred-verification retention with `scripts/validate-task-manifest.ps1`; run `scripts/test-validate-task-manifest.ps1` for isolated validator regression fixtures. The validator reports implementation eligibility, activation eligibility/state and full task status separately. Legacy task IDs absent from the manifest may be resolved through `TASK_INDEX.md` and the matching task document, but only explicit `VERIFIED` status in both sources satisfies a strict task gate. Never infer completion from a source file existing. A scoped gate result does not imply the whole manifest is valid; resolve every global validation error before treating it as validated.

Parallel work: distinct worktrees and build outputs; one integration owner for Kernel.cpp, project files, shared ABI, dispatcher, VMM and SecurityManager. Waves are prerequisite ordering, not conflict-free scheduling.


# Mandatory x64 and ARM64 Feature Parity Policy

## 1. Primary target architectures

x64 and ARM64 are equal, first-class target architectures for MyOSProj.

Neither architecture is to be treated permanently as the primary reference implementation with the other treated as an optional or secondary port.

All new kernel functionality must maintain functional feature parity between x64 and ARM64 wherever technically possible.

x86 and RISC-V64 remain supported or planned architecture targets according to their existing implementation roadmaps, but their incomplete support must not prevent progress on x64 and ARM64.

## 2. Functional equivalence

Feature parity means equivalent functionality, behaviour, security guarantees and common API contracts.

It does not require identical assembly instructions, hardware mechanisms, internal data structures or binary layouts.

Use architecture-independent implementations wherever possible.

Where architecture-specific mechanisms are required, implement separate backends behind a shared interface.

Examples include:

- x64 APIC and ARM64 GIC interrupt controllers.
- x64 page tables and ARM64 translation tables.
- x64 SYSCALL and ARM64 SVC entry.
- x64 XSAVE/FXSAVE and ARM64 FP/SIMD context preservation.
- x64 INIT/SIPI and ARM64 PSCI secondary processor startup.
- x64 TLB invalidation and ARM64 TLBI operations.

## 3. Mandatory implementation assessment

Before implementing or modifying any feature, determine:

1. Whether the feature already exists on x64.
2. Whether the feature already exists on ARM64.
3. Whether the feature can be implemented using common architecture-independent code.
4. Whether separate architecture-specific backends are required.
5. Whether the feature depends on optional CPU or platform capabilities.
6. Whether either architecture currently has a genuine implementation or validation blocker.

Do not assume that an architecture lacks a feature merely because its implementation uses a different hardware mechanism.

Inspect existing source code before creating new interfaces or duplicating implementations.

## 4. New feature implementation

When adding a feature that applies to both architectures:

- Define or extend the common interface first.
- Implement shared policy and behaviour once.
- Implement the necessary x64 backend.
- Implement the necessary ARM64 backend.
- Preserve equivalent error handling and security requirements.
- Add both architecture implementations to the relevant build configurations.
- Add common diagnostics and architecture-specific diagnostics where necessary.

Where implementation must be split into separate tasks, keep the corresponding architecture tasks within the same development checkpoint.

Do not silently defer ARM64 functionality indefinitely after completing x64, or vice versa.

## 5. Architecture-specific exceptions

Certain functionality is genuinely exclusive to a processor architecture, CPU extension or hardware platform.

Such functionality may be implemented independently when appropriate.

Examples include:

- x86/x64 port-mapped I/O.
- GDT, IDT and TSS management.
- x87 floating-point instructions.
- Intel AVX and AVX-512.
- ARM64 SVE, SVE2 and SME.
- ARM64 pointer authentication.
- Architecture-specific interrupt-controller features.

For each exception, document:

- The affected feature.
- Supported architectures.
- Required CPU or platform capabilities.
- Why direct feature parity is inappropriate.
- Whether equivalent higher-level functionality exists.
- Behaviour when the feature is unavailable.
- Any required fallback mechanism.

Do not introduce unnecessary software emulation solely to claim feature parity.

## 6. Architecture and hardware capability discovery

Distinguish architecture support from actual hardware support.

A feature may be implemented for an architecture but unavailable on a particular processor or platform.

Use validated CPU feature discovery and firmware or device discovery where required.

Do not assume:

- Every x64 processor supports AVX, XSAVE or invariant TSC.
- Every ARM64 processor supports SVE, SME or pointer authentication.
- Every ARM64 platform uses the same interrupt controller or UART.
- Every machine has an IOMMU.
- Every processor supports identical paging configurations.

Expose optional functionality through explicit capability queries and validated configuration.

Unsupported functionality must return an appropriate unsupported status.

Never return fabricated success.

## 7. Security parity

Both architectures must provide equivalent kernel security guarantees wherever supported by their hardware.

Maintain parity for:

- User/kernel memory isolation.
- Writable/executable memory restrictions.
- Guarded stacks.
- Safe user-memory access.
- Kernel-owned exception and syscall entry.
- Validated execution-context restoration.
- Process isolation.
- Capability enforcement.
- Object and handle ownership.
- DMA memory lifetime.
- Cross-CPU memory synchronisation.
- Logical R0–R3 privilege classification.

Where equivalent hardware security features differ, use the appropriate native mechanism.

Do not weaken one architecture's security requirements merely because its backend is incomplete.

An unavailable security prerequisite must prevent the dependent operation from being enabled unless an explicitly approved alternative provides equivalent protection.

## 8. Common ABI and service contracts

Public architecture-independent kernel interfaces should retain equivalent:

- Functionality.
- Operation semantics.
- Status codes.
- Ownership rules.
- Resource lifetimes.
- Security checks.
- Synchronisation requirements.
- Failure behaviour.

Native function-calling conventions and architecture-specific syscall register layouts may differ.

Keep architecture-specific register structures separate from portable operation and service contracts.

Shared IPC, driver manifests, executable metadata, typed interfaces and other wire formats must not accidentally depend on architecture-specific pointer sizes, packing or compiler layouts.

## 9. Build validation

For any change affecting shared kernel functionality, validate the applicable configurations:

- x64 Debug.
- x64 Release.
- ARM64 Debug.
- ARM64 Release.

Use native Visual Studio MSBuild with the correct developer environment.

Preserve existing architecture-conditioned assembly inputs and compiler settings.

Do not claim that a feature works on ARM64 simply because the x64 build passes.

Do not claim that a feature works on x64 simply because the ARM64 build passes.

If a configuration cannot be built, record the exact blocker and affected functionality.

## 10. Runtime validation

Where a feature is expected to operate on both architectures, provide equivalent runtime diagnostics for both.

Use:

- Existing x64 QEMU regression configurations, including max and qemu64.
- Existing ARM64 QemuRunner and Visual Studio configurations.
- Additional architecture-specific configurations when required.

Tests should exercise equivalent behaviour rather than require identical implementation details.

Maintain shared diagnostic names wherever the tested contract is equivalent.

Architecture-specific tests must explicitly report why they are unavailable on another architecture.

Distinguish:

- PASS.
- FAIL.
- SKIP — unsupported hardware.
- SKIP — architecture-exclusive.
- BLOCKED — missing prerequisite.
- IMPLEMENTED_UNVALIDATED.

Compilation alone is not runtime validation.

A shared feature must not be marked fully VERIFIED unless its required architecture-specific implementations and acceptance criteria have been satisfied.

## 11. Temporary feature disparity

Temporary disparity is permitted when required by:

- Missing architecture prerequisites.
- Toolchain limitations.
- Firmware or platform limitations.
- Hardware availability.
- Separate implementation tasks.
- Outstanding runtime validation.

Every temporary disparity must have:

- A documented reason.
- An affected architecture.
- An explicit implementation or validation status.
- A corresponding follow-up task identifier.
- Defined acceptance criteria.
- A recorded dependency or blocker.

Do not allow temporary architecture gaps to become undocumented permanent limitations.

## 12. Multi-core execution

Implement SMP using a shared architecture-independent CPU manager, scheduler and memory synchronisation contract.

Provide architecture-specific secondary CPU startup, IPI, timer, CPU-local storage and TLB invalidation backends.

Maintain equivalent:

- CPU inventory.
- Processor lifecycle.
- Per-CPU execution state.
- CPU affinity.
- Thread migration.
- Concurrent scheduling.
- Remote wakeup.
- Cross-CPU memory ownership.
- TLB synchronisation.
- Failure handling.

Do not enable concurrent scheduling on an architecture before its required memory and synchronisation mechanisms are safe.

## 13. Regression prevention

Whenever an existing shared feature is modified:

- Check both architecture implementations.
- Review common and architecture-specific interfaces.
- Preserve previously supported functionality.
- Update equivalent diagnostics.
- Run relevant builds and runtime tests.
- Document any newly introduced disparity.

Do not fix an architecture-specific defect by disabling the feature on the other architecture.

Do not duplicate shared implementation logic unnecessarily.

## 14. Task completion requirements

Every task completion report must include:

- Architecture-independent functionality implemented.
- x64 implementation status.
- ARM64 implementation status.
- Actual build results for each architecture.
- Actual runtime results for each architecture.
- Architecture-exclusive functionality.
- Hardware-dependent limitations.
- Outstanding parity gaps.
- Follow-up task identifiers.

Where a task applies to both architectures, use architecture-specific completion statuses alongside its overall status.

The overall task must not conceal an incomplete or unvalidated architecture implementation.

## 15. Architectural rule

Implement common policy once.

Implement architecture-specific mechanisms behind common interfaces.

Preserve equivalent functionality, behaviour, security and ownership guarantees across x64 and ARM64.

Where parity is genuinely impossible or inappropriate, make the difference explicit, discoverable, documented and independently testable.