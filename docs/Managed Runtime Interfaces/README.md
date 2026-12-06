# MyOSProj — Remaining implementation work packages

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
