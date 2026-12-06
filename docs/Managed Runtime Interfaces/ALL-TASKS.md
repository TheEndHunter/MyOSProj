# MyOSProj — Complete task specifications


**Baseline:** `91232f6` · 6 December 2026.  
**111 individual implementation/validation tasks in 15 workstreams.** This is a planning pack, not changes to the source repository. Use [BASELINE.md](BASELINE.md) for verified source context and [AGENT-CONTRACT.md](AGENT-CONTRACT.md) for shared implementation requirements.

## How to assign a task

Give the agent the repository checkout, `AGENT-CONTRACT.md`, `BASELINE.md`, [IMPLEMENTATION-CONTRACTS.md](IMPLEMENTATION-CONTRACTS.md) (relevant sections) and one selected `tasks/ID-*.md` file. Ask it to implement just that task, check its prerequisites, run tests and return the completion report. The tasks are separately scoped, not dependency-free; do not run agents concurrently against the same source files or shared build outputs without separate worktrees and an integration reviewer. Use the topological waves below as a dependency aid, not permission to blindly parallelize. Task IDs are planning IDs, not official repository phases. Re-check current source before each assignment.

Suggested prompt:

> Implement only task <TASK-ID> from the provided work package. Read AGENT-CONTRACT.md and BASELINE.md, plus the relevant section of IMPLEMENTATION-CONTRACTS.md. Verify prerequisites in the current repository. Follow the steps in order, add the acceptance tests and record exact build/runtime evidence. Do not weaken security or mark untested functionality complete. If blocked, identify the missing dependency and stop. Do not modify unrelated features or push without approval.

## Workstream index

| Workstream | Tasks | Contents |
|---|---:|---|
| [Build, boot and regression validation](01-build-boot.md) | 5 | B series |
| [Virtual memory and allocation](02-memory.md) | 7 | M series |
| [Exceptions and interrupts](03-interrupts.md) | 5 | I series |
| [Scheduler, lifecycle and worker services](04-scheduling.md) | 8 | S series |
| [User execution and syscalls](05-user-syscalls.md) | 7 | U series |
| [SMP and architecture portability](06-smp.md) | 7 | P series |
| [Storage, VFS and DMA](07-storage.md) | 13 | F series |
| [Executable loader and ABI](08-executables.md) | 8 | L series |
| [Kernel objects, handles and capabilities](09-objects.md) | 5 | O series |
| [Shared memory and ownership](10-shared-memory.md) | 8 | H series |
| [IPC and runtime transitions](11-ipc.md) | 4 | C series |
| [Modules and drivers](12-drivers.md) | 6 | D series |
| [System types and interoperability](13-types.md) | 8 | T series |
| [Managed runtime and GC integration](14-managed-runtime.md) | 14 | R series |
| [Compatibility and future architecture work](15-future-compatibility.md) | 6 | X series |

## Suggested immediate focus

Start B01/B02, M01–M04, I01–I03 and scheduler lifecycle work S01–S06. Then reach a controlled x64 user-mode and native syscall milestone U01–U05; keep the current disabled syscall path until then. In parallel, validate storage (F01–F09), build ARM64 (B03) and design type/driver ABI (O01/L01/D01). Begin object/handle work as soon as its lifecycle prerequisites are in place; use it for IPC and shared memory before actual managed runtime ports. SMP enablement requires per-CPU resources and shootdown; shared memory can be tested on single CPU first with an explicit feature gate. Later branches R09/R11 are substantial external runtime ports, so treat them as feasibility gates that generate smaller port-specific tickets after a pinned upstream version is selected.

## Dependency waves

A wave means all named prerequisite tasks belong to earlier waves; tasks within a wave may still conflict in source files. Run only tasks whose prerequisites are actually validated.

**Wave 1:** [B01](tasks/B01-restore-reproducible-build-matrix.md)

**Wave 2:** [B02](tasks/B02-automate-kernel-regression-captures.md), [B03](tasks/B03-fix-arm64-efi-build-and-boot-baseline.md), [B04](tasks/B04-audit-boot-handoff-and-optional-resources.md), [B05](tasks/B05-freestanding-crt-and-dependency-audit.md), [L01](tasks/L01-common-executable-image-contract.md), [M01](tasks/M01-virtual-address-range-reservation.md), [O01](tasks/O01-common-kernel-status-and-compact-abi-definitions.md)

**Wave 3:** [F01](tasks/F01-deterministic-disk-image-and-ahci-read-validation.md), [I01](tasks/I01-exception-and-interrupt-source-catalogue.md), [L02](tasks/L02-pe32-and-pe32-image-validation.md), [L03](tasks/L03-elf32-and-elf64-image-validation.md), [L08](tasks/L08-myos-abi-metadata-and-toolchain-probes.md), [M02](tasks/M02-commit-decommit-and-protection-changes.md), [M03](tasks/M03-guarded-kernel-stacks.md), [S01](tasks/S01-persistent-kernel-idle-and-worker-execution.md)

**Wave 4:** [D01](tasks/D01-driver-abi-and-privilege-domain-specification.md), [F02](tasks/F02-partition-parser-and-block-cache-adversarial-tests.md), [I02](tasks/I02-source-aware-irq-acknowledgment.md), [I03](tasks/I03-nmi-and-fatal-exception-diagnostics.md), [I04](tasks/I04-interrupt-module-lifetime-and-deferred-dispatch.md), [I05](tasks/I05-arm64-exception-entry-and-gic.md), [L04](tasks/L04-common-image-mapper-and-relocations.md), [M04](tasks/M04-safe-user-memory-copy-primitives.md), [M05](tasks/M05-refcounted-physical-backing-for-shared-mappings.md), [M07](tasks/M07-remove-identity-map-lifetime-assumptions.md), [P07](tasks/P07-legacy-x86-scope-and-risc-v64-bootstrap-plan.md), [S02](tasks/S02-timed-wait-hardening-and-common-time-conversions.md), [S04](tasks/S04-kernel-work-queues.md)

**Wave 5:** [F03](tasks/F03-fat12-16-32-read-validation.md), [F04](tasks/F04-exfat-read-validation-and-hardening.md), [F05](tasks/F05-ext2-and-clean-ext3-validation.md), [F11](tasks/F11-dma-timeout-recovery-and-device-quiescence.md), [L06](tasks/L06-pe-imports-exports-and-elf-dynamic-linking.md), [M06](tasks/M06-executable-publication-and-instruction-cache-sync.md), [S03](tasks/S03-bounded-deadline-manager.md), [S05](tasks/S05-user-thread-and-scheduler-context-model.md), [S07](tasks/S07-arm64-scheduler-runtime-validation.md)

**Wave 6:** [F06](tasks/F06-ext4-extent-and-feature-coverage.md), [F09](tasks/F09-vfs-mount-handle-and-path-lifetime.md), [P01](tasks/P01-x64-cpu-discovery-and-per-cpu-state.md), [S06](tasks/S06-process-exit-and-fault-cleanup-state-machine.md), [S08](tasks/S08-scheduler-scale-and-waitable-thread-joins.md), [U01](tasks/U01-prepare-x64-trusted-user-entry-frames.md)

**Wave 7:** [F07](tasks/F07-ext4-indexed-directories-and-metadata-checksums.md), [F13](tasks/F13-writable-filesystem-and-storage-policy.md), [O02](tasks/O02-kernel-object-and-handle-manager.md), [P02](tasks/P02-x64-ap-startup-and-per-cpu-interrupt-resources.md), [U02](tasks/U02-recoverable-user-exceptions.md)

**Wave 8:** [D02](tasks/D02-static-module-registry-and-service-table.md), [F08](tasks/F08-ext-journal-recovery-design-and-read-only-replay.md), [O03](tasks/O03-wrap-native-threads-events-and-processes-as-typed-objects.md), [O04](tasks/O04-asynchronous-operation-objects-and-completion-queues.md), [O05](tasks/O05-capability-enforcement-for-resource-objects.md), [P03](tasks/P03-smp-scheduler-and-lock-audit.md), [P04](tasks/P04-smp-tlb-shootdown-and-address-space-quiescence.md), [T01](tasks/T01-system-type-registry.md), [U03](tasks/U03-first-isolated-x64-user-program.md)

**Wave 9:** [C01](tasks/C01-ipc-endpoint-and-bounded-message-queues.md), [D03](tasks/D03-trusted-dynamic-module-loading.md), [D04](tasks/D04-driver-lifecycle-quiescence-and-update.md), [F12](tasks/F12-dma-scatter-gather-and-iommu-groundwork.md), [H01](tasks/H01-opaque-shared-memory-object-descriptor.md), [L05](tasks/L05-native-executable-process-launch.md), [P05](tasks/P05-smp-time-and-preemption-validation.md), [P06](tasks/P06-arm64-smp-and-tlb-backend.md), [T02](tasks/T02-versioned-typed-value-and-interface-contract.md), [U04](tasks/U04-secure-native-x64-syscall-entry.md), [U07](tasks/U07-arm64-user-mode-and-syscall-entry.md)

**Wave 10:** [C04](tasks/C04-runtime-notification-and-subscription-delivery.md), [H02](tasks/H02-unique-process-participant-and-reverse-index.md), [L07](tasks/L07-tls-crt-and-unwind-contract.md), [T03](tasks/T03-blittability-and-bounded-conversion-plans.md), [T06](tasks/T06-managed-system-object-factory-protocol.md), [U05](tasks/U05-kernel-syscall-service-registration-and-abi-table.md), [X05](tasks/X05-risc-v64-architecture-implementation-planning-gate.md)

**Wave 11:** [D06](tasks/D06-loadable-exception-interrupt-and-syscall-policy-modules.md), [F10](tasks/F10-capability-gated-vfs-syscalls.md), [H03](tasks/H03-map-borrow-and-revoke-shared-memory.md), [H08](tasks/H08-conservative-cross-runtime-strong-ownership-cycle-checks.md), [R01](tasks/R01-runtime-registry-and-trusted-process-attributes.md), [T05](tasks/T05-reusable-transition-stub-generation-and-cache.md), [U06](tasks/U06-process-thread-memory-event-native-syscalls.md), [X03](tasks/X03-32-bit-compatibility-feasibility-and-gating.md)

**Wave 12:** [C03](tasks/C03-transition-provenance-and-callback-deadlock-control.md), [H04](tasks/H04-owner-exit-and-explicit-release-recovery.md), [H07](tasks/H07-exclusive-buffer-ownership-transfer.md), [R02](tasks/R02-managed-heap-region-registry.md)

**Wave 13:** [C02](tasks/C02-ipc-copy-borrow-share-and-move-attachments.md), [H05](tasks/H05-bounded-kernel-custodianship.md), [R03](tasks/R03-heap-telemetry-and-memory-budgets.md)

**Wave 14:** [D05](tasks/D05-r2-isolated-driver-and-subsystem-hosting.md), [H06](tasks/H06-secure-reclamation-and-quarantine.md), [R04](tasks/R04-memory-pressure-protocol.md), [R05](tasks/R05-managed-shared-memory-lifecycle-adapter-contract.md), [T04](tasks/T04-typed-ipc-and-native-typed-service-calls.md)

**Wave 15:** [R06](tasks/R06-system-gc-coordinator-worker.md), [T07](tasks/T07-opaque-exported-object-proxies.md), [T08](tasks/T08-binding-idl-generator.md), [X01](tasks/X01-windows-compatibility-subsystem-groundwork.md), [X02](tasks/X02-linux-compatibility-subsystem-groundwork.md), [X04](tasks/X04-future-webassembly-adapter-feasibility.md)

**Wave 16:** [R07](tasks/R07-gc-aware-scheduler-service-classes.md), [R09](tasks/R09-minimal-net-port-feasibility-and-native-host.md), [R11](tasks/R11-minimal-jvm-port-feasibility-and-native-host.md)

**Wave 17:** [R08](tasks/R08-adaptive-collection-policy-and-benchmarks.md), [R10](tasks/R10-net-runtime-integration-and-managed-api-bindings.md), [R12](tasks/R12-jvm-runtime-integration-and-managed-api-bindings.md)

**Wave 18:** [R13](tasks/R13-cross-runtime-interoperability-end-to-end.md)

**Wave 19:** [R14](tasks/R14-managed-r2-driver-pilot.md), [X06](tasks/X06-optional-restricted-managed-privileged-runtime-research.md)

## Milestone acceptance gates

| Gate | Minimum evidence |
|---|---|
| Baseline | B01/B02 repeatable x64 tests; explicit ARM64/Win32 build status |
| Safe native execution | M03/M04, S06, U03/U04/U05, L05; user isolation, fault containment, checked syscall and clean exit |
| SMP | P01–P05: remote invalidation, concurrent scheduling and monotonic time tests on multiple CPUs |
| Kernel services | O02/O05/O04 and C01: stale-safe typed handles, scoped capability, completion and IPC tests |
| Shared lifetime | H01–H08: unique process retention, ownership transfer, weak custody, cycle denial, quarantine and zeroing |
| Modules | D01–D06: trusted ABI, dependency/lifetime, isolation and unload tests |
| Typed interoperability | T01–T08: validated schema, copy/marshal/move, proxy/factory and binding tests |
| Managed runtime | R01–R06 first with mock adapters; R09–R13 only claim actual CLR/JVM execution when tested |

Scope and limitations: not an exhaustive specification of all possible OS features. Proposed algorithms, API names and deadlines require integration review; future feasibility tasks explicitly stop at design/prototype or generate follow-up subtasks. Source paths are anchored in the reviewed checkpoint where known, otherwise labelled by subsystem/proposed path. No independent build or source modification was performed.

---

# Agent operating contract — read before every task

Baseline: `91232f6cdc160c54bfc637d217c10fdc7fe4d409` (6 Dec 2026). Repository: `TheEndHunter/MyOSProj`. The working tree is authoritative; task paths that name proposed modules are suggestions, not existing files. Do not undo newer changes. If prerequisites are not demonstrably complete, report BLOCKED rather than building their replacements. Task IDs below are planning IDs, not existing official phase numbers.

## Execution instructions
1. Read `README.md` and this contract. Open the requested task only, then inspect the actual source and relevant project files. Check `git status`, current commit and prerequisite evidence; do not discard user changes. Do not implement unrelated work.
2. Use an isolated branch or worktree if available; do not push or merge unless explicitly instructed. Keep existing code style, namespace, custom typedefs, freestanding constraints and architecture guards. New `.cpp`, `.h` and assembly sources must be included in relevant project files/filters; coordinate shared project edits at merge time. Prefer small, reviewable commits.
3. Implement in the ordered steps given. If task spans multiple internal steps, finish and test each before the next. Preserve existing public numeric IDs and ABI; add new versions rather than silently breaking clients. New APIs named in the plan are proposed: adapt names to existing conventions without changing behavior. Do not invent successful backend implementations for unsupported architectures.
4. Add a targeted deterministic positive test, at least one negative test and failure/rollback coverage when allocating, transferring or releasing resources. Use existing KTest diagnostics in `Kernel/Kernel.cpp` where appropriate; isolate destructive/fatal cases in separate opt-in QEMU runs. Host tests are preferred for pure parsers. Build actual affected targets with native VS MSBuild; report missing tooling separately from code errors. Run x64 QEMU q35/OVMF `-cpu max` and `-cpu qemu64` where applicable. Never assert a run occurred unless you have the log. Earlier 70 KTest lines are baseline evidence, not a required unchanged count; new tests can increase it.
5. Update only the relevant roadmap section and task completion record. Include exact test/build commands, results, skipped and blocked configurations, changed files and unresolved concerns. Finish with clean incremental build where possible; do not commit generated outputs, logs containing secrets, or unrelated edits. If a required test cannot run, mark implementation UNVALIDATED/BLOCKED, not complete. Do not substitute compile checks for runtime tests.

## Security and architecture decisions
- Minimal UEFI loader; EFI/SYS/LIBS remain separate; no initrd/initramfs or unnecessary second stage. No Boot Services after ExitBootServices. Shared code independent of LibBoot/LibKernel; kernel never depends on LibBoot; bootloader never depends on LibKernel.
- Logical R0 = kernel/core, R1 = trusted services, R2 = isolated privileged user service/driver or runtime subsystem, R3 = ordinary app. Hardware CPL/EL/mode mapping must be explicit. x86 CPL1/2 alone do not isolate supervisor pages. On x64/ARM64/RISC-V64 require native 64-bit R0/R1 modules; 32-bit R2/R3 only on validated compatibility backend. Preserve legacy x86 build where practical, no unsupported success. GDT/TSS, page tables and syscall/entry tables remain kernel-owned; even R0 modules use authorized service APIs. Privileged code sharing an address space is trusted, not hardware-isolated by an API convention. Signing establishes provenance, not correctness; policy grants capabilities separately.
- Runtime family (native, CLR, JVM, WASM etc.), syscall ABI/personality (NativeMyOS, Windows, Linux), machine/word size, memory model and logical trust domain are independent. Existing `ProcessId` and `CapabilityGrantId` are UINT64; preserve actual typedefs. Compact 32-bit masks for flags; encode mutually exclusive states as enum subfields. Fixed-width ABI with explicit reserved bits, sizes, versions and alignment assertions, not compiler bitfields or `long` across ABI. Use UINT16 process-holder counts only if the configured maximum is proved to fit; checked increments/decrements. Do not truncate IDs to achieve a target descriptor size.
- Default deny; capability requests are not grants. Kernel-authenticated caller identity, scoped resource/access, expiry using trusted monotonic clock, revocation and no inherited grants unless explicitly designed later. Validate user memory per page, stabilize mappings, check length overflow, copy control data once; no trusting mutable user metadata. No callbacks into user code or unbounded work with IRQs masked or under kernel locks. Document lock ordering. No waiting for GC under allocator/process/graph locks. Core interrupt entry/ack/return and scheduler transitions stay core-owned. Fail closed when feature/clock/validation missing.
- Shared memory = opaque backing blocks; metadata and participants in kernel memory, no language object generation in descriptor. Kernel only tracks unique participating processes (not local object count), plus separately required mapping/pin/in-flight/device counts. Handle manager prevents stale token reuse; object payload need not store generation. Raw pointers never grant ownership. Weak handles alone do not guarantee mapping or retention. First local interest retains once, last local interest releases once; aggregate multiple runtime instances. Runtime-local references/liveness/GC remain runtime-owned. Protected strong holders keep backing alive; only weak holders on owner exit get bounded interest query and fixed nonrenewable kernel custody if requested. Default proposed policy: 5s response window, 30s custody from confirmation (tunable, not approved constants); explicit authorized transfer can create new ownership. No timer-based unsafe free: stop new access, revoke mappings/handles, drain operations and TLB acknowledgments, stop DMA, quarantine uncertain backing, zero before cross-domain reuse, notify with valid tombstone token. No arbitrary private CLR/JVM object can survive exporter death; self-contained backing can. Do not share unrelated data on independently revocable pages. Apply ownership cycle checks conservatively at declared ownership domain level; cannot infer hidden runtime graph. Separate wait-for cycle and callback provenance. Copy-by-value and weak references do not add persistent owning edges.
- Type awareness is selective: authoritative kernel objects and registered flat/wire types, opaque runtime-owned identities. No writing managed headers/references, bypassing GC barriers or allocating ordinary CLR/JVM objects in kernel. R2 adapters/factories construct wrappers and do rich marshalling; generated stubs in user space, privileged conversion only bounded validated operations. W^X across physical aliases and instruction-cache/TLB sync required for publication. Do not equate a Task/CompletableFuture with a thread. GC coordinator requests and schedules, never performs arbitrary runtime collection. Runtime-reported stats advisory, kernel page accounting authoritative.
- SMP gate: do not enable remote mappings/reuse or CPU migration until shootdown and scheduler quiescence validated. An unresponsive device/CPU means quarantine, not free. No IOMMU claim without actual backend validation. Read-only storage until format-specific write/recovery correctness proven. Loader metadata does not grant privilege. Do not execute unsigned/untrusted privileged code.

## Completion report template
```
Task ID / commit:
Prerequisites verified (commit/test):
Changed files:
Implemented behavior:
Tests added (positive/negative/failure):
Build commands + results:
QEMU/host test commands + results:
Skipped/blocked (reason):
Remaining issues and next dependency:
Status: COMPLETE / IMPLEMENTED-UNVALIDATED / BLOCKED / PARTIAL
```

---

# Repository checkpoint and evidence

Reviewed commit [91232f6](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409), dated 6 December 2026 13:16 GMT. Latest commit found when preparing this pack. Source references pinned to that commit:

- [Architecture roadmap](https://github.com/TheEndHunter/MyOSProj/blob/91232f6cdc160c54bfc637d217c10fdc7fe4d409/docs/ARCHITECTURE_ROADMAP.md) — §§1–16 requirements; §§17–32 historical checkpoints; §32 supersedes older scheduling and syscall statements.
- [Kernel execution roadmap](https://github.com/TheEndHunter/MyOSProj/blob/91232f6cdc160c54bfc637d217c10fdc7fe4d409/docs/KERNEL_EXECUTION_ROADMAP.md) — current Phase 4D and incomplete items.
- [ProcessManager.h](https://github.com/TheEndHunter/MyOSProj/blob/91232f6cdc160c54bfc637d217c10fdc7fe4d409/LibKernel/System/Processes/ProcessManager.h), [SecurityManager.h](https://github.com/TheEndHunter/MyOSProj/blob/91232f6cdc160c54bfc637d217c10fdc7fe4d409/LibKernel/System/Processes/SecurityManager.h), [VirtualMemoryManager.h](https://github.com/TheEndHunter/MyOSProj/blob/91232f6cdc160c54bfc637d217c10fdc7fe4d409/LibKernel/System/Memory/VirtualMemoryManager.h) — existing interfaces.
- [Latest commit diff](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409) — timed waits and x64 async preemption, deliberately disabled syscall scaffold.

## Already available; preserve rather than reimplement

- Phase 3 shared dependency/format refactor recorded complete; `LibCommon` canonical BootInformation, bounded BinaryReader and PE/ELF definitions exist. Phase 1/2 follow-up validation remains. Boot uses direct UEFI handoff and individual preloaded modules. Device/partition identity and config fields unknown/absent at recorded checkpoint.
- Physical 4 KiB page allocator, small kernel heap, contiguous owned DMA buffers and cache operations. x64 owned cloned paging, user mappings with move-only UserPage ownership, W^X and retry-safe teardown; initial ARM64 48-bit/4 KiB TTBR0 backend compile-oriented; local invalidation only. Identity/direct mapping remains.
- Fixed-capacity process registry (non-runnable records), kernel-issued UINT64 ProcessId, trusted ProcessEnvironment/SyscallAbi, capability requests separate from scoped grants. Policy default deny; grant expiry uses internal monotonic clock. Only child creation and user-page mapping currently gated by common security manager.
- x64 IDT normalized exception frame, GDT/TSS and dedicated RSP0/IST stacks, allocation-free fatal diagnostics. ARM64 exception/GIC missing; x86 legacy stubs. No source-aware full IRQ acknowledgment, external NMI unverified.
- ThreadManager fixed 64 kernel threads; cooperative scheduling, events, join (single joiner), deadlock detection, x64 idle wakeup, timed event waits and sleep, timer-driven x64 kernel preemption at safe boundary. Per-thread enabled x87/SSE/AVX preserved. x64 additional resume stack in latest diff; stacks unguarded. `Preemption::CurrentCpuState()` still returns bootstrap state, NOT true SMP. Successful boot still terminal halt after current diagnostic work.
- `KernelClock` validated HPET fallback on both QEMU models; invariant TSC not exercised in those runs. APIC timer is a clock-event, not elapsed-time source. ARM64 counter runtime unvalidated.
- `SyscallDispatcher::InstallAbiHandler` currently returns `EntryDisabled`. Earlier DPL3 INT 0x80 prototype removed; reserved vector blocked from ordinary registration. No runnable user mode, complete syscall frame, ABI handler or service. Do not re-enable accidentally.
- Phase 5: GPT CRC and bounded MBR, partition devices, bounded block cache, FAT12/16/32 and exFAT range reads, VFS registry/mount/read-only, Ext2/clean Ext3 and limited Ext4 extents. Synthetic FAT12/Ext2/exFAT/partition tests reported passing in latest overall suite, superseding older notes; real-image coverage still limited. Indexed ext4 directories/checksums and journal recovery unsupported. No production filesystem writes. AHCI sector-zero discrepancy remains unexplained. Phase 6 common loader and Phase 7 modules not completed.

## Evidence not independently reproduced

Roadmaps report clean x64 Debug build and QEMU TCG/q35/OVMF `max` / `qemu64`: 70 KTest lines each, zero reported failures, overall PASS. `max` exercises AVX; `qemu64` FXSAVE with unsupported AVX skipped; both HPET with invariant-TSC skip. Latest Release x64, Debug ARM64 and Debug Win32 rebuild attempts blocked before compilation by missing Microsoft.Cpp.Default.props under dotnet msbuild. Earlier successful builds do not establish latest build status. ARM64 EFI linker LNK1246/LNK1295 unresolved. No independent build, serial-log verification, full source audit or repository writes performed when generating these files.

## Scope boundaries

The repository's existing phases retain their original numbering (1–7). Work packages are planning IDs and include proposed higher-level features from project discussions: driver trust/lifecycle, typed IPC, shared memory, managed runtime coordination and future compatibility. These are not confirmed existing code. Full desktop Windows/Linux compatibility, full CLR/JVM ports, writable filesystems, IOMMU, RISC-V and privileged managed execution are explicitly staged or feasibility-gated rather than represented as one small patch. Network stack, GUI, audio, installation/update and other general OS features not specified in the current roadmap are outside this pack; define them as separate plans when requirements exist.

---

# Proposed implementation contracts for the first kernel-service milestones

These are deliberately constrained v1 design defaults, not verified existing declarations or approved ABI numbers. Apply to tasks O01–O05, H01–H08, C01–C04, T01–T08, R01–R08, D01–D06 and U05/U06. Preserve actual existing typedefs and APIs. Coordinate any changes to these contracts before assigning dependent tasks. The agent must not implement this whole document as one task.

## A. Handle and object boundaries (O01–O05)

- A process ID identifies a process but is not a capability. Preserve `UINT64 ProcessId` from `ProcessManager.h`; do not authorize based solely on a caller-supplied process ID. A handle is scoped to its owning process and resolves to a kernel-private object and rights record.
- Start with a bounded table, use a 64-bit opaque handle with a slot and reuse token or non-reused identifier. Reserve zero for invalid. The encoding is kernel-private, not a public bitfield contract. A reuse token is handle-manager metadata, not a generation in a managed allocation. Do not wrap a token into an already valid token; retire slots/return exhaustion if needed. Check both handle ownership and referenced object's current state. Do not expose kernel addresses.
- Proposed internal operations: `CreateObject(type, payload, destructor)`, `OpenHandle(process, object, requestedRights)`, `AcquireHandle(process, handle, expectedType, requiredRights)`, `ReleaseOperation(acquiredObject)`, `CloseHandle(process, handle)`, `DuplicateHandle(source, target, handle, reducedRights)` and `CloseProcessHandles(process)`. Names are placeholders; keep error code and ownership semantics. `AcquireHandle` pins the object until `ReleaseOperation`; dropping a handle does not terminate active operations. Object destruction occurs only after handles, registered waits and operations drain. Do not call destructor under the table lock.
- Proposed rights mask bits (per type may define additional rights): bit 0 QUERY, 1 READ, 2 WRITE, 3 WAIT, 4 SIGNAL, 5 DUPLICATE, 6 TRANSFER, 7 CONFIGURE, 8 REVOKE, 9 MANAGE. Unknown bits denied. An object-wide permission ceiling and per-handle rights must both permit the operation; grants add scope and expiry, not a way around the ceiling. Rights can be reduced but not elevated by duplication.
- Implement status distinctions: InvalidHandle, WrongType, AccessDenied, Expired, Revoked, Busy, CapacityExceeded, InvalidState, Unsupported, TimedOut, CircularReference, Deadlock, ClockUnavailable, OutOfMemory, and success. Do not assign global numeric values until O01 has checked existing status enums. Keep existing public return codes stable. Runtime adapters translate statuses into exceptions; kernel never throws language-specific exceptions.

## B. Shared allocation (H01–H07)

A block is opaque byte storage, not a CLR or JVM heap object. Share/move only page-backed allocations whose pages do not also contain unrelated private allocations. Use physical backing metadata for mapping/pin/DMA counts and kernel object manager for stale-handle protection. Suggested descriptor fields: `UINT64 BackingHandle`, `UINT64 RequestedBytes`, `ProcessId OwnerProcess`, `UINT32 ParticipantListIndex`, `UINT32 ControlFlags`, `UINT16 StrongProcessCount`, `UINT16 WeakProcessCount`. With normal 8-byte alignment and actual 64-bit ProcessId this proposal is 40 bytes, not 32. Use a separate owner-kind bit or state, not a magic process ID that can collide. Derive physical page count from backing; store recovery timers in separate records. Add compile-time sizeof/offset assertions only after verifying actual layout. If process capacity cannot fit UINT16 use UINT32. Do not squeeze independent counters into mutable flag bits.

### Proposed control word

| Bits | Meaning |
|---|---|
| 0–3 | State enum (below) |
| 4–7 | Policy enum: 0 default, 1 revocable, 2 protected, 3 explicitly transferable; review orthogonal policy bits separately |
| 8 | Transferable |
| 9 | Kernel custodian |
| 10 | Revocable access allowed by contract |
| 11 | Read allowed |
| 12 | Write allowed |
| 13 | Reserved for executable publication; reject executable shared data by default |
| 14 | DMA eligible (not DMA authorization) |
| 15 | Immutable |
| 16 | No swap |
| 17 | No dump |
| 18–31 | Reserved, zero in v1 unless assigned by coordinated revision |

Policy subfield values above are candidate policy profiles, not independent rights; if they duplicate bits 8 or 10, use only independent flags or document exact normalization. State updates under object lock, do not expose user setter. Mandatory zeroing before reuse is not an application-controlled option.

### State transition table

| Current | Trigger and condition | Next | Required effects |
|---|---|---|---|
| Owned | Owner exits/releases | Orphaned | Drop owner's participant, reject new claims until recovery policy runs |
| Orphaned | Valid protected strong holder remains | Owned / protected kernel custody | Authorize successor or retain backing; no forced timed reclamation of protected strong right |
| Orphaned | Only weak holders remain | Revalidating | Snapshot surviving participants, issue bounded interest request with recovery token |
| Orphaned | No valid retention/interest | Revoking | Reject new access |
| Revalidating | All decline or response deadline expires with none interested | Revoking | Cancel outstanding query; weak handles do not pin memory |
| Revalidating | At least one valid temporary-interest response | KernelCustody | Start fixed expiry once; issue scoped revocable access if authorized |
| Revalidating / KernelCustody | Authorized permanent owner accepted | Transferring -> Owned | Transactionally transfer charges and ownership; clear recovery record |
| KernelCustody | Expiry or all temporary interest released | Revoking | Close acquisition gate, send pending revoke notification |
| Owned | Explicit delete allowed by contract and no protected holder | Revoking | Revoke all affected access |
| Revoking | Mapping/pin/operation/device cannot yet drain | Quarantined | Retain physical pages; retry after verified quiescence |
| Revoking / Quarantined | All access proven quiescent | Clearing | Invalidate stale handles, zero actual page-backed storage |
| Clearing | Zeroing successful | Reclaimed | Release backing and notify through detached event token |

States: Uninitialised=0, Owned=1, Orphaned=2, Revalidating=3, KernelCustody=4, Transferring=5, Revoking=6, Quarantined=7, Clearing=8, Reclaimed=9. Treat reclaim as terminal. No transition from reclaimed back to owned. No strong acquisition from revoking onward. Store a separate recovery operation token to reject stale asynchronous replies, not a managed object generation. Do not allow an owner to delete another process's protected strong claim unless the contract expressly permits revocation.

### Participant rules

Maintain unique `(object identity, ProcessId)` entry; one process can have flags for multiple categories but is counted only once per category. A grant allows acquisition but does not itself count as retention. `RetainStrong`, `ReleaseStrong`, `RegisterWeak`, `ReleaseWeak`, `BeginBorrow`, `EndBorrow` are proposed internal operations. Repeated same-category retain is idempotent (no increment); release when absent returns InvalidState or documented idempotent result; choose one and test. Multiple simultaneous borrows may need separate operation tokens but not multiple process entries. Use reverse list per process for exit cleanup. Kernel cannot infer how many local pointers exist. Runtime aggregator serializes first-interest acquisition and last-interest release. Use no untrusted user callbacks in core cleanup.

Example test: process A creates 4 KiB; B and C hold weak interest. A exits; B confirms temporary interest, C declines; kernel retains for fixed configured interval. B cannot renew by repeating confirmation. Expiry revokes B mapping, drains outstanding uses, clears all backing pages and delivers memory-cleared event. A late reply carrying the old recovery token must not mutate a newly allocated object. Test owner exit with protected strong holder independently: it survives the weak custody deadline. Test hardware DMA timeout independently: quarantine survives deadline until device stops. Clock failure is never a reason to grant indefinite new access or free unsafely.

## C. Typed IPC and marshalling (C01–C04, T01–T08)

Proposed v1 wire primitives: little-endian fixed-width I8/I16/I32/I64/U8/U16/U32/U64/F32/F64, BOOL8 (0 or 1), UTF8 (length plus bytes), byte buffer, bounded record, typed resource handle, opaque runtime handle. Register fixed system types for process, thread, event, async operation, file, shared memory, timestamp, duration, error and callback. Reserve type zero as invalid. Runtime-specific IDs are provider-scoped; do not treat a declared CLR/JVM namespace as verified provenance. Register size, alignment, layout version, flags, schema and provider identity once. Use 32-bit type IDs, preferably an 8-bit namespace plus 24-bit index after reviewing existing IDs. Type IDs never authorize operations.

`SystemValueV1` proposal: `UINT32 TypeId; UINT32 Flags; UINT64 ValueOrHandle;` (16 bytes). Scalar contents use defined encoding; variable-length data uses validated buffer handle plus offset/length in a separate bounded record, not pointer. Mode field bits 0–3: Copy=0, Blit=1, Marshal=2, Borrow=3, Share=4, Move=5, Proxy=6, Construct=7. Flags: bit 8 null, 9 readonly, 10 optional. Reject unknown bits, invalid combinations (e.g. null with nonzero payload for mandatory value), unknown type, overflow of offset+length. Define padding bytes to be zero on outbound copies. A registered record layout is not arbitrary managed object layout.

IPC message header should carry interface/version, operation ID, argument count, bounded byte length, request/correlation ID and attachment count. Kernel stamps trusted source process and transition context; never use caller-provided identity as authority. Choose explicit message/attachment limits in C01 (proposed defaults 4 KiB inline, 16 attachments; larger data via buffer handles). If queue full, return WouldBlock/CapacityExceeded or a timed wait, not unbounded heap growth. Attachments stage before publish; if message cancelled or receiver exits, rollback or release the staged ownership; never silently lose a move. Transfer exclusively owned pages without copying only if same representation, separate lifetime and authorized destination; otherwise marshal/copy into receiver-owned memory. No mutable metadata rereads from user memory.

### Ownership graph and wait graph

For persistent owning exports define directed edge `holder domain -> owning domain`. On insertion of a NEW edge, search from destination to source; if reachable, reject CircularReference. Check and insert in one graph transaction. Existing edge increments bounded edge usage only when a distinct exported object/ownership relationship needs it; unique process retention count does not grow with local pointers. Remove edge only when last associated relationship ends. For conservative process-domain mode, same-process relationships remain runtime-local, cross-process cycles are denied even when actual object graph might be acyclic. Do not confuse ordinary request/reply, copy, weak reference or scoped borrow with strong ownership. Separate wait graph detects synchronous execution deadlock; callback back to caller can be legal if nonblocking or reentrant and authorized. Mark nested calls with root and parent context and depth; no privilege inheritance. Graph work exceeding budget fails closed, never claims cycle-free by default.

### Runtime adapter boundary

R2/user library factory accepts a typed value/handle and constructs actual `System.Object` / `java.lang.Object`-derived wrappers within appropriate runtime. Thread wrapper may represent a kernel thread without pretending it is a managed scheduler thread; async operation maps to TaskCompletionSource/CompletableFuture bridge, not a kernel thread per operation. Externally backed managed buffer wrapper (e.g. memory owner or MemorySegment) may own allocation without making it a moving GC object. Kernel fills only validated flat output records or buffers. If record contains managed references, adapter does assignments with its GC barriers. No managed constructors or arbitrary JIT in privileged code. Cached conversion plan/stub must key on schema/version/ABI/provider lifetime, not just type name; dynamic rights revalidated at use.

## D. Native service families and module contract (U05/U06, D01–D06)

Do not enable public syscall entry until U04 verifies a real user transition and return context. Native service registry owns ID assignment; no collision with interrupt vectors or compatibility syscall numbers. Start with these groups and add per-operation scoped authorization and typed handles as the relevant subsystem lands. Do not implement a group before prerequisites.

| Group | Initial operations | Owner |
|---|---|---|
| Process/thread | query self, exit, create, wait, yield, sleep, query thread | ProcessManager/ThreadManager |
| VM | reserve, commit, decommit, protect, release, query | VMM |
| Object | query type/rights, close, duplicate, wait | ObjectManager |
| Event/time | create/signal/reset/wait, monotonic clock, deadline | scheduler/time |
| Files | open/read/seek/query/enumerate/close; unsupported write explicit | VFS |
| IPC | endpoint/create/connect, send/receive/reply, cancel, subscribe | IPC |
| Shared memory | create/map/unmap/retain/release/borrow/move/claim/interest reply | SharedMemoryManager |
| Runtime | register/query features, heap region registration, telemetry, event response | MRI |
| Code | allocate authorized RW region, publish RX, revoke | VMM/code publication |
| Driver | query/configure/submit/cancel/completion via authorized broker | Driver manager |

Driver/module descriptor should carry explicit size and ABI major/minor, module identity/version, machine and word size, requested logical layer, required services/dependencies, capabilities requested, supported callback table size. Signature/manifest verification happens before executing code. Major mismatch denies; compatible minor handled by size/version rules. Never trust binary flags as privilege. Lifecycle: Discovered -> Validated -> Initializing -> Active -> Suspending -> Suspended -> Active; Active/Suspended -> Draining -> Unloaded; failure -> Failed or Quarantined. Init rollback reverses registrations; unloading rejects new work, waits for callbacks, stops IRQ/DMA and frees mappings only after proof. Update stages replacement and checks dependencies/ABI before switching, cannot run old and new owners of same exclusive device simultaneously. No self-unload from callback. R0/R1 direct interfaces are trusted code, not hardware sandbox, and cannot mutate core GDT/page/syscall tables through supported APIs. R2 gets scoped brokered operations through isolation, and cannot install a raw IRQ handler or access kernel address space.

## E. Runtime/GC coordination (R01–R08)

Runtime registration must be keyed by authenticated process plus instance ID, with separate family, ABI, memory model and capabilities. Generic heap classification is advisory and can change per region (young, surviving, old, large, pinned, frozen, metadata). Generation ID belongs to registered heap region/provider, NOT shared opaque allocation. Distinguish physical residency/committed/reserved/pins verified by VMM from object reachability, pause, promotion and reclaim estimates reported by runtime. Rate-limit reports. Pressure messages include request token, desired released bytes, urgency, monotonic deadline. GC may decline or report partial progress. Validate actual physical pages returned; GC collecting objects does not guarantee decommit.

Coordinator is a worker or logical work queue, not a GC inside kernel. Register worker thread identity and bound priority/CPU budgets, never accept unlimited priority from self-label. Avoid starving mutator or GC; mandatory collection not delayed for cosmetic scheduling. Never stop all runtimes or force safepoint by suspending arbitrary thread. Start with mock adapters; add real runtime ports only after native ABI, faults, TLS, filesystem, VM, time and code publication exist. Benchmark actual bytes reclaimed and latency percentiles with raw results, not theoretical promises.


---

# Workstream: Build, boot and regression validation


# B01 — Restore reproducible build matrix

**Work package:** Build, boot and regression validation  
**Prerequisites:** None (baseline verification required).  
**Dependency wave:** 1 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: Solution, MSBuild properties, QemuManager/QemuRunner, ImageBuilder, LibCPP. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Discover installed VS via vswhere and use native MSBuild, not dotnet msbuild for VC++ targets
2. Record exact toolset, configurations, build commands and artifacts for x64 Debug/Release, Win32 and ARM64
3. Isolate output per architecture/configuration
4. capture warnings and linker maps without changing kernel semantics


## Acceptance tests and evidence

- [ ] Clean x64 Debug build and both QEMU CPU models retain 70-line baseline or explain new count.
- [ ] each other configuration records actual result, including missing targets as blocked.
- [ ] no generated binaries committed.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** B02, B03, B04, B05, L01, M01, O01, P07.


# B02 — Automate kernel regression captures

**Work package:** Build, boot and regression validation  
**Prerequisites:** [B01 — Restore reproducible build matrix](tasks/B01-restore-reproducible-build-matrix.md)  
**Dependency wave:** 2 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: Kernel/Kernel.cpp KTest, existing QEMU runner, proposed tests/run scripts. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Create repeatable headless q35/OVMF runs with max and qemu64, independent disk copies and timeouts
2. parse KTest PASS/FAIL/SKIP and overall completion marker, reject silent hangs
3. preserve serial logs and command lines outside tracked build artifacts
4. support expected-fatal diagnostic cases separately


## Acceptance tests and evidence

- [ ] A synthetic FAIL, missing overall marker and timeout fail the harness.
- [ ] both baseline runs captured.
- [ ] unsupported AVX/TSC skips distinguished from passes.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** F01, I01, I03, S01.


# B03 — Fix ARM64 EFI build and boot baseline

**Work package:** Build, boot and regression validation  
**Prerequisites:** [B01 — Restore reproducible build matrix](tasks/B01-restore-reproducible-build-matrix.md)  
**Dependency wave:** 2 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: Bootloader project, LibBoot, OVMF_BIN integration, ImageBuilder. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Reproduce LNK1246/LNK1295 EFI_APPLICATION/dynamic-base conflict
2. isolate ARM64-only linker options and test a supported PE/COFF EFI toolchain if MSVC cannot emit the image
3. inspect machine, subsystem, relocations and entry before boot
4. record actual ARM64 firmware/virt machine and serial capture


## Acceptance tests and evidence

- [ ] ARM64 EFI image boots to a kernel diagnostic or task remains blocked with exact command/errors.
- [ ] x64 EFI unchanged.
- [ ] no mislabeled native executable or disabled relocation workaround.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** I05, P06, U07.


# B04 — Audit boot handoff and optional resources

**Work package:** Build, boot and regression validation  
**Prerequisites:** [B01 — Restore reproducible build matrix](tasks/B01-restore-reproducible-build-matrix.md)  
**Dependency wave:** 2 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: Bootloader/Entry.cpp, LibCommon/BootProtocol/BootInformation.h, boot and kernel startup. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Keep MYOSBOOT v1 contract
2. validate ranges/counts/alignment and overlapping reservations before allocator access
3. obtain stable boot device/partition identity when available and use append-only protocol evolution if necessary
4. test no framebuffer, missing optional assets and no LIBS
5. preserve EFI/SYS/LIBS separation and no firmware calls after ExitBootServices


## Acceptance tests and evidence

- [ ] Malformed handoff rejected before allocation.
- [ ] no-LIBS boot reaches recovery diagnostics.
- [ ] missing optional framebuffer is nonfatal.
- [ ] map-key retry does not allocate between final map and ExitBootServices.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** No direct dependent task in this pack..


# B05 — Freestanding CRT and dependency audit

**Work package:** Build, boot and regression validation  
**Prerequisites:** [B01 — Restore reproducible build matrix](tasks/B01-restore-reproducible-build-matrix.md)  
**Dependency wave:** 2 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: LibCPP, LibCommon, LibBoot, LibKernel, project files. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Audit compiler helper declarations, calling conventions, CRT initializer boundaries and stack probes
2. test x86 arithmetic edge cases, memory routines and initializer order
3. verify bootloader does not pull kernel or hosted symbols and kernel does not pull LibBoot
4. measure linker map size before/after targeted property-sheet consolidation


## Acceptance tests and evidence

- [ ] No new unresolved CRT or duplicate macro warnings.
- [ ] initialized static objects run exactly once or are explicitly unsupported.
- [ ] size evidence for changes.
- [ ] compile matrix recorded.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** No direct dependent task in this pack..


---

# Workstream: Virtual memory and allocation


# M01 — Virtual address range reservation

**Work package:** Virtual memory and allocation  
**Prerequisites:** [B01 — Restore reproducible build matrix](tasks/B01-restore-reproducible-build-matrix.md)  
**Dependency wave:** 2 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: LibKernel/System/Memory/VirtualMemoryManager.h/.cpp, PageAllocator. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Add kernel-owned region records for reserved ranges with checked size and alignment
2. implement reserve/release without allocating data pages, reject overlap and overflow
3. maintain per-address-space region ownership
4. preserve existing UserPage token API


## Acceptance tests and evidence

- [ ] Reserve adjacent ranges, reject overlapping/cross-boundary requests.
- [ ] releasing a reservation with mappings is rejected.
- [ ] rollback on capacity failure leaves state unchanged.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** M02, M03.


# M02 — Commit, decommit and protection changes

**Work package:** Virtual memory and allocation  
**Prerequisites:** [M01 — Virtual address range reservation](tasks/M01-virtual-address-range-reservation.md)  
**Dependency wave:** 3 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: VirtualMemoryManager, ProcessManager, SecurityManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Implement page-range commit/decommit/protect with explicit partial-failure or atomic rollback semantics
2. keep W^X and supervisor-only kernel mappings
3. record logical size separately from page-rounded size
4. never release a mapped frame until invalidation completes


## Acceptance tests and evidence

- [ ] Zero-filled new pages, permissions correctly enforced, decommit/recommit returns zero.
- [ ] failure injection rolls back or leaves documented retryable state.
- [ ] write+execute rejected.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** L04, M04, M05, M07, P04, R02.


# M03 — Guarded kernel stacks

**Work package:** Virtual memory and allocation  
**Prerequisites:** [M01 — Virtual address range reservation](tasks/M01-virtual-address-range-reservation.md)  
**Dependency wave:** 3 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: VMM, ThreadManager, GDT/TSS setup, x64 async resume stack. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Create a kernel virtual stack allocator with unmapped guard page(s), mapped supervisor NX stack and separate resume/IST stack policy
2. use it for thread stacks first, preserve ABI alignment
3. free only from other context after quiescence
4. document boot stack exceptions


## Acceptance tests and evidence

- [ ] Normal thread/preemption KTests pass.
- [ ] guard access causes expected isolated fatal diagnostic in separate VM.
- [ ] adjacent stacks do not alias.
- [ ] failure injection releases all resources.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** P02, S05, U01.


# M04 — Safe user memory copy primitives

**Work package:** Virtual memory and allocation  
**Prerequisites:** [M02 — Commit, decommit and protection changes](tasks/M02-commit-decommit-and-protection-changes.md)  
**Dependency wave:** 4 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: VMM, ProcessManager, proposed UserMemory.h/.cpp. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Implement CopyFromUser/CopyToUser and bounded string copy using trusted address space and page permission checks
2. validate overflow, every page, direction and user range
3. stabilize mappings during copy and copy input metadata once
4. no arbitrary dereference of user virtual addresses in privileged code


## Acceptance tests and evidence

- [ ] Cross-page success and unmapped, supervisor, readonly, overflow and concurrent unmap failures.
- [ ] zero-length defined.
- [ ] no kernel panic or partial output disclosure.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** T03, U03, U04.


# M05 — Refcounted physical backing for shared mappings

**Work package:** Virtual memory and allocation  
**Prerequisites:** [M02 — Commit, decommit and protection changes](tasks/M02-commit-decommit-and-protection-changes.md)  
**Dependency wave:** 4 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: PageAllocator, VMM, proposed Memory/BackingStore. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Introduce separate owned backing object with kernel mapping/pin/operation counts
2. distinguish exclusive UserPage mappings from shared backing references
3. unmap shared aliases without freeing still-owned frame
4. zero before first exposure and before cross-domain reuse


## Acceptance tests and evidence

- [ ] Map same backing in two address spaces.
- [ ] unmap one retains contents.
- [ ] last release frees once.
- [ ] failure/duplicate release cannot corrupt allocator.
- [ ] no public sharing syscall yet.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** H01, H03, M06.


# M06 — Executable publication and instruction cache sync

**Work package:** Virtual memory and allocation  
**Prerequisites:** [M05 — Refcounted physical backing for shared mappings](tasks/M05-refcounted-physical-backing-for-shared-mappings.md)  
**Dependency wave:** 5 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: VMM, CacheMaintenance, SecurityManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Implement bounded code allocation and RW-to-RX publication for authorized JIT use
2. check all aliases to enforce physical W^X, revoke write access before execute
3. perform architecture instruction-cache synchronization and TLB invalidation
4. retain denial on unsupported configurations


## Acceptance tests and evidence

- [ ] Writable executable aliases rejected, valid publish works on validated architecture.
- [ ] execute-before-publish and write-after-publish fail.
- [ ] revocation invalidates publication.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** R09, R11, T05, X04.


# M07 — Remove identity-map lifetime assumptions

**Work package:** Virtual memory and allocation  
**Prerequisites:** [M02 — Commit, decommit and protection changes](tasks/M02-commit-decommit-and-protection-changes.md)  
**Dependency wave:** 4 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: PageAllocator, VMM, boot handoff. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Inventory physical-address casts and inherited firmware mappings
2. establish explicit kernel physical mapping accessor and ownership contract
3. migrate one call-site family at a time
4. reclaim firmware page-table/boot regions only after kernel stack/root switch and proof no references remain


## Acceptance tests and evidence

- [ ] No raw physical cast in migrated family.
- [ ] boot regressions pass.
- [ ] reserved, runtime, MMIO and still-referenced firmware regions never reclaimed.
- [ ] document remaining direct-map dependencies.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** No direct dependent task in this pack..


---

# Workstream: Exceptions and interrupts


# I01 — Exception and interrupt source catalogue

**Work package:** Exceptions and interrupts  
**Prerequisites:** [B02 — Automate kernel regression captures](tasks/B02-automate-kernel-regression-captures.md)  
**Dependency wave:** 3 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: InterruptArchitecture, InterruptDispatcher, TrapFrameX64, docs. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Define source classes for CPU faults/traps/aborts, NMI/machine check, local timers, IPIs, external IRQ/MSI, software events and syscalls
2. record per-architecture vector/cause, frame fields, acknowledgment, context constraints and default disposition
3. reserve architecture-owned vectors
4. distinguish loadable deferred policy from core entry


## Acceptance tests and evidence

- [ ] Every supported x64 vector has disposition.
- [ ] unknown/reserved source fails safely.
- [ ] document ARM64/RISC-V equivalents as design not enabled.
- [ ] no new user gates.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** I02, I03, I04, I05, P07.


# I02 — Source-aware IRQ acknowledgment

**Work package:** Exceptions and interrupts  
**Prerequisites:** [I01 — Exception and interrupt source catalogue](tasks/I01-exception-and-interrupt-source-catalogue.md)  
**Dependency wave:** 4 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: InterruptDispatcher.cpp, InterruptArchitecture, APIC code. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Replace vector-range-only EOI with trusted source metadata
2. distinguish edge/level, local APIC, external, spurious and exception
3. mask/quiesce device as required and acknowledge exactly once
4. preserve timer scheduling order after EOI


## Acceptance tests and evidence

- [ ] Mock tests prove no EOI for exception/spurious/reserved syscall, one for configured IRQ.
- [ ] timer and AHCI tests pass.
- [ ] unknown source denied.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** P01.


# I03 — NMI and fatal exception diagnostics

**Work package:** Exceptions and interrupts  
**Prerequisites:** [I01 — Exception and interrupt source catalogue](tasks/I01-exception-and-interrupt-source-catalogue.md), [B02 — Automate kernel regression captures](tasks/B02-automate-kernel-regression-captures.md)  
**Dependency wave:** 4 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: KernelPanic, x64 stubs, QEMU scripts. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Reproduce software INT2 separately from external NMI injection
2. trace IDT/IST and QEMU monitor results, never infer hardware NMI from software INT
3. verify allocation-free diagnostics and no ordinary locks in fatal path
4. add isolated fault fixtures


## Acceptance tests and evidence

- [ ] External delivery either observed with serial/vector evidence or marked blocked.
- [ ] #DF/#PF diagnostic test has expected outcome.
- [ ] normal boot untouched.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** No direct dependent task in this pack..


# I04 — Interrupt module lifetime and deferred dispatch

**Work package:** Exceptions and interrupts  
**Prerequisites:** [I01 — Exception and interrupt source catalogue](tasks/I01-exception-and-interrupt-source-catalogue.md)  
**Dependency wave:** 4 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: InterruptDispatcher, driver interface consumers. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Keep entry, vector ownership, frame validation and EOI core-owned
2. register typed handlers with context constraints and in-flight lifetime
3. permit deferred work only via bounded queue
4. make unregister mask/detach then drain outside IRQ, reject self-unregister
5. do not demand-load arbitrary modules in IRQ


## Acceptance tests and evidence

- [ ] Concurrent dispatch/unregister model test, reserved vectors rejected, no callback after drain.
- [ ] IRQ path allocation-free.
- [ ] self-unregister fails explicitly.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** D06.


# I05 — ARM64 exception entry and GIC

**Work package:** Exceptions and interrupts  
**Prerequisites:** [B03 — Fix ARM64 EFI build and boot baseline](tasks/B03-fix-arm64-efi-build-and-boot-baseline.md), [I01 — Exception and interrupt source catalogue](tasks/I01-exception-and-interrupt-source-catalogue.md)  
**Dependency wave:** 4 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: Architecture ARM64, InterruptArchitecture/Dispatcher, platform discovery. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Add vector table, aligned EL1 stacks, ESR/FAR/ELR/SPSR and register capture
2. validate GIC version/discovery and implement minimal acknowledge/EOI with spurious handling
3. begin with synchronous diagnostic and timer IRQ
4. leave unsupported controller variants explicit


## Acceptance tests and evidence

- [ ] ARM64 boot log proves exception and timer IRQ or blocked with evidence.
- [ ] register preservation tested.
- [ ] no fake success on x64 or unsupported GIC.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** P06, S07, U07.


---

# Workstream: Scheduler, lifecycle and worker services


# S01 — Persistent kernel idle and worker execution

**Work package:** Scheduler, lifecycle and worker services  
**Prerequisites:** [B02 — Automate kernel regression captures](tasks/B02-automate-kernel-regression-captures.md)  
**Dependency wave:** 3 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: Kernel/Kernel.cpp, ThreadManager, InterruptArchitecture. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Replace terminal halt on successful normal boot with deliberate scheduler/service loop once worker support is initialized
2. retain fatal halt
3. ensure timer remains active while workers wait
4. keep boot diagnostics isolated from long-lived services


## Acceptance tests and evidence

- [ ] Idle wakes on event/timer, worker runs after initial diagnostics, no busy spin.
- [ ] fatal path still terminal.
- [ ] controlled QEMU stop not treated as failure.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** S02, S04.


# S02 — Timed wait hardening and common time conversions

**Work package:** Scheduler, lifecycle and worker services  
**Prerequisites:** [S01 — Persistent kernel idle and worker execution](tasks/S01-persistent-kernel-idle-and-worker-execution.md)  
**Dependency wave:** 4 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: ThreadManager.cpp, KernelClock. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Extract checked duration-to-absolute-tick conversion
2. explicitly define zero, overflow, clock unavailable, timeout vs signal ordering and wake cancellation
3. test race at block/switch boundary and use monotonic source not APIC ticks


## Acceptance tests and evidence

- [ ] Boundary and simultaneous signal/timeout tests, no double wake, no lost wake.
- [ ] masked IRQ expiry test passes.
- [ ] unsupported architecture returns explicit error.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** S03, S05, S07.


# S03 — Bounded deadline manager

**Work package:** Scheduler, lifecycle and worker services  
**Prerequisites:** [S02 — Timed wait hardening and common time conversions](tasks/S02-timed-wait-hardening-and-common-time-conversions.md)  
**Dependency wave:** 5 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: proposed System/Time/DeadlineManager, ThreadManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Add fixed-capacity indexed min-heap keyed by absolute monotonic ticks, stable registration token and cancel
2. expire only bounded records per interrupt and enqueue deferred work, never call arbitrary callbacks under lock
3. integrate thread waits replacing full-table scan only after tests


## Acceptance tests and evidence

- [ ] Order/tie/cancel/rearm/overflow tests, queue-full explicit, timer service handles stale tokens.
- [ ] timed-wait regressions pass.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** H05, O04, R06.


# S04 — Kernel work queues

**Work package:** Scheduler, lifecycle and worker services  
**Prerequisites:** [S01 — Persistent kernel idle and worker execution](tasks/S01-persistent-kernel-idle-and-worker-execution.md)  
**Dependency wave:** 4 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: proposed System/Synchronization/WorkQueue, ThreadManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Implement preallocated bounded work records, enqueue/signal, worker drain with small worker pool
2. separate IRQ-safe submission from normal allocation
3. define cancellation, owner lifetime and shutdown
4. reserve critical recovery capacity


## Acceptance tests and evidence

- [ ] Queue-full and cancellation tested, no lost wake or duplicate execution, callback runs outside locks/IRQ, no thread per job.
- [ ] worker starvation test.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** D04, F11, H05, O04, R04, R06, S06.


# S05 — User thread and scheduler context model

**Work package:** Scheduler, lifecycle and worker services  
**Prerequisites:** [M03 — Guarded kernel stacks](tasks/M03-guarded-kernel-stacks.md), [S02 — Timed wait hardening and common time conversions](tasks/S02-timed-wait-hardening-and-common-time-conversions.md)  
**Dependency wave:** 5 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: ThreadManager, CpuArchitecture, ProcessManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Separate kernel callbacks from runnable user threads, add owned kernel stack/user stack metadata and architecture return context
2. retain trusted process identity
3. define thread start/stop/join and multiwait lifecycle
4. keep user entry disabled until U03


## Acceptance tests and evidence

- [ ] Kernel thread tests still pass.
- [ ] user context invalid inputs rejected.
- [ ] stack and process references rolled back on allocation failure.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** P01, S06, S08, U01.


# S06 — Process exit and fault cleanup state machine

**Work package:** Scheduler, lifecycle and worker services  
**Prerequisites:** [S04 — Kernel work queues](tasks/S04-kernel-work-queues.md), [S05 — User thread and scheduler context model](tasks/S05-user-thread-and-scheduler-context-model.md)  
**Dependency wave:** 6 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: ProcessManager, ThreadManager, SecurityManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Add running/exiting/zombie/reaped states
2. reject new resource acquisition after exiting, stop threads and drain in-flight work
3. call registered bounded cleanup hooks outside process locks
4. revoke grants, release mappings only after active CPUs leave, handle child policy explicitly (initially reparent or documented controlled termination)


## Acceptance tests and evidence

- [ ] Normal and forced exit release resources once.
- [ ] concurrent exit idempotent, new acquisition denied, retryable teardown, child behavior tested.
- [ ] kernel never waits for exited GC.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** H04, L05, O02, U02.


# S07 — ARM64 scheduler runtime validation

**Work package:** Scheduler, lifecycle and worker services  
**Prerequisites:** [S02 — Timed wait hardening and common time conversions](tasks/S02-timed-wait-hardening-and-common-time-conversions.md), [I05 — ARM64 exception entry and GIC](tasks/I05-arm64-exception-entry-and-gic.md)  
**Dependency wave:** 5 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: ARM64 CpuArchitecture and ThreadManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. After B03/I05, run cooperative context test before enabling timer preemption
2. verify Q0-Q31, FPCR/FPSR, DAIF and stack alignment
3. implement validated idle/wakeup and timer integration, then asynchronous frame switching as distinct step within this task
4. keep SVE/SME disabled


## Acceptance tests and evidence

- [ ] ARM64 cooperative and preemptive tests each recorded separately.
- [ ] no enabled async path until preservation/deferral tests pass.
- [ ] unsupported features rejected.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** P06, U07.


# S08 — Scheduler scale and waitable thread joins

**Work package:** Scheduler, lifecycle and worker services  
**Prerequisites:** [S05 — User thread and scheduler context model](tasks/S05-user-thread-and-scheduler-context-model.md)  
**Dependency wave:** 6 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: ThreadManager, future object interfaces. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Replace single joiner with bounded multiwait registrations without changing native thread ID meaning
2. define wait completion vs thread object destruction
3. introduce capacity configuration rather than hardcoded 64 where safe
4. use scheduler-safe ready queue, retain deterministic round robin


## Acceptance tests and evidence

- [ ] Multiple joiners wake once.
- [ ] self/cyclic waits rejected.
- [ ] capacity failure and stale IDs tested.
- [ ] no release while active waiters.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** O03, P03.


---

# Workstream: User execution and syscalls


# U01 — Prepare x64 trusted user entry frames

**Work package:** User execution and syscalls  
**Prerequisites:** [M03 — Guarded kernel stacks](tasks/M03-guarded-kernel-stacks.md), [S05 — User thread and scheduler context model](tasks/S05-user-thread-and-scheduler-context-model.md)  
**Dependency wave:** 6 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: GDT/TSS, CpuArchitecture, TrapFrameX64, ThreadManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Define distinct kernel-owned entry/return snapshots with asserted offsets, complete enabled CPU state and per-thread kernel stack
2. validate user code/data selectors, canonical RIP/RSP, permitted RFLAGS and mapped executable/writable pages
3. set TSS RSP0 before transition
4. keep public syscall gate disabled


## Acceptance tests and evidence

- [ ] Malformed return context rejected without entering user.
- [ ] assembly offset checks.
- [ ] supervisor mappings not exposed.
- [ ] existing kernel preemption unaffected.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** U02, U03.


# U02 — Recoverable user exceptions

**Work package:** User execution and syscalls  
**Prerequisites:** [U01 — Prepare x64 trusted user entry frames](tasks/U01-prepare-x64-trusted-user-entry-frames.md), [S06 — Process exit and fault cleanup state machine](tasks/S06-process-exit-and-fault-cleanup-state-machine.md)  
**Dependency wave:** 7 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: InterruptDispatcher, KernelPanic, ProcessManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Distinguish user-origin synchronous faults from kernel faults via trusted saved privilege
2. record normalized fault information and route to process termination worker or registered policy
3. keep fatal kernel faults allocation-free
4. provide controlled copy-fault recovery only for approved safe-copy context


## Acceptance tests and evidence

- [ ] User fault fixture terminates only process after U03.
- [ ] kernel fault remains fatal.
- [ ] no arbitrary instruction retry or execution of user callback in R0.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** U03.


# U03 — First isolated x64 user program

**Work package:** User execution and syscalls  
**Prerequisites:** [U01 — Prepare x64 trusted user entry frames](tasks/U01-prepare-x64-trusted-user-entry-frames.md), [U02 — Recoverable user exceptions](tasks/U02-recoverable-user-exceptions.md), [M04 — Safe user memory copy primitives](tasks/M04-safe-user-memory-copy-primitives.md)  
**Dependency wave:** 8 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: ProcessManager, ThreadManager, architecture entry assembly, test image. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Map tiny known user code and stack with separate permissions, switch to process root and enter via validated IRETQ path
2. use controlled user exception to return to kernel scheduler
3. verify kernel pages inaccessible and user context restored
4. do not enable arbitrary syscalls


## Acceptance tests and evidence

- [ ] User instruction marker observed and expected fault isolated.
- [ ] second process still runs.
- [ ] malformed selectors/stack rejected.
- [ ] no kernel address leakage.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** L05, U04, U07.


# U04 — Secure native x64 syscall entry

**Work package:** User execution and syscalls  
**Prerequisites:** [U03 — First isolated x64 user program](tasks/U03-first-isolated-x64-user-program.md), [M04 — Safe user memory copy primitives](tasks/M04-safe-user-memory-copy-primitives.md)  
**Dependency wave:** 9 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: SyscallDispatcher.h/.cpp, x64 entry assembly, GDT/TSS. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Keep EntryDisabled until full tests ready
2. implement separate architecture entry for one chosen mechanism (initial controlled INT 0x80 or SYSCALL with explicit ABI), save immutable original and separate validated return frame
3. derive caller identity from scheduler, handle stack/flags and complete state
4. decode NativeMyOS only, allow preemptible service context after safe entry


## Acceptance tests and evidence

- [ ] Invalid caller/number/return and bad pointers fail closed.
- [ ] valid get-process-id/exit smoke service works.
- [ ] no unsafe user gate until tests pass.
- [ ] no Linux/Windows claim.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** U05.


# U05 — Kernel syscall service registration and ABI table

**Work package:** User execution and syscalls  
**Prerequisites:** [U04 — Secure native x64 syscall entry](tasks/U04-secure-native-x64-syscall-entry.md)  
**Dependency wave:** 10 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: SyscallDispatcher, SecurityManager, proposed System/Services. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Define stable service IDs, version and fixed-width arguments
2. kernel owns dispatch tables and validates registered module lifetime, capability, context and ABI
3. add register/unregister with drain
4. return explicit unsupported for unknown ABI/service
5. avoid duplicate native/compat permissions


## Acceptance tests and evidence

- [ ] Unknown syscall and ABI rejected, unauthorized registration denied, unload drains, native and future compat number collision cannot select wrong ABI.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** D06, F10, U06, X01, X02, X03.


# U06 — Process/thread/memory/event native syscalls

**Work package:** User execution and syscalls  
**Prerequisites:** [U05 — Kernel syscall service registration and ABI table](tasks/U05-kernel-syscall-service-registration-and-abi-table.md), [O03 — Wrap native threads, events and processes as typed objects](tasks/O03-wrap-native-threads-events-and-processes-as-typed-objects.md), [O05 — Capability enforcement for resource objects](tasks/O05-capability-enforcement-for-resource-objects.md)  
**Dependency wave:** 11 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: ProcessManager, ThreadManager, VMM, Object/Handle Manager after O02. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Expose minimal create/query/exit, thread wait/yield, VM reserve/commit/protect/release and event create/signal/wait through checked handles and safe copies
2. apply common security policy and timeout semantics
3. never expose kernel pointers or raw privileged operations


## Acceptance tests and evidence

- [ ] User tests success plus cross-process denial, malformed handles, timeout, revoked grant and W^X.
- [ ] process exit cleans resources.
- [ ] no unbounded service work with IRQs disabled.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** D05, R09, R11, T04.


# U07 — ARM64 user mode and syscall entry

**Work package:** User execution and syscalls  
**Prerequisites:** [B03 — Fix ARM64 EFI build and boot baseline](tasks/B03-fix-arm64-efi-build-and-boot-baseline.md), [I05 — ARM64 exception entry and GIC](tasks/I05-arm64-exception-entry-and-gic.md), [S07 — ARM64 scheduler runtime validation](tasks/S07-arm64-scheduler-runtime-validation.md), [U03 — First isolated x64 user program](tasks/U03-first-isolated-x64-user-program.md)  
**Dependency wave:** 9 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: ARM64 CPU/exception backend, ProcessManager, SyscallDispatcher. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Implement EL0 entry/return, SP_EL0 and kernel stack selection, validated SPSR/ELR, SVC decoding and architecture-specific register capture
2. reuse generic service authorization
3. test EL0 isolation before enabling SVC


## Acceptance tests and evidence

- [ ] ARM64 user fixture and denied kernel access, SVC smoke and invalid return test.
- [ ] unsupported firmware configuration stays disabled.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** X05.


---

# Workstream: SMP and architecture portability


# P01 — x64 CPU discovery and per-CPU state

**Work package:** SMP and architecture portability  
**Prerequisites:** [I02 — Source-aware IRQ acknowledgment](tasks/I02-source-aware-irq-acknowledgment.md), [S05 — User thread and scheduler context model](tasks/S05-user-thread-and-scheduler-context-model.md)  
**Dependency wave:** 6 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: ACPI MADT, CpuArchitecture, Preemption.h, ThreadManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Enumerate enabled CPUs with stable logical indices and APIC IDs
2. define per-CPU stack, TSS, scheduler/current thread, IRQ state and timer metadata
3. replace BootstrapCpuState accessor only when local CPU identity validated
4. keep APs offline initially


## Acceptance tests and evidence

- [ ] Duplicate/invalid MADT entries rejected.
- [ ] single-CPU baseline passes.
- [ ] two simulated CPU records do not share state.
- [ ] unsupported CPU stays offline.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** P02.


# P02 — x64 AP startup and per-CPU interrupt resources

**Work package:** SMP and architecture portability  
**Prerequisites:** [P01 — x64 CPU discovery and per-CPU state](tasks/P01-x64-cpu-discovery-and-per-cpu-state.md), [M03 — Guarded kernel stacks](tasks/M03-guarded-kernel-stacks.md)  
**Dependency wave:** 7 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: CPU startup assembly, APIC, GDT/TSS/IDT, boot reservations. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Reserve startup resources and implement bounded AP bring-up with per-CPU stacks/TSS/IST and feature checks
2. use handshake and timeout
3. keep APs in controlled idle until scheduler ready
4. no AP joins mutable shared structures before publication


## Acceptance tests and evidence

- [ ] QEMU -smp 2 and 4 reports unique online CPUs or explicit offline reason.
- [ ] AP stack and CPU-local state distinct.
- [ ] single-CPU boot unchanged.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** P03, P04.


# P03 — SMP scheduler and lock audit

**Work package:** SMP and architecture portability  
**Prerequisites:** [P02 — x64 AP startup and per-CPU interrupt resources](tasks/P02-x64-ap-startup-and-per-cpu-interrupt-resources.md), [S08 — Scheduler scale and waitable thread joins](tasks/S08-scheduler-scale-and-waitable-thread-joins.md)  
**Dependency wave:** 8 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: ThreadManager, SpinLock, Preemption, ProcessManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Move scheduler current context and preemption state per CPU
2. serialize ready queues and thread state ownership, add wake/reschedule IPI, prohibit simultaneous execution of one thread
3. document lock order and IRQ-safe call sites
4. initially no migration while pinned


## Acceptance tests and evidence

- [ ] 2/4 CPU stress proves no double-run, deadlock, lost wake or state corruption.
- [ ] affinity respected.
- [ ] failure keeps unsupported SMP features disabled.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** P05, P06.


# P04 — SMP TLB shootdown and address-space quiescence

**Work package:** SMP and architecture portability  
**Prerequisites:** [P02 — x64 AP startup and per-CPU interrupt resources](tasks/P02-x64-ap-startup-and-per-cpu-interrupt-resources.md), [M02 — Commit, decommit and protection changes](tasks/M02-commit-decommit-and-protection-changes.md)  
**Dependency wave:** 8 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: VMM, CpuArchitecture, APIC/IPI, ProcessManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Track active CPUs per address space under synchronization
2. invalidate changed pages locally and send targeted IPIs, wait for acknowledgments before reuse
3. serialize CPU enter/leave and page changes
4. timeout quarantines pages, never assumes flush


## Acceptance tests and evidence

- [ ] Remote CPU cannot read old mapping after revocation.
- [ ] race with root switch, timeout and offline CPU tested.
- [ ] no free before acknowledgments.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** F12, P05, P06.


# P05 — SMP time and preemption validation

**Work package:** SMP and architecture portability  
**Prerequisites:** [P03 — SMP scheduler and lock audit](tasks/P03-smp-scheduler-and-lock-audit.md), [P04 — SMP TLB shootdown and address-space quiescence](tasks/P04-smp-tlb-shootdown-and-address-space-quiescence.md)  
**Dependency wave:** 9 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: KernelClock, scheduler timers, CPU affinity. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Validate monotonic source across CPUs, prefer verified global source or calibrated synchronized TSC
2. per-CPU timer setup and reschedule delivery
3. stress deadline expiry across migration, extended state and locks
4. document unsupported CPU features


## Acceptance tests and evidence

- [ ] 2/4 CPU monotonic readings nondecreasing and timed waits correct.
- [ ] capability expiry cannot be bypassed on migration.
- [ ] no enabled backend without evidence.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** R07.


# P06 — ARM64 SMP and TLB backend

**Work package:** SMP and architecture portability  
**Prerequisites:** [B03 — Fix ARM64 EFI build and boot baseline](tasks/B03-fix-arm64-efi-build-and-boot-baseline.md), [I05 — ARM64 exception entry and GIC](tasks/I05-arm64-exception-entry-and-gic.md), [S07 — ARM64 scheduler runtime validation](tasks/S07-arm64-scheduler-runtime-validation.md), [P03 — SMP scheduler and lock audit](tasks/P03-smp-scheduler-and-lock-audit.md), [P04 — SMP TLB shootdown and address-space quiescence](tasks/P04-smp-tlb-shootdown-and-address-space-quiescence.md)  
**Dependency wave:** 9 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: ARM64 GIC/PSCI, CpuArchitecture, VMM. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Discover CPUs via validated ACPI/DT, implement PSCI CPU startup and SGIs
2. per-CPU state and local timers, architecture TLBI/barriers and acknowledgment contract
3. reuse scheduler core, not x64 APIC assumptions


## Acceptance tests and evidence

- [ ] ARM64 2/4 CPU bring-up, scheduling and remote unmap tested or explicitly blocked.
- [ ] no false SMP support.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** X05.


# P07 — Legacy x86 scope and RISC-V64 bootstrap plan

**Work package:** SMP and architecture portability  
**Prerequisites:** [B01 — Restore reproducible build matrix](tasks/B01-restore-reproducible-build-matrix.md), [I01 — Exception and interrupt source catalogue](tasks/I01-exception-and-interrupt-source-catalogue.md)  
**Dependency wave:** 4 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: Architecture and build configurations, docs. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Keep Win32 compilation where practical
2. document x86 paging/interrupt/scheduler gaps and 32-bit execution policy
3. for RISC-V64 define toolchain, UEFI/SBI, privilege, traps, atomics, Sv39/Sv48, timer and build targets
4. do not enable unsupported code
5. separate future backend implementation into follow-up tickets


## Acceptance tests and evidence

- [ ] Architecture feature matrix and reproducible build probes.
- [ ] no success-returning stubs.
- [ ] explicit owner decision needed before expanding legacy scope.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** X05.


---

# Workstream: Storage, VFS and DMA


# F01 — Deterministic disk image and AHCI read validation

**Work package:** Storage, VFS and DMA  
**Prerequisites:** [B02 — Automate kernel regression captures](tasks/B02-automate-kernel-regression-captures.md)  
**Dependency wave:** 3 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: ImageBuilder, QEMU runner, AHCI, BlockDevice, partition parser. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Generate known raw image with sentinel bytes and MBR/GPT
2. attach read-only or disposable copy
3. compare sector zero and boundary sectors against host bytes
4. test DMA address ceiling, partial read, timeout, and logs
5. distinguish vvfat from actual disk image


## Acceptance tests and evidence

- [ ] Exact payload comparison passes on both x64 CPU models.
- [ ] 0xAA55 discrepancy explained or remains explicitly open.
- [ ] no live host disk writes.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** F02, F11.


# F02 — Partition parser and block-cache adversarial tests

**Work package:** Storage, VFS and DMA  
**Prerequisites:** [F01 — Deterministic disk image and AHCI read validation](tasks/F01-deterministic-disk-image-and-ahci-read-validation.md)  
**Dependency wave:** 4 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: LibKernel/FileSystem, partition and block-cache implementations. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Extend existing synthetic KTests for bad GPT CRC, oversized entry array, overlapping/out-of-range partitions, extended MBR loop, insufficient capacity and parent bounds
2. exercise cache hit, eviction, bypass and write invalidation via mock


## Acceptance tests and evidence

- [ ] No out-of-bounds device access.
- [ ] correct byte counts and cache invalidation.
- [ ] host and kernel test evidence where possible.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** F03, F04, F05.


# F03 — FAT12/16/32 read validation

**Work package:** Storage, VFS and DMA  
**Prerequisites:** [F02 — Partition parser and block-cache adversarial tests](tasks/F02-partition-parser-and-block-cache-adversarial-tests.md)  
**Dependency wave:** 5 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: FAT-family drivers, VFS, fixture generator. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Generate known images for each FAT type, nested directories and LFN
2. cover packed FAT12 entry crossing sector, bad cluster, chain loop, truncated file, partial and EOF reads
3. compare extracted bytes and names to fixture manifest


## Acceptance tests and evidence

- [ ] All three formats pass real-image and malformed-image cases.
- [ ] no full-file allocation on ReadAt.
- [ ] unsupported writes stay denied.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** F09.


# F04 — exFAT read validation and hardening

**Work package:** Storage, VFS and DMA  
**Prerequisites:** [F02 — Partition parser and block-cache adversarial tests](tasks/F02-partition-parser-and-block-cache-adversarial-tests.md)  
**Dependency wave:** 5 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: exFAT FAT-family implementation, VFS. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Test checksum and backup boot region policy, upcase-table expansion, active FAT, contiguous and chained streams, valid-data length, nested directories, Unicode and corrupt entry sets
2. fix only demonstrated issues
3. reject unsupported features


## Acceptance tests and evidence

- [ ] Real image lookup and range reads exact.
- [ ] corrupt metadata rejected.
- [ ] partial byte count correct.
- [ ] no claim of writable exFAT.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** F09.


# F05 — Ext2 and clean Ext3 validation

**Work package:** Storage, VFS and DMA  
**Prerequisites:** [F02 — Partition parser and block-cache adversarial tests](tasks/F02-partition-parser-and-block-cache-adversarial-tests.md)  
**Dependency wave:** 5 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: Ext filesystem driver, VFS. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Test inode sizes, group descriptors, direct/single/double/triple-indirect mapping where supported, sparse blocks, nested UTF-8 names, truncated and corrupt data
2. clean Ext3 mount only, reject dirty journal
3. compare file bytes


## Acceptance tests and evidence

- [ ] Ext2 and clean Ext3 fixtures pass or unsupported subset explicitly reported.
- [ ] unsupported journal recovery rejected.
- [ ] no unbounded traversal.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** F06, F09.


# F06 — Ext4 extent and feature coverage

**Work package:** Storage, VFS and DMA  
**Prerequisites:** [F05 — Ext2 and clean Ext3 validation](tasks/F05-ext2-and-clean-ext3-validation.md)  
**Dependency wave:** 6 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: Ext driver. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Extend fixtures for 64-bit group descriptors, depth-limited extent trees, initialized/unwritten extents, sparse ranges, overflow and corrupt nodes
2. validate feature flags before mount
3. keep indexed directories and metadata checksums rejected until F07


## Acceptance tests and evidence

- [ ] Supported ext4 subset documented and verified.
- [ ] corrupt tree rejected.
- [ ] unsupported flags fail closed.
- [ ] no full ext4 claim.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** F07.


# F07 — Ext4 indexed directories and metadata checksums

**Work package:** Storage, VFS and DMA  
**Prerequisites:** [F06 — Ext4 extent and feature coverage](tasks/F06-ext4-extent-and-feature-coverage.md)  
**Dependency wave:** 7 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: Ext driver. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Implement indexed directory lookup/enumeration and checksum verification as separate internal commits
2. validate node bounds and checksum seed rules against format fixtures
3. keep recovery-required filesystems rejected
4. do not accept unknown incompat features


## Acceptance tests and evidence

- [ ] Known htree and checksum-enabled images pass.
- [ ] bit-flip corruption rejected.
- [ ] linear-directory regressions pass.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** F08.


# F08 — Ext journal recovery design and read-only replay

**Work package:** Storage, VFS and DMA  
**Prerequisites:** [F07 — Ext4 indexed directories and metadata checksums](tasks/F07-ext4-indexed-directories-and-metadata-checksums.md)  
**Dependency wave:** 8 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: Ext driver, block cache. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. First implement bounded journal parser and transaction validation for supported clean/dirty features
2. replay only into a disposable overlay, not original media
3. validate sequence, checksums, revoke records and block bounds
4. leave unsupported cases rejected
5. require separate reviewed write support before on-disk replay


## Acceptance tests and evidence

- [ ] Crash fixtures produce expected read-only view or explicit rejection.
- [ ] original image unchanged.
- [ ] malformed journal cannot write outside partition.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** No direct dependent task in this pack..


# F09 — VFS mount, handle and path lifetime

**Work package:** Storage, VFS and DMA  
**Prerequisites:** [F03 — FAT12/16/32 read validation](tasks/F03-fat12-16-32-read-validation.md), [F04 — exFAT read validation and hardening](tasks/F04-exfat-read-validation-and-hardening.md), [F05 — Ext2 and clean Ext3 validation](tasks/F05-ext2-and-clean-ext3-validation.md)  
**Dependency wave:** 6 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: VFS and ESP_FS_Context, FileHandle, future ObjectManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Add stable mount identity, handle lifetime, ref protection during unmount and normalized path/mount routing
2. define case rules delegated to driver, reject escape from scoped mount
3. support metadata and enumeration capacity
4. maintain read-only behavior


## Acceptance tests and evidence

- [ ] Open handle vs unmount race safe, nested path tests, traversal denial, partial read and EOF correct.
- [ ] no leaked mount context.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** D03, F10, F13.


# F10 — Capability-gated VFS syscalls

**Work package:** Storage, VFS and DMA  
**Prerequisites:** [F09 — VFS mount, handle and path lifetime](tasks/F09-vfs-mount-handle-and-path-lifetime.md), [O02 — Kernel object and handle manager](tasks/O02-kernel-object-and-handle-manager.md), [O05 — Capability enforcement for resource objects](tasks/O05-capability-enforcement-for-resource-objects.md), [U05 — Kernel syscall service registration and ABI table](tasks/U05-kernel-syscall-service-registration-and-abi-table.md)  
**Dependency wave:** 11 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: VFS, SecurityManager, SyscallDispatcher. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Expose open/read/seek/query/enumerate/close via typed handles
2. authorize per mount/path/operation, validate user buffer and return counts
3. pin file/mount during asynchronous operation
4. deny writes until driver explicitly supports them


## Acceptance tests and evidence

- [ ] Unauthorized path and cross-process handle fail.
- [ ] valid user reads match fixtures.
- [ ] revoked access denied.
- [ ] close during operation safe.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** R09, R11.


# F11 — DMA timeout recovery and device quiescence

**Work package:** Storage, VFS and DMA  
**Prerequisites:** [F01 — Deterministic disk image and AHCI read validation](tasks/F01-deterministic-disk-image-and-ahci-read-validation.md), [S04 — Kernel work queues](tasks/S04-kernel-work-queues.md)  
**Dependency wave:** 5 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: PageAllocator/DmaBuffer, CacheMaintenance, AHCI. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Add explicit device reset/stop completion contract, ownership state machine and deferred cleanup
2. retain device-owned buffers on timeout until stop proven
3. synchronize cache and barriers
4. ensure no reuse on error path


## Acceptance tests and evidence

- [ ] Simulated timeout quarantines buffer, verified reset permits release.
- [ ] double-complete rejected.
- [ ] normal AHCI diagnostic passes.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** F12, F13, H06.


# F12 — DMA scatter/gather and IOMMU groundwork

**Work package:** Storage, VFS and DMA  
**Prerequisites:** [F11 — DMA timeout recovery and device quiescence](tasks/F11-dma-timeout-recovery-and-device-quiescence.md), [P04 — SMP TLB shootdown and address-space quiescence](tasks/P04-smp-tlb-shootdown-and-address-space-quiescence.md)  
**Dependency wave:** 9 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: DMA manager, PCI/device discovery, VMM. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Define device address masks, segments, direction and mapping lifetime
2. implement scatter/gather with bounds and contiguous fallback
3. introduce IOMMU backend contract with explicit Unsupported if absent
4. never grant direct device DMA to untrusted process without enforced isolation


## Acceptance tests and evidence

- [ ] Segment bounds/mask/failure rollback tests.
- [ ] device mapping revoked before page release.
- [ ] no unsupported IOMMU security claim.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** No direct dependent task in this pack..


# F13 — Writable filesystem and storage policy

**Work package:** Storage, VFS and DMA  
**Prerequisites:** [F09 — VFS mount, handle and path lifetime](tasks/F09-vfs-mount-handle-and-path-lifetime.md), [F11 — DMA timeout recovery and device quiescence](tasks/F11-dma-timeout-recovery-and-device-quiescence.md)  
**Dependency wave:** 7 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: VFS, block devices, FAT/Ext/exFAT adapters. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Define flush, ordering, write capability and read-only mount defaults
2. first add mock RAM-backed writer to validate create/write/truncate/rename/delete and partial failure
3. then split real FAT, exFAT, Ext writes into follow-up tickets with format-specific crash consistency
4. do not enable production write from this task


## Acceptance tests and evidence

- [ ] RAM-backed write and fault tests pass, existing disks read-only, unsupported writes rejected.
- [ ] follow-up tickets enumerate each filesystem's persistence invariants.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** No direct dependent task in this pack..


---

# Workstream: Executable loader and ABI


# L01 — Common executable image contract

**Work package:** Executable loader and ABI  
**Prerequisites:** [B01 — Restore reproducible build matrix](tasks/B01-restore-reproducible-build-matrix.md)  
**Dependency wave:** 2 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: LibCommon BinaryReader and PE/ELF wire definitions, LibKernel executable parsers. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Reuse existing bounded reader rather than duplicate it
2. define format/machine/word size/purpose/ABI as independent fields, segments with file and memory size, entry, relocation/dependency/TLS descriptors
3. add memory and VFS reader adapters, separate parse from execution


## Acceptance tests and evidence

- [ ] Equivalent memory/file parse, truncated and overflow rejection.
- [ ] no allocation/mapping side effects from parse.
- [ ] PE and ELF adapters share model.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** L02, L03, L08.


# L02 — PE32 and PE32+ image validation

**Work package:** Executable loader and ABI  
**Prerequisites:** [L01 — Common executable image contract](tasks/L01-common-executable-image-contract.md)  
**Dependency wave:** 3 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: Existing PE parsers in LibBoot/LibKernel, LibCommon. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Validate headers, section ranges, overlaps, permissions, alignment, entrypoint and directories
2. preserve bootloader behavior and existing relocations
3. add parse-only test corpus for both widths and supported machines
4. reject unsupported relocation types before mapping


## Acceptance tests and evidence

- [ ] Valid fixtures parse, malformed directories and W+X rejected, boot PE still loads.
- [ ] no foreign executable execution claim.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** L04.


# L03 — ELF32 and ELF64 image validation

**Work package:** Executable loader and ABI  
**Prerequisites:** [L01 — Common executable image contract](tasks/L01-common-executable-image-contract.md)  
**Dependency wave:** 3 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: Existing ELF parsers, LibCommon. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Validate EI_CLASS/data/machine, ELF/program headers, PT_LOAD file/memory bounds, alignment, entry, overlaps
2. do not require section table
3. preserve BinaryReader validity propagation
4. reject unsupported dynamic or relocation features explicitly


## Acceptance tests and evidence

- [ ] Valid stripped ELF parses, malformed/truncated/overflow images fail.
- [ ] both widths tested.
- [ ] no kernel mapping during parse.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** L04.


# L04 — Common image mapper and relocations

**Work package:** Executable loader and ABI  
**Prerequisites:** [L02 — PE32 and PE32+ image validation](tasks/L02-pe32-and-pe32-image-validation.md), [L03 — ELF32 and ELF64 image validation](tasks/L03-elf32-and-elf64-image-validation.md), [M02 — Commit, decommit and protection changes](tasks/M02-commit-decommit-and-protection-changes.md)  
**Dependency wave:** 4 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: VMM, executable loading infrastructure. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Reserve range, commit zeroed pages, copy loadable bytes and BSS, validate/apply only supported PE/ELF relocations, apply final W^X permissions
2. transactionally unwind on error
3. separate trusted module and user policies
4. no implicit execution


## Acceptance tests and evidence

- [ ] BSS zero, relocated entry correct, malformed relocations fail and free mapping, final protections validated.
- [ ] loader never trusts image privilege flags.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** D03, L05, L06.


# L05 — Native executable process launch

**Work package:** Executable loader and ABI  
**Prerequisites:** [L04 — Common image mapper and relocations](tasks/L04-common-image-mapper-and-relocations.md), [U03 — First isolated x64 user program](tasks/U03-first-isolated-x64-user-program.md), [S06 — Process exit and fault cleanup state machine](tasks/S06-process-exit-and-fault-cleanup-state-machine.md)  
**Dependency wave:** 9 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: ProcessManager, ThreadManager, image mapper, startup ABI. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Bind loader result to trusted process creation and capabilities
2. build user stack/entry parameters, initial environment and exit route
3. choose PE/ELF native fixture compiled for MyOS
4. rollback on image or thread failure


## Acceptance tests and evidence

- [ ] Native process launches, exits, faults safely.
- [ ] no leaked pages or process slot.
- [ ] incompatible CPU/ABI denied.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** L07, X01, X02, X03.


# L06 — PE imports/exports and ELF dynamic linking

**Work package:** Executable loader and ABI  
**Prerequisites:** [L04 — Common image mapper and relocations](tasks/L04-common-image-mapper-and-relocations.md)  
**Dependency wave:** 5 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: Executable loader, proposed user loader service. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Implement versioned export resolver with bounds and dependency graph
2. PE import/ordinal tables and selected ELF dynamic relocation/symbol types, reject unresolved/cyclic unsupported dependencies
3. use explicit search roots and module identity
4. keep user library resolution outside privileged kernel where possible


## Acceptance tests and evidence

- [ ] Two fixture libraries link and call.
- [ ] invalid ordinal/symbol, cycle, duplicate symbol policy and missing dependency tested.
- [ ] no arbitrary search paths.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** L07.


# L07 — TLS, CRT and unwind contract

**Work package:** Executable loader and ABI  
**Prerequisites:** [L05 — Native executable process launch](tasks/L05-native-executable-process-launch.md), [L06 — PE imports/exports and ELF dynamic linking](tasks/L06-pe-imports-exports-and-elf-dynamic-linking.md)  
**Dependency wave:** 10 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: Native loader, LibCPP, ThreadManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Define initial and per-thread TLS storage and alignment, ABI-specific TLS initialization
2. run supported user initializers and finalizers in user context
3. document supported unwind metadata and reject unsupported cases
4. do not run user constructors in kernel


## Acceptance tests and evidence

- [ ] Two threads observe independent TLS, initializer ordering and failure cleanup tested.
- [ ] normal exit versus crash distinguished.
- [ ] no unsupported unwind claim.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** R09, R11.


# L08 — MyOS ABI metadata and toolchain probes

**Work package:** Executable loader and ABI  
**Prerequisites:** [L01 — Common executable image contract](tasks/L01-common-executable-image-contract.md)  
**Dependency wave:** 3 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: LibCommon executable format definitions, project/toolchain docs. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Document proposed PE subsystem categories 0x4D01/02/03 and ELF EI_OSABI 0xE1/E2/E3
2. test whether MSVC/linker and LLVM accept or require post-link metadata/manifest
3. keep runtime, architecture and requested privilege independent
4. loader policy, not header, grants trust
5. sign final bytes after metadata modifications


## Acceptance tests and evidence

- [ ] Reproducible fixture generation or documented toolchain blocker.
- [ ] parsing recognizes declared values without granting privilege.
- [ ] ordinary EFI boot unaffected.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** D01.


---

# Workstream: Kernel objects, handles and capabilities


# O01 — Common kernel status and compact ABI definitions

**Work package:** Kernel objects, handles and capabilities  
**Prerequisites:** [B01 — Restore reproducible build matrix](tasks/B01-restore-reproducible-build-matrix.md)  
**Dependency wave:** 2 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: proposed System/Objects, LibCommon public ABI headers. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Define fixed-width status family and versioned size headers, explicit 32-bit control masks and enum subfields
2. preserve existing UINT64 ProcessId/KernelThreadId/CapabilityGrantId
3. use UINT16 participant count only with checked process-limit assertion
4. reserve zero/unknown values and specify byte order
5. no compiler bitfield ABI


## Acceptance tests and evidence

- [ ] Static assertions compile in build matrix, invalid reserved bits rejected, overflow tests, existing IDs not narrowed.
- [ ] status conversion explicit.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** O02, T01.


# O02 — Kernel object and handle manager

**Work package:** Kernel objects, handles and capabilities  
**Prerequisites:** [O01 — Common kernel status and compact ABI definitions](tasks/O01-common-kernel-status-and-compact-abi-definitions.md), [S06 — Process exit and fault cleanup state machine](tasks/S06-process-exit-and-fault-cleanup-state-machine.md)  
**Dependency wave:** 7 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: proposed System/Objects, ProcessManager, SecurityManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Add kernel-private object descriptors with type ID, rights and lifecycle, per-process handle table and opaque stale-safe token (slot+generation or nonreused ID at handle layer, not payload)
2. lookup pins object during use, close idempotence policy, restricted duplication and transfer
3. integrate process cleanup hook


## Acceptance tests and evidence

- [ ] Wrong process/type/rights/stale handle denied, capacity/overflow tested.
- [ ] close versus operation safe.
- [ ] final destructor exactly once outside locks.
- [ ] no user-editable descriptors.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** C01, D02, F10, H01, O03, O04, O05, T01.


# O03 — Wrap native threads, events and processes as typed objects

**Work package:** Kernel objects, handles and capabilities  
**Prerequisites:** [O02 — Kernel object and handle manager](tasks/O02-kernel-object-and-handle-manager.md), [S08 — Scheduler scale and waitable thread joins](tasks/S08-scheduler-scale-and-waitable-thread-joins.md)  
**Dependency wave:** 8 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: ThreadManager, ProcessManager, ObjectManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Register well-known process/thread/event types and use typed handles without exposing raw IDs as authorization
2. hold native object alive while handles or wait registrations exist
3. define wait/query/start/close semantics separately
4. avoid conflating thread join with handle close


## Acceptance tests and evidence

- [ ] Multiple handles refer to same object, invalid type rejected, wait and close race safe, existing scheduler KTests pass.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** T06, U06.


# O04 — Asynchronous operation objects and completion queues

**Work package:** Kernel objects, handles and capabilities  
**Prerequisites:** [O02 — Kernel object and handle manager](tasks/O02-kernel-object-and-handle-manager.md), [S03 — Bounded deadline manager](tasks/S03-bounded-deadline-manager.md), [S04 — Kernel work queues](tasks/S04-kernel-work-queues.md)  
**Dependency wave:** 8 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: proposed System/Objects/AsyncOperation, IPC/CompletionQueue. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Define pending/running/completed/failed/cancelled state, result/status, cancellation token and exactly-once completion
2. queue bounded notifications, retain backing until work completes
3. use deadlines and work queues, no blocked thread per request


## Acceptance tests and evidence

- [ ] Completion vs cancel vs timeout races produce one terminal state.
- [ ] full queue has documented retry/backpressure.
- [ ] process exit drains or cancels safely.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** C01, C04, H05, H07, T06.


# O05 — Capability enforcement for resource objects

**Work package:** Kernel objects, handles and capabilities  
**Prerequisites:** [O02 — Kernel object and handle manager](tasks/O02-kernel-object-and-handle-manager.md)  
**Dependency wave:** 8 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: SecurityManager, ProcessManager, ObjectManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Extend capability types/scopes for handle creation/duplication/transfer, IPC, runtime metadata, JIT and shared memory
2. validate kernel clock and trusted caller, deny by default
3. use grant lifetime pin or revalidate at commit to avoid TOCTOU
4. revoke active mappings via explicit work when grant contract demands


## Acceptance tests and evidence

- [ ] Missing/request-only/expired/revoked and wrong-scope grants denied.
- [ ] no child inheritance.
- [ ] concurrent revoke cannot authorize new access.
- [ ] no user-supplied clock.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** C01, F10, H01, H03, H08, R01, U06.


---

# Workstream: Shared memory and ownership


# H01 — Opaque shared memory object descriptor

**Work package:** Shared memory and ownership  
**Prerequisites:** [M05 — Refcounted physical backing for shared mappings](tasks/M05-refcounted-physical-backing-for-shared-mappings.md), [O02 — Kernel object and handle manager](tasks/O02-kernel-object-and-handle-manager.md), [O05 — Capability enforcement for resource objects](tasks/O05-capability-enforcement-for-resource-objects.md)  
**Dependency wave:** 9 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: proposed System/Memory/Shared, ObjectManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Create page-backed opaque blocks with requested size, backing handle, owner ProcessId (UINT64), participant index, 32-bit control flags and UINT16 strong/weak counts if capacity permits
2. keep metadata kernel-only
3. use owner kind/state not fake process ID
4. keep mapping/DMA counts in backing subsystem
5. no per-language generation field


## Acceptance tests and evidence

- [ ] Descriptor layout asserted for actual typedefs.
- [ ] allocation size distinct from page-rounded size.
- [ ] payload writes cannot alter descriptor.
- [ ] count limits enforced.
- [ ] no object-heap inspection.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** H02.


# H02 — Unique process participant and reverse index

**Work package:** Shared memory and ownership  
**Prerequisites:** [H01 — Opaque shared memory object descriptor](tasks/H01-opaque-shared-memory-object-descriptor.md)  
**Dependency wave:** 10 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: SharedMemoryManager, ProcessManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Create one record per process/object aggregating retained/weak/borrow access flags
2. separate permission from live retention
3. maintain object participant list and per-process reverse index atomically
4. retain/release idempotent or explicit duplicate error
5. borrow operation counts separate from process counts


## Acceptance tests and evidence

- [ ] Many local references produce one process retention.
- [ ] duplicate import does not increment.
- [ ] process exit finds only its own records.
- [ ] underflow/overflow and rollback tested.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** H03, H08, R05.


# H03 — Map, borrow and revoke shared memory

**Work package:** Shared memory and ownership  
**Prerequisites:** [H02 — Unique process participant and reverse index](tasks/H02-unique-process-participant-and-reverse-index.md), [M05 — Refcounted physical backing for shared mappings](tasks/M05-refcounted-physical-backing-for-shared-mappings.md), [O05 — Capability enforcement for resource objects](tasks/O05-capability-enforcement-for-resource-objects.md)  
**Dependency wave:** 11 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: SharedMemoryManager, VMM, capability manager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Map only authorized independently revocable backing pages with per-process read/write rights
2. borrow scoped to operation/deadline, weak token alone never guarantees access
3. revoke handles/mappings before release
4. on single CPU require active-root quiescence, on SMP require P04
5. do not use raw pointers as ownership


## Acceptance tests and evidence

- [ ] Two processes access same data.
- [ ] readonly write denied.
- [ ] revoke leaves stale pointer unmapped.
- [ ] shared frames not freed while another mapping or pin exists.
- [ ] SMP feature gated.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** H04, H07.


# H04 — Owner exit and explicit release recovery

**Work package:** Shared memory and ownership  
**Prerequisites:** [H03 — Map, borrow and revoke shared memory](tasks/H03-map-borrow-and-revoke-shared-memory.md), [S06 — Process exit and fault cleanup state machine](tasks/S06-process-exit-and-fault-cleanup-state-machine.md)  
**Dependency wave:** 12 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: SharedMemoryManager, ProcessManager cleanup hooks. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Distinguish exit/crash/release/delete
2. atomically remove dying process participation and stop new access
3. if strong holders survive preserve allocation and choose authorized successor or protected custody
4. if only weak holders remain start interest query
5. no synchronous wait under teardown locks


## Acceptance tests and evidence

- [ ] Owner and nonowner crash fixtures, duplicate exit, explicit delete respects protected strong rights, no leaked participation or wait on dead GC.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** H05.


# H05 — Bounded kernel custodianship

**Work package:** Shared memory and ownership  
**Prerequisites:** [H04 — Owner exit and explicit release recovery](tasks/H04-owner-exit-and-explicit-release-recovery.md), [O04 — Asynchronous operation objects and completion queues](tasks/O04-asynchronous-operation-objects-and-completion-queues.md), [S03 — Bounded deadline manager](tasks/S03-bounded-deadline-manager.md), [S04 — Kernel work queues](tasks/S04-kernel-work-queues.md)  
**Dependency wave:** 13 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: SharedMemoryManager, DeadlineManager, completion/notification queues. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Send interest request to remaining holders with bounded response deadline and recovery token in side record
2. no response means no renewed weak interest
3. any valid temporary interest starts fixed nonrenewable custody period
4. allow separate authorized permanent ownership transfer
5. use monotonic clock
6. charge custody quota and prohibit perpetual renewals


## Acceptance tests and evidence

- [ ] No-interest immediately starts safe reclaim.
- [ ] yes retains until deadline, late/stale replies ignored, repeated requests cannot extend.
- [ ] protected strong references preserved.
- [ ] clock failure fails closed and queues safe recovery.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** H06, R05.


# H06 — Secure reclamation and quarantine

**Work package:** Shared memory and ownership  
**Prerequisites:** [H05 — Bounded kernel custodianship](tasks/H05-bounded-kernel-custodianship.md), [F11 — DMA timeout recovery and device quiescence](tasks/F11-dma-timeout-recovery-and-device-quiescence.md)  
**Dependency wave:** 14 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: SharedMemoryManager, VMM, DMA, PageAllocator, WorkQueue. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Reject new access on revoking, notify holders, detach handles and mappings, invalidate TLBs and drain operations/pins/DMA
2. if any access uncertain quarantine
3. zero backing only after quiescence, then release pages
4. completion notification uses tombstone/notification token not freed descriptor
5. ensure allocator zero policy applies cross-domain


## Acceptance tests and evidence

- [ ] Crash/timeout/revocation tests, stale handle rejected, outstanding DMA blocks free, zero contents observed on reuse, exactly-once cleanup.
- [ ] deadline starts revocation not unconditional free.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** R13.


# H07 — Exclusive buffer ownership transfer

**Work package:** Shared memory and ownership  
**Prerequisites:** [H03 — Map, borrow and revoke shared memory](tasks/H03-map-borrow-and-revoke-shared-memory.md), [O04 — Asynchronous operation objects and completion queues](tasks/O04-asynchronous-operation-objects-and-completion-queues.md)  
**Dependency wave:** 12 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: SharedMemoryManager, VMM, IPC transfer contract. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Implement move of independently transferable page backing: validate sender ownership/recipient authorization, reserve destination, freeze source, revoke source mappings and drain operations, commit new owner/mapping atomically or restore source on failure
2. reject ordinary moving GC object pages and incompatible layouts


## Acceptance tests and evidence

- [ ] Same backing transferred with zero payload copies.
- [ ] source access denied, destination data intact.
- [ ] failure at each step rolls back or quarantines.
- [ ] no simultaneous exclusive mappings.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** C02.


# H08 — Conservative cross-runtime strong ownership cycle checks

**Work package:** Shared memory and ownership  
**Prerequisites:** [H02 — Unique process participant and reverse index](tasks/H02-unique-process-participant-and-reverse-index.md), [O05 — Capability enforcement for resource objects](tasks/O05-capability-enforcement-for-resource-objects.md)  
**Dependency wave:** 11 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: proposed System/RuntimeInterop/OwnershipGraph, ObjectManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Track declared process/ownership-domain dependency edges only for persistent owning exports, not value copies or ordinary IPC
2. for new edge A->B test B reaches A under graph lock
3. bounded traversal fails closed, reference counts per edge checked
4. remove edges on release/exit, require weak/borrow alternatives
5. document false positives and hidden local graph limits


## Acceptance tests and evidence

- [ ] A->B->A and A->B->C->A rejected including concurrent attempts.
- [ ] weak/copy allowed.
- [ ] unrelated local cycles not inspected.
- [ ] graph capacity/rollback and process exit tested.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** C03, T07.


---

# Workstream: IPC and runtime transitions


# C01 — IPC endpoint and bounded message queues

**Work package:** IPC and runtime transitions  
**Prerequisites:** [O02 — Kernel object and handle manager](tasks/O02-kernel-object-and-handle-manager.md), [O04 — Asynchronous operation objects and completion queues](tasks/O04-asynchronous-operation-objects-and-completion-queues.md), [O05 — Capability enforcement for resource objects](tasks/O05-capability-enforcement-for-resource-objects.md)  
**Dependency wave:** 9 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: proposed System/IPC, ObjectManager, WorkQueue. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Create typed endpoint handles, send/receive queues, immutable message headers with kernel-authenticated sender and bounded payload
2. support request/reply correlation and timeout
3. capability-scope both endpoint and operations
4. backpressure instead of unbounded allocations


## Acceptance tests and evidence

- [ ] Concurrent send/receive, queue full, unauthorized sender, endpoint close, timeout and malformed message tested.
- [ ] no kernel pointer exposed.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** C02, C03, C04.


# C02 — IPC copy, borrow, share and move attachments

**Work package:** IPC and runtime transitions  
**Prerequisites:** [C01 — IPC endpoint and bounded message queues](tasks/C01-ipc-endpoint-and-bounded-message-queues.md), [H07 — Exclusive buffer ownership transfer](tasks/H07-exclusive-buffer-ownership-transfer.md)  
**Dependency wave:** 13 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: IPC, SharedMemoryManager, safe user copy. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Define tagged transfer mode and attachment limits
2. copy metadata to kernel once, validate rights and ownership before delivery
3. transactionally duplicate/share/move handles only after recipient acceptance or defined queued ownership
4. on cancellation roll back/release
5. do not allow raw foreign pointers


## Acceptance tests and evidence

- [ ] Each transfer mode tested, send failure retains ownership, recipient crash cleans queued attachment, malformed sizes rejected.
- [ ] no implicit strong reference.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** D05, T04.


# C03 — Transition provenance and callback/deadlock control

**Work package:** IPC and runtime transitions  
**Prerequisites:** [C01 — IPC endpoint and bounded message queues](tasks/C01-ipc-endpoint-and-bounded-message-queues.md), [H08 — Conservative cross-runtime strong ownership cycle checks](tasks/H08-conservative-cross-runtime-strong-ownership-cycle-checks.md)  
**Dependency wave:** 12 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: IPC, RuntimeInterop, ThreadManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Issue kernel-owned transition ID, parent/root and trusted caller/target metadata
2. track bounded nested call depth
3. independently authorize callbacks, never inherit elevated capabilities
4. maintain wait-for graph separately from ownership graph, reject blocking cycle before wait


## Acceptance tests and evidence

- [ ] Nested A->B->A nonblocking callback permitted when authorized.
- [ ] blocked circular wait rejected.
- [ ] spoofed parent/caller denied.
- [ ] context cleaned on timeout/exit.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** T04.


# C04 — Runtime notification and subscription delivery

**Work package:** IPC and runtime transitions  
**Prerequisites:** [C01 — IPC endpoint and bounded message queues](tasks/C01-ipc-endpoint-and-bounded-message-queues.md), [O04 — Asynchronous operation objects and completion queues](tasks/O04-asynchronous-operation-objects-and-completion-queues.md)  
**Dependency wave:** 10 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: IPC, ObjectManager, completion queues. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Register per-process bounded subscription for owner exit, reclaim, pressure and completion events
2. sequence/token identifies event and object, prevent stale response and cross-process subscription
3. coalesce advisory events but preserve critical revocation state via query/resync
4. no runtime callback from IRQ or kernel lock


## Acceptance tests and evidence

- [ ] Queue saturation and resync tested.
- [ ] unauthorized subscription denied.
- [ ] exited receiver removed.
- [ ] no loss of authoritative revocation state.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** R01, R03, R04, R05, R09, R11.


---

# Workstream: Modules and drivers


# D01 — Driver ABI and privilege domain specification

**Work package:** Modules and drivers  
**Prerequisites:** [L08 — MyOS ABI metadata and toolchain probes](tasks/L08-myos-abi-metadata-and-toolchain-probes.md)  
**Dependency wave:** 4 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: proposed System/Drivers, LibCommon ABI headers, docs. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Define versioned C-compatible descriptor (size/version, machine/ABI, logical R0/R1/R2, capabilities and required service versions), lifecycle states and callbacks load/unload/query/suspend/resume/configure/update
2. enforce R0/R1 native 64-bit on x64/ARM64/RISC-V64, R2 optional 32-bit only with validated architecture compatibility
3. distinguish logical rings from hardware enforcement


## Acceptance tests and evidence

- [ ] ABI size assertions for supported builds, unknown major/flags rejected.
- [ ] no raw C++ layout crossing module boundary.
- [ ] clear isolation matrix and unsupported states.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** D02, X03.


# D02 — Static module registry and service table

**Work package:** Modules and drivers  
**Prerequisites:** [D01 — Driver ABI and privilege domain specification](tasks/D01-driver-abi-and-privilege-domain-specification.md), [O02 — Kernel object and handle manager](tasks/O02-kernel-object-and-handle-manager.md)  
**Dependency wave:** 8 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: proposed System/Modules, existing built-in drivers. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Register built-ins with descriptor and dependency list
2. validate unique identity, ABI versions and capability requests
3. use topological load order and reverse unload, detect cycles
4. expose narrow core services instead of writable GDT/page/syscall tables


## Acceptance tests and evidence

- [ ] Mock module init/failure/cycle/capacity tests.
- [ ] no service use after unload.
- [ ] core ownership enforced.
- [ ] boot-critical drivers remain static.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** D03, D04, D06.


# D03 — Trusted dynamic module loading

**Work package:** Modules and drivers  
**Prerequisites:** [D02 — Static module registry and service table](tasks/D02-static-module-registry-and-service-table.md), [L04 — Common image mapper and relocations](tasks/L04-common-image-mapper-and-relocations.md), [F09 — VFS mount, handle and path lifetime](tasks/F09-vfs-mount-handle-and-path-lifetime.md)  
**Dependency wave:** 9 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: Module manager, executable mapper, SYS VFS and preloaded boot modules. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Load from individually preloaded buffers or SYS file reader
2. validate signed manifest and final image through explicit trust policy, machine and required capabilities
3. map RW only during relocation then RX/RO
4. resolve only exported approved services
5. transactional initialization
6. no kernel execution of unsigned/unapproved image


## Acceptance tests and evidence

- [ ] Signed test fixture loads only with installed trust root and policy.
- [ ] tampered/wrong ABI/revoked/unsigned denied.
- [ ] failure leaves no mapping or registration.
- [ ] no trust bypass for boot modules.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** D05.


# D04 — Driver lifecycle quiescence and update

**Work package:** Modules and drivers  
**Prerequisites:** [D02 — Static module registry and service table](tasks/D02-static-module-registry-and-service-table.md), [S04 — Kernel work queues](tasks/S04-kernel-work-queues.md)  
**Dependency wave:** 9 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: Module/driver manager, IRQ, DMA and work queues. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Implement suspend/resume/query/configure with versioned buffers
2. unload marks draining, blocks new calls, unregisters IRQ, cancels work and stops DMA before freeing
3. staged update validates replacement before switch and supports rollback
4. prohibit live update of non-quiescent core modules


## Acceptance tests and evidence

- [ ] Mock driver load/suspend/resume/unload/update success and rollback.
- [ ] callback in flight prevents free.
- [ ] failed DMA stop quarantines.
- [ ] no self-unload deadlock.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** D05.


# D05 — R2 isolated driver and subsystem hosting

**Work package:** Modules and drivers  
**Prerequisites:** [D03 — Trusted dynamic module loading](tasks/D03-trusted-dynamic-module-loading.md), [D04 — Driver lifecycle quiescence and update](tasks/D04-driver-lifecycle-quiescence-and-update.md), [U06 — Process/thread/memory/event native syscalls](tasks/U06-process-thread-memory-event-native-syscalls.md), [C02 — IPC copy, borrow, share and move attachments](tasks/C02-ipc-copy-borrow-share-and-move-attachments.md)  
**Dependency wave:** 14 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: ProcessManager, IPC, driver manager, SecurityManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Launch signed/authorized user-mode driver host with scoped MMIO/IRQ/DMA/IPC rights
2. expose brokered operations and async event delivery, no direct privileged tables
3. enforce architecture ABI and explicit 32-bit compatibility gate
4. restart or quarantine failed driver


## Acceptance tests and evidence

- [ ] R2 host cannot map kernel memory or unauthorized device.
- [ ] crash leaves no live IRQ or DMA mapping.
- [ ] client sees failure.
- [ ] unsupported 32-bit execution denied.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** R14, X06.


# D06 — Loadable exception, interrupt and syscall policy modules

**Work package:** Modules and drivers  
**Prerequisites:** [D02 — Static module registry and service table](tasks/D02-static-module-registry-and-service-table.md), [I04 — Interrupt module lifetime and deferred dispatch](tasks/I04-interrupt-module-lifetime-and-deferred-dispatch.md), [U05 — Kernel syscall service registration and ABI table](tasks/U05-kernel-syscall-service-registration-and-abi-table.md)  
**Dependency wave:** 11 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: InterruptDispatcher, SyscallDispatcher, module manager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Define registry for supported fault policy, device IRQ and ABI service handlers
2. core keeps entry, frame validation, dispatch tables, acknowledgment and privilege return
3. module loading happens in normal thread context before use or deferred after safe event
4. enforce capability and in-flight references
5. missing critical handlers fail closed


## Acceptance tests and evidence

- [ ] Reserved vectors/tables cannot be replaced by driver.
- [ ] unregistered service returns error.
- [ ] unload races safe.
- [ ] no demand-load in NMI/fault/IRQ critical path.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** No direct dependent task in this pack..


---

# Workstream: System types and interoperability


# T01 — System type registry

**Work package:** System types and interoperability  
**Prerequisites:** [O01 — Common kernel status and compact ABI definitions](tasks/O01-common-kernel-status-and-compact-abi-definitions.md), [O02 — Kernel object and handle manager](tasks/O02-kernel-object-and-handle-manager.md)  
**Dependency wave:** 8 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: proposed System/Objects/SystemTypes, LibCommon typed ABI. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Reserve IDs for process/thread/event/async/file/buffer/scalar/string/record/opaque runtime object
2. register fixed-width descriptors once with namespace, schema version, alignment, size, flags and provider identity
3. keep CLR/JVM layout private
4. validate reserved IDs and scoped registrations


## Acceptance tests and evidence

- [ ] Duplicate/unknown ID and version mismatch rejected.
- [ ] descriptors immutable to users.
- [ ] kernel can query well-known type from handle without inspecting payload.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** R01, T02.


# T02 — Versioned typed value and interface contract

**Work package:** System types and interoperability  
**Prerequisites:** [T01 — System type registry](tasks/T01-system-type-registry.md)  
**Dependency wave:** 9 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: LibCommon ABI headers, System Type Registry. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Define 16-byte scalar/handle value representation (UINT32 type, UINT32 flags, UINT64 value) and separate bounded variable-size descriptor
2. define transfer mode, nullability, byte order, field offsets, signedness and lengths
3. reserve explicit IDL signature/version IDs
4. no native pointer fields in wire data


## Acceptance tests and evidence

- [ ] Static layout assertions in all available targets.
- [ ] malformed mode/type/size/offset rejected.
- [ ] unknown version safe failure.
- [ ] canonical values round-trip.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** T03, T06, T08.


# T03 — Blittability and bounded conversion plans

**Work package:** System types and interoperability  
**Prerequisites:** [T02 — Versioned typed value and interface contract](tasks/T02-versioned-typed-value-and-interface-contract.md), [M04 — Safe user memory copy primitives](tasks/M04-safe-user-memory-copy-primitives.md)  
**Dependency wave:** 10 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: proposed RuntimeInterop/Marshalling, TypeRegistry. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Validate source/destination layouts including size, alignment, padding, scalar encoding, references and lifetime
2. build restricted operation list for bounds check, scalar/byte copy, integer/boolean/string conversion
3. reject narrowing unless policy explicit, no raw object header copying
4. interpret plans in normal thread context, R2 preferred


## Acceptance tests and evidence

- [ ] Identical layouts blit, differing layout converts fieldwise, overflow and malformed UTF rejected.
- [ ] reference-containing records require adapter.
- [ ] bounded execution and padding zeroing tested.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** T04, T05.


# T04 — Typed IPC and native typed service calls

**Work package:** System types and interoperability  
**Prerequisites:** [T03 — Blittability and bounded conversion plans](tasks/T03-blittability-and-bounded-conversion-plans.md), [C02 — IPC copy, borrow, share and move attachments](tasks/C02-ipc-copy-borrow-share-and-move-attachments.md), [C03 — Transition provenance and callback/deadlock control](tasks/C03-transition-provenance-and-callback-deadlock-control.md), [U06 — Process/thread/memory/event native syscalls](tasks/U06-process-thread-memory-event-native-syscalls.md)  
**Dependency wave:** 14 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: IPC, SyscallDispatcher, RuntimeInterop. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Register versioned interface signatures and bind argument/result types, modes and rights
2. validate typed message against contract before dispatch
3. select copy/blit/marshal/borrow/share/move/proxy/construct
4. enforce per-field limits and rollback attachment on error
5. keep simple native calls fast


## Acceptance tests and evidence

- [ ] Native fixture sends typed process info and buffer.
- [ ] malformed schema and unauthorized transfer denied.
- [ ] copy has no ownership edge.
- [ ] failed call leaves no partial object publication.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** T07, T08, X01, X02, X04.


# T05 — Reusable transition stub generation and cache

**Work package:** System types and interoperability  
**Prerequisites:** [T03 — Blittability and bounded conversion plans](tasks/T03-blittability-and-bounded-conversion-plans.md), [M06 — Executable publication and instruction cache sync](tasks/M06-executable-publication-and-instruction-cache-sync.md)  
**Dependency wave:** 11 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: R2 runtime adapters, RIE plan cache, executable publication service. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Start with AOT/generated user-mode stubs from verified plans
2. cache key includes source/target schema+version, ABI, architecture/features and provider lifetime
3. invalidate on provider unload/contract change
4. revalidate dynamic rights on privileged call
5. optional user-mode JIT only after W^X
6. no unrestricted kernel JIT


## Acceptance tests and evidence

- [ ] Cached stub matches interpreter result for fixtures.
- [ ] invalidation and revoked grants tested.
- [ ] malformed plan never executes.
- [ ] benchmark first vs cached invocation and baseline copying.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** R13.


# T06 — Managed system object factory protocol

**Work package:** System types and interoperability  
**Prerequisites:** [T02 — Versioned typed value and interface contract](tasks/T02-versioned-typed-value-and-interface-contract.md), [O03 — Wrap native threads, events and processes as typed objects](tasks/O03-wrap-native-threads-events-and-processes-as-typed-objects.md), [O04 — Asynchronous operation objects and completion queues](tasks/O04-asynchronous-operation-objects-and-completion-queues.md)  
**Dependency wave:** 10 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: R2 adapters, type registry, native object and async APIs. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Define typed return contract for well-known handle/value types and runtime-specific factory registration
2. adapter constructs wrappers in its own runtime, kernel fills only validated flat writable representation or returns opaque handle
3. keep actual System.Object/java.lang.Object headers and GC write barriers runtime-owned
4. no constructors executed in R0


## Acceptance tests and evidence

- [ ] Mock CLR/JVM factory tests consume thread/process/event/async handles, failed construction closes handle.
- [ ] return of wrong type denied.
- [ ] object wrapper lifetime separate from underlying resource.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** R09, R11.


# T07 — Opaque exported object proxies

**Work package:** System types and interoperability  
**Prerequisites:** [T04 — Typed IPC and native typed service calls](tasks/T04-typed-ipc-and-native-typed-service-calls.md), [H08 — Conservative cross-runtime strong ownership cycle checks](tasks/H08-conservative-cross-runtime-strong-ownership-cycle-checks.md)  
**Dependency wave:** 15 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: R2 runtime adapters, RuntimeInterop, ObjectManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Register exported identity and callable interface with provider-scoped opaque token
2. runtime roots actual object while process retention active, native kernel stores only participation and handle
3. weak proxy may resolve only while source live
4. prohibit persistent ownership cycles per H08
5. exporter exit invalidates proxy, unlike self-contained shared data


## Acceptance tests and evidence

- [ ] Mock runtime retains once per importing process.
- [ ] source crash invalidates proxy.
- [ ] weak promotion rechecks graph and rights.
- [ ] callback cannot access unexported heap.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** R13.


# T08 — Binding/IDL generator

**Work package:** System types and interoperability  
**Prerequisites:** [T02 — Versioned typed value and interface contract](tasks/T02-versioned-typed-value-and-interface-contract.md), [T04 — Typed IPC and native typed service calls](tasks/T04-typed-ipc-and-native-typed-service-calls.md)  
**Dependency wave:** 15 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: proposed tools/IDL, LibCommon ABI contracts, R2 SDK. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Implement small deterministic generator from fixed schema (scalar, record, typed handle, buffer and async signature) for C-compatible declarations and C#/Java wrapper skeletons
2. validate unsigned Java semantics, explicit lengths and ownership annotations
3. include version/hash in outputs
4. do not add dependency to freestanding kernel


## Acceptance tests and evidence

- [ ] Golden files and round-trip fixtures reproducible, incompatible schema rejected, generated code compiles where SDK available.
- [ ] no manual per-language ABI drift.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** R09, R11.


---

# Workstream: Managed runtime and GC integration


# R01 — Runtime registry and trusted process attributes

**Work package:** Managed runtime and GC integration  
**Prerequisites:** [O05 — Capability enforcement for resource objects](tasks/O05-capability-enforcement-for-resource-objects.md), [C04 — Runtime notification and subscription delivery](tasks/C04-runtime-notification-and-subscription-delivery.md), [T01 — System type registry](tasks/T01-system-type-registry.md)  
**Dependency wave:** 11 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: proposed System/ManagedRuntime, ProcessManager, SecurityManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Keep ProcessEnvironment and SyscallAbi separate from registered runtime family/instance and memory model
2. allow multiple instances per process through aggregate participation
3. authenticate registration through capability, validate version and feature bits, tie to process cleanup
4. no runtime may self-declare R0/R1


## Acceptance tests and evidence

- [ ] Native/CLR/JVM/mock runtime register with distinct ABI, spoofed process and unauthorized registration fail.
- [ ] process exit removes registrations.
- [ ] existing UINT64 IDs preserved.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** R02, R05, R09, R11, X04.


# R02 — Managed heap region registry

**Work package:** Managed runtime and GC integration  
**Prerequisites:** [R01 — Runtime registry and trusted process attributes](tasks/R01-runtime-registry-and-trusted-process-attributes.md), [M02 — Commit, decommit and protection changes](tasks/M02-commit-decommit-and-protection-changes.md)  
**Dependency wave:** 12 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: ManagedRuntime/HeapRegistry, VMM. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Register existing process-owned VM ranges and generic heap class plus provider-specific generation ID
2. classify young/old/large/pinned/frozen/shared/metadata via masks where useful
3. use checked alignment/extent and reject overlapping incompatible declarations
4. allow dynamic reclassification
5. never inspect object headers or free based on advisory class


## Acceptance tests and evidence

- [ ] Mock GC changes generation safely, foreign or unmapped range rejected, process exit clears metadata.
- [ ] no double counting shared regions.
- [ ] non-generational runtime supported.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** R03, R10, R12.


# R03 — Heap telemetry and memory budgets

**Work package:** Managed runtime and GC integration  
**Prerequisites:** [R02 — Managed heap region registry](tasks/R02-managed-heap-region-registry.md), [C04 — Runtime notification and subscription delivery](tasks/C04-runtime-notification-and-subscription-delivery.md)  
**Dependency wave:** 13 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: ManagedRuntime, VMM, SecurityManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Distinguish kernel-verified reserved/committed/resident/pinned/accounting from advisory live/reclaimable/promotion/GC pause stats
2. version telemetry, validate ranges and rate limits
3. enforce hard budgets from actual allocations, soft limits via notifications
4. charge shared allocation once physically and document logical per-process charges


## Acceptance tests and evidence

- [ ] False telemetry cannot exceed hard quota.
- [ ] invalid metrics rejected/clamped as specified.
- [ ] budget change event and process cleanup tested.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** R04.


# R04 — Memory pressure protocol

**Work package:** Managed runtime and GC integration  
**Prerequisites:** [R03 — Heap telemetry and memory budgets](tasks/R03-heap-telemetry-and-memory-budgets.md), [S04 — Kernel work queues](tasks/S04-kernel-work-queues.md), [C04 — Runtime notification and subscription delivery](tasks/C04-runtime-notification-and-subscription-delivery.md)  
**Dependency wave:** 14 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: ManagedRuntime, PageAllocator/VMM, WorkQueue. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Define normal/moderate/high/critical pressure thresholds and hysteresis
2. issue bounded request with target bytes and deadline, not forced collection
3. runtime responds with actual decommit and status
4. verify freed pages through VMM
5. escalate ordinary reclaim/OOM policy rather than trusting GC report


## Acceptance tests and evidence

- [ ] Mock runtime releases pages and kernel verifies.
- [ ] no-response and dishonest response handled.
- [ ] pressure events coalesce.
- [ ] no GC call under allocator lock.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** R06.


# R05 — Managed shared-memory lifecycle adapter contract

**Work package:** Managed runtime and GC integration  
**Prerequisites:** [R01 — Runtime registry and trusted process attributes](tasks/R01-runtime-registry-and-trusted-process-attributes.md), [H02 — Unique process participant and reverse index](tasks/H02-unique-process-participant-and-reverse-index.md), [H05 — Bounded kernel custodianship](tasks/H05-bounded-kernel-custodianship.md), [C04 — Runtime notification and subscription delivery](tasks/C04-runtime-notification-and-subscription-delivery.md)  
**Dependency wave:** 14 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: R2 runtime interfaces, shared memory and notifications. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Define first-local-interest retain and last-local-interest release, aggregate multiple local runtimes
2. GC revalidates imported wrappers on owner-exit event, responds no interest/temporary retain/request ownership
3. keep collector local liveness private
4. handle revoke by invalidating wrappers and notification resync
5. unmanaged clients use same protocol explicitly


## Acceptance tests and evidence

- [ ] Thousands of local refs use one process record.
- [ ] collector crash requires no callback, weak custody timeout enforced.
- [ ] race between reimport and last release tested.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** R10, R12.


# R06 — System GC coordinator worker

**Work package:** Managed runtime and GC integration  
**Prerequisites:** [R04 — Memory pressure protocol](tasks/R04-memory-pressure-protocol.md), [S03 — Bounded deadline manager](tasks/S03-bounded-deadline-manager.md), [S04 — Kernel work queues](tasks/S04-kernel-work-queues.md)  
**Dependency wave:** 15 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: ManagedRuntime/GcCoordinator, DeadlineManager, WorkQueue. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Implement persistent coordinator waking on pressure, runtime events and deadlines
2. collect advisory stats and schedule requests with bounded quotas
3. keep collector algorithms and safepoints in R2/user runtime
4. never wait for runtime under kernel locks
5. support shutdown and fault containment


## Acceptance tests and evidence

- [ ] Two mock runtimes receive independent requests, unresponsive runtime cannot stall worker.
- [ ] normal workload still progresses, kernel measured page reclaim accurate.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** R07, R08.


# R07 — GC-aware scheduler service classes

**Work package:** Managed runtime and GC integration  
**Prerequisites:** [R06 — System GC coordinator worker](tasks/R06-system-gc-coordinator-worker.md), [P05 — SMP time and preemption validation](tasks/P05-smp-time-and-preemption-validation.md)  
**Dependency wave:** 16 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: ThreadManager, runtime registry, scheduler policy. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Register GC worker threads by authorized runtime, define background/balanced/throughput/low-latency/system service policies with capped CPU budgets
2. allow mandatory collections to progress even under contention
3. use CPU affinity and NUMA hints only where available
4. prevent priority escalation abuse


## Acceptance tests and evidence

- [ ] Synthetic GC/mutator mix compared with baseline, fairness and latency reported.
- [ ] malicious GC label cannot gain unlimited priority.
- [ ] no hard real-time guarantee.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** R08.


# R08 — Adaptive collection policy and benchmarks

**Work package:** Managed runtime and GC integration  
**Prerequisites:** [R06 — System GC coordinator worker](tasks/R06-system-gc-coordinator-worker.md), [R07 — GC-aware scheduler service classes](tasks/R07-gc-aware-scheduler-service-classes.md)  
**Dependency wave:** 17 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: GC coordinator, tests/perf. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Measure allocation rate, verified memory pressure and GC reports
2. start simple hysteresis and bounded collection windows, no forced global stop-the-world
3. compare coordinated vs independent collectors on throughput, p95/p99 pause and memory returned
4. enable optional policy only if evidence supports


## Acceptance tests and evidence

- [ ] Reproducible workload and raw metrics, regression threshold documented.
- [ ] policy disabled by default if no benefit.
- [ ] no invented performance claims.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** No direct dependent task in this pack..


# R09 — Minimal .NET port feasibility and native host

**Work package:** Managed runtime and GC integration  
**Prerequisites:** [R01 — Runtime registry and trusted process attributes](tasks/R01-runtime-registry-and-trusted-process-attributes.md), [T06 — Managed system object factory protocol](tasks/T06-managed-system-object-factory-protocol.md), [T08 — Binding/IDL generator](tasks/T08-binding-idl-generator.md), [U06 — Process/thread/memory/event native syscalls](tasks/U06-process-thread-memory-event-native-syscalls.md), [C04 — Runtime notification and subscription delivery](tasks/C04-runtime-notification-and-subscription-delivery.md), [M06 — Executable publication and instruction cache sync](tasks/M06-executable-publication-and-instruction-cache-sync.md), [L07 — TLS, CRT and unwind contract](tasks/L07-tls-crt-and-unwind-contract.md), [F10 — Capability-gated VFS syscalls](tasks/F10-capability-gated-vfs-syscalls.md)  
**Dependency wave:** 16 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: R2 .NET subsystem, external runtime port workspace, native SDK. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Pin a runtime source version and license
2. inventory OS platform dependencies (threads/TLS, VM, clock, files, signals/faults, JIT, unwind, async)
3. first implement native host/PAL smoke with no full CLR claim
4. choose NativeAOT or CoreCLR path by measured feasibility and record missing APIs
5. use known type factories and shared buffer wrappers


## Acceptance tests and evidence

- [ ] Native host runs on MyOS, dependencies matrix and reproducible build steps.
- [ ] managed hello-world only claimed if actually runs.
- [ ] no desktop CLR embedded in R0.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** R10.


# R10 — .NET runtime integration and managed API bindings

**Work package:** Managed runtime and GC integration  
**Prerequisites:** [R09 — Minimal .NET port feasibility and native host](tasks/R09-minimal-net-port-feasibility-and-native-host.md), [R02 — Managed heap region registry](tasks/R02-managed-heap-region-registry.md), [R05 — Managed shared-memory lifecycle adapter contract](tasks/R05-managed-shared-memory-lifecycle-adapter-contract.md)  
**Dependency wave:** 17 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: R2 .NET adapter, CLR port, native SDK. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Implement runtime registration, VM/budget and pressure callbacks, imported buffer owner using explicit disposal plus GC fallback, SafeHandle-like system wrappers and Task completion bridge
2. use runtime allocation/factories for managed objects
3. enforce JIT publication if supported


## Acceptance tests and evidence

- [ ] Managed fixtures run GC, dispose/retain buffers, await kernel completion and crash cleanup.
- [ ] unsupported feature returns explicit error.
- [ ] no raw CLR objects copied across process.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** R13.


# R11 — Minimal JVM port feasibility and native host

**Work package:** Managed runtime and GC integration  
**Prerequisites:** [R01 — Runtime registry and trusted process attributes](tasks/R01-runtime-registry-and-trusted-process-attributes.md), [T06 — Managed system object factory protocol](tasks/T06-managed-system-object-factory-protocol.md), [T08 — Binding/IDL generator](tasks/T08-binding-idl-generator.md), [U06 — Process/thread/memory/event native syscalls](tasks/U06-process-thread-memory-event-native-syscalls.md), [C04 — Runtime notification and subscription delivery](tasks/C04-runtime-notification-and-subscription-delivery.md), [M06 — Executable publication and instruction cache sync](tasks/M06-executable-publication-and-instruction-cache-sync.md), [L07 — TLS, CRT and unwind contract](tasks/L07-tls-crt-and-unwind-contract.md), [F10 — Capability-gated VFS syscalls](tasks/F10-capability-gated-vfs-syscalls.md)  
**Dependency wave:** 16 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: R2 JVM subsystem, external OpenJDK port workspace, native SDK. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Pin OpenJDK version/license
2. inventory platform services including memory mapping, threads/TLS, signals/faults, clocks, files, atomics, JIT, safepoints and JNI/FFM
3. implement native host smoke then restricted interpreter path where feasible
4. leave JIT disabled until publication and fault handling validated


## Acceptance tests and evidence

- [ ] Host smoke and port dependency matrix with exact build results.
- [ ] Java hello-world claimed only with actual execution.
- [ ] no HotSpot in privileged kernel.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** R12.


# R12 — JVM runtime integration and managed API bindings

**Work package:** Managed runtime and GC integration  
**Prerequisites:** [R11 — Minimal JVM port feasibility and native host](tasks/R11-minimal-jvm-port-feasibility-and-native-host.md), [R02 — Managed heap region registry](tasks/R02-managed-heap-region-registry.md), [R05 — Managed shared-memory lifecycle adapter contract](tasks/R05-managed-shared-memory-lifecycle-adapter-contract.md)  
**Dependency wave:** 17 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: R2 JVM adapter, JVM port, native SDK. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Wire registered heap regions and telemetry, pressure notifications, MemorySegment or compatible owned buffer wrapper, native object proxy and CompletableFuture completion bridge
2. runtime creates java.lang.Object-derived wrappers and controls write barriers/safepoints
3. use scoped JNI/FFM handles


## Acceptance tests and evidence

- [ ] Java fixture reads transferred buffer, receives async completion, local GC releases process interest.
- [ ] owner crash and revoked proxy handled.
- [ ] no native pointer used as object identity.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** R13.


# R13 — Cross-runtime interoperability end-to-end

**Work package:** Managed runtime and GC integration  
**Prerequisites:** [R10 — .NET runtime integration and managed API bindings](tasks/R10-net-runtime-integration-and-managed-api-bindings.md), [R12 — JVM runtime integration and managed API bindings](tasks/R12-jvm-runtime-integration-and-managed-api-bindings.md), [T07 — Opaque exported object proxies](tasks/T07-opaque-exported-object-proxies.md), [T05 — Reusable transition stub generation and cache](tasks/T05-reusable-transition-stub-generation-and-cache.md), [H06 — Secure reclamation and quarantine](tasks/H06-secure-reclamation-and-quarantine.md)  
**Dependency wave:** 18 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: CLR/JVM/native R2 test services, IPC and RIE. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Implement tests for scalar/record/string copy and marshal, exclusive buffer move, read-only share, callback and proxy
2. compare copy vs blit vs move and generated stub overhead
3. reject strong cycles, validate weak custody and provider crash
4. runtime semantics stay local


## Acceptance tests and evidence

- [ ] CLR-to-JVM and reverse fixtures pass with payload checks.
- [ ] permissions and cycle denial verified.
- [ ] benchmark includes mapping/scheduling costs.
- [ ] no unsupported performance guarantee.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** R14, X06.


# R14 — Managed R2 driver pilot

**Work package:** Managed runtime and GC integration  
**Prerequisites:** [D05 — R2 isolated driver and subsystem hosting](tasks/D05-r2-isolated-driver-and-subsystem-hosting.md), [R13 — Cross-runtime interoperability end-to-end](tasks/R13-cross-runtime-interoperability-end-to-end.md)  
**Dependency wave:** 19 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: R2 driver host, runtime adapters, driver ABI. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Choose a mock device or read-only virtual filesystem service, implement driver interface in one managed runtime
2. use IPC/async completion and authorized buffers, no hard IRQ execution in managed code
3. test GC under device workload
4. defer physical DMA until isolation validated


## Acceptance tests and evidence

- [ ] Managed driver loads/queries/suspends/unloads, GC does not block hard IRQ, process crash revokes resources.
- [ ] unauthorized hardware access denied.
- [ ] no R0 managed driver claim.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** No direct dependent task in this pack..


---

# Workstream: Compatibility and future architecture work


# X01 — Windows compatibility subsystem groundwork

**Work package:** Compatibility and future architecture work  
**Prerequisites:** [U05 — Kernel syscall service registration and ABI table](tasks/U05-kernel-syscall-service-registration-and-abi-table.md), [L05 — Native executable process launch](tasks/L05-native-executable-process-launch.md), [T04 — Typed IPC and native typed service calls](tasks/T04-typed-ipc-and-native-typed-service-calls.md)  
**Dependency wave:** 15 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: R2 Windows subsystem, native loader, syscall ABI. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Define explicit supported Windows ABI/personality and signed/authorized subsystem provider
2. map small selected API subset to native typed services using safe ABI decoding
3. keep PE format separate from Windows API behavior
4. unsupported syscalls fail
5. do not claim Windows binary compatibility from PE loading


## Acceptance tests and evidence

- [ ] One controlled fixture invokes supported calls, unknown calls and wrong ABI denied.
- [ ] caller identity cannot be spoofed.
- [ ] compatibility status/error mappings documented.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** No direct dependent task in this pack..


# X02 — Linux compatibility subsystem groundwork

**Work package:** Compatibility and future architecture work  
**Prerequisites:** [U05 — Kernel syscall service registration and ABI table](tasks/U05-kernel-syscall-service-registration-and-abi-table.md), [L05 — Native executable process launch](tasks/L05-native-executable-process-launch.md), [T04 — Typed IPC and native typed service calls](tasks/T04-typed-ipc-and-native-typed-service-calls.md)  
**Dependency wave:** 15 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: R2 Linux subsystem, ELF loader, syscall ABI. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Define selected Linux architecture syscall ABI and initial read/write/exit/clock/VM subset through native services
2. handle architecture-specific registers, error returns and pointer widths
3. no arbitrary passthrough or elevated compatibility trust
4. document unsupported ELF dependencies


## Acceptance tests and evidence

- [ ] Controlled native-architecture ELF fixture runs subset, unsupported calls fail, cross-ABI numbers cannot route incorrectly.
- [ ] no broad Linux compatibility claim.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** No direct dependent task in this pack..


# X03 — 32-bit compatibility feasibility and gating

**Work package:** Compatibility and future architecture work  
**Prerequisites:** [U05 — Kernel syscall service registration and ABI table](tasks/U05-kernel-syscall-service-registration-and-abi-table.md), [L05 — Native executable process launch](tasks/L05-native-executable-process-launch.md), [D01 — Driver ABI and privilege domain specification](tasks/D01-driver-abi-and-privilege-domain-specification.md)  
**Dependency wave:** 11 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: x64 compatibility mode and future architecture backends, loader, ABI dispatcher. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Specify supported architecture pairs, 32-bit register/pointer/structure handling and address bounds
2. on x64 prototype isolated 32-bit user image only after validated compatibility entry/return
3. ARM64/RISC-V64 support conditional on hardware/toolchain or separately approved emulation
4. R0/R1 remain required native 64-bit


## Acceptance tests and evidence

- [ ] Unsupported 32-bit images rejected.
- [ ] supported fixture proves pointer and return validation.
- [ ] no 32-bit privileged module accepted.
- [ ] no foreign CPU emulation claim.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** No direct dependent task in this pack..


# X04 — Future WebAssembly adapter feasibility

**Work package:** Compatibility and future architecture work  
**Prerequisites:** [T04 — Typed IPC and native typed service calls](tasks/T04-typed-ipc-and-native-typed-service-calls.md), [R01 — Runtime registry and trusted process attributes](tasks/R01-runtime-registry-and-trusted-process-attributes.md), [M06 — Executable publication and instruction cache sync](tasks/M06-executable-publication-and-instruction-cache-sync.md)  
**Dependency wave:** 15 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: R2 WASM runtime subsystem, typed ABI. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Choose pinned runtime/engine and license, design sandboxed host imports bound to capabilities, use explicit linear-memory bounds and typed buffers
2. initially interpreter-only
3. reuse canonical type contracts, no unrestricted native code


## Acceptance tests and evidence

- [ ] Mock or real WASM host test reports exact supported level.
- [ ] out-of-bounds and forbidden host import denied.
- [ ] JIT gated separately.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** No direct dependent task in this pack..


# X05 — RISC-V64 architecture implementation planning gate

**Work package:** Compatibility and future architecture work  
**Prerequisites:** [P07 — Legacy x86 scope and RISC-V64 bootstrap plan](tasks/P07-legacy-x86-scope-and-risc-v64-bootstrap-plan.md), [U07 — ARM64 user mode and syscall entry](tasks/U07-arm64-user-mode-and-syscall-entry.md), [P06 — ARM64 SMP and TLB backend](tasks/P06-arm64-smp-and-tlb-backend.md)  
**Dependency wave:** 10 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: Architecture, boot/toolchain docs. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. After x64/ARM64 stable, split actual RISC-V64 implementation into boot/toolchain, trap/interrupt/timer, VM, context switch, user entry/syscall, SMP and DMA/cache tasks
2. define SBI/firmware and supported paging modes
3. request owner approval for target board/emulator before implementing
4. do not reuse x64 assumptions


## Acceptance tests and evidence

- [ ] Detailed target-specific task breakdown and build/boot feasibility evidence.
- [ ] unsupported paths remain explicit.
- [ ] no RISC-V runtime support claim.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** No direct dependent task in this pack..


# X06 — Optional restricted managed privileged runtime research

**Work package:** Compatibility and future architecture work  
**Prerequisites:** [R13 — Cross-runtime interoperability end-to-end](tasks/R13-cross-runtime-interoperability-end-to-end.md), [D05 — R2 isolated driver and subsystem hosting](tasks/D05-r2-isolated-driver-and-subsystem-hosting.md)  
**Dependency wave:** 19 (earliest possible; not a calendar estimate)  
**Status:** NOT STARTED / PROPOSED — verify current checkout before implementation.  
**Read first:** [Agent contract](AGENT-CONTRACT.md) · [Baseline](BASELINE.md) · [Implementation contracts](IMPLEMENTATION-CONTRACTS.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: docs only; R0/R1 interfaces. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Assess AOT-only verified subset, runtime/GC restrictions, no allocation/blocking in IRQ, no dynamic reflection/JIT in privilege, native interop policy and isolation failure modes
2. compare against R2 driver approach
3. require explicit separate architecture approval, do not port general CLR/JVM into R0


## Acceptance tests and evidence

- [ ] Written threat model and measurable acceptance gates.
- [ ] default remains R2 managed execution.
- [ ] no privileged managed runtime enabled.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Stop conditions and handoff

If an input contract, capability, backend or prerequisite is missing, do not invent it: report the blocking task ID and evidence. If a test cannot be executed, leave the task IMPLEMENTED-UNVALIDATED or BLOCKED rather than claiming completion. Do not expose new privileged entry points before validation. Review all new error paths for rollback or explicit quarantine. Do not push without explicit instruction.

**Direct dependent tasks:** No direct dependent task in this pack..
