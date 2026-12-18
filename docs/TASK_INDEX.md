# Master task index

Pinned baseline `91232f6cdc160c54bfc637d217c10fdc7fe4d409`. 193 assigned tasks; the KR25 planning-only document is not an assignment. Each row is one task; complete prerequisites before implementation. The manifest is authoritative for prerequisites, architecture scope, required architectures, per-architecture status, parity notes, related tasks and gaps; a backend status does not imply its shared checkpoint passed. Prerequisites are strict `VERIFIED` task gates unless an existing edge has an explicit, architecture- and capability-scoped evidence gate. Passing implementation gates never enables production activation.

The six approved synthetic GIC packages were assigned I14-I19 because I11-I13 are already canonical GICv5, LPI/ITS and virtual-delivery tasks. These task links track SER07/I10 verification only and do not add prerequisite edges to either existing task.

**Immediate development priority:** SER01–SER06 and the shared `serial_phase1` gate are verified on x64 and ARM64. Continue with the next tasks only through their manifest prerequisites; Phase 2 interrupt reception and later console/user-service work remain separately gated.

## Execution order

| Wave | Task | Prerequisites | Status |
|---:|---|---|---|
| 1 | [B01 — Restore reproducible build matrix](Tasks/B01-restore-reproducible-build-matrix.md) | — | Verified (Win32 blocker recorded; ARM64 Release verified) |
| 2 | [B02 — Automate kernel regression captures](Tasks/B02-automate-kernel-regression-captures.md) | B01 | Verified |
| 2 | [B03 — Fix ARM64 EFI build and boot baseline](Tasks/B03-fix-arm64-efi-build-and-boot-baseline.md) | B01 | Verified (ARM64 VMM, context, cooperative scheduler, process and filesystem diagnostics pass in QemuRunner) |
| 2 | [B04 — Audit boot handoff and optional resources](Tasks/B04-audit-boot-handoff-and-optional-resources.md) | B01 | Verified (ARM64 no-framebuffer and framebuffer boots; x64 regression PASS) |
| 2 | [B05 — Freestanding CRT and dependency audit](Tasks/B05-freestanding-crt-and-dependency-audit.md) | B01 | VERIFIED (x64 `max`: 90 PASS/1 unsupported SKIP; `qemu64`: 87 PASS/4 unsupported SKIPs; ARM64 Debug: 25 PASS/0 SKIP) |
| 2 | [L01 — Common executable image contract](Tasks/L01-common-executable-image-contract.md) | B01 | Verification required |
| 2 | [M01 — Virtual address range reservation](Tasks/M01-virtual-address-range-reservation.md) | B01 | Verified (x64/ARM64 builds and runtime acceptance) |
| 2 | [O01 — Common kernel status and compact ABI definitions](Tasks/O01-common-kernel-status-and-compact-abi-definitions.md) | B01 | Verification required |
| 3 | [B06 — Abstract virtual machine runner backend](Tasks/B06-abstract-virtual-machine-runner-backend.md) | B02 | Verification required |
| 3 | [B09 — Automate ARM64 kernel regression captures](Tasks/B09-automate-arm64-kernel-regression-captures.md) | B02, B03, B04 | Verified (ARM64 GICv3 baseline/no-framebuffer: 38/37 PASS; x64 max/qemu64 regressions PASS) |
| 3 | [F01 — Deterministic disk image and AHCI read validation](Tasks/F01-deterministic-disk-image-and-ahci-read-validation.md) | B02 | VERIFIED (x64 AHCI and ARM64 VirtIO read-only fixture; current-source runtime evidence) |
| 3 | [I01 — Exception and interrupt source catalogue](Tasks/I01-exception-and-interrupt-source-catalogue.md) | B02 | Verified (x64 suite pass; fail-stop path source-reviewed) |
| 3 | [L02 — PE32 and PE32+ image validation](Tasks/L02-pe32-and-pe32-image-validation.md) | L01 | Verify |
| 3 | [L03 — ELF32 and ELF64 image validation](Tasks/L03-elf32-and-elf64-image-validation.md) | L01 | Verify |
| 3 | [L08 — MyOS ABI metadata and toolchain probes](Tasks/L08-myos-abi-metadata-and-toolchain-probes.md) | L01 | Verify |
| 3 | [M02 — Commit, decommit and protection changes](Tasks/M02-commit-decommit-and-protection-changes.md) | M01 | Verified (x64/ARM64 Debug/Release and runtime acceptance; SMP TLB follow-up: P04/P06) |
| 3 | [M03 — Guarded kernel stacks](Tasks/M03-guarded-kernel-stacks.md) | M01 | VERIFIED (common x64/ARM64 thread-stack acceptance; `guarded_stacks` gate closed with I05/M08/M09) |
| 3 | [S01 — Persistent kernel idle and worker execution](Tasks/S01-persistent-kernel-idle-and-worker-execution.md) | B02 | Verified (x64/ARM64 builds and persistent-execution regressions; see task evidence) |
| 4 | [B07 — Add VirtualBox x64 runner backend](Tasks/B07-add-virtualbox-x64-runner-backend.md) | B06 | Verify |
| 4 | [B08 — Produce reusable deterministic VM disk images](Tasks/B08-produce-reusable-deterministic-vm-disk-images.md) | B04, F01 | Verify |
| 4 | [D01 — Driver ABI and privilege domain specification](Tasks/D01-driver-abi-and-privilege-domain-specification.md) | L08 | Verify |
| 4 | [F02 — Partition parser and block-cache adversarial tests](Tasks/F02-partition-parser-and-block-cache-adversarial-tests.md) | F01 | VERIFIED (shared parser/cache diagnostics; x64/ARM64 builds and runtime PASS) |
| 4 | [I03 — NMI and fatal exception diagnostics](Tasks/I03-nmi-and-fatal-exception-diagnostics.md) | I01, B02 | Verify |
| 4 | [I05 — ARM64 exception entry and GIC](Tasks/I05-arm64-exception-entry-and-gic.md) | B03, I01, M03 | VERIFIED (GICv2/v3 selection, exception-frame preservation/resume, timer IRQ/preemption, guarded BSP stack and isolated guard-fault acceptance PASS) |
| 4 | [I06 — Execution-context tracking and dispatch rules](Tasks/I06-execution-context-tracking-and-dispatch-rules.md) | I01 | VERIFIED (x64/ARM64 builds and runtime; shared context and dispatch diagnostics pass) |
| 4 | [L04 — Common image mapper and relocations](Tasks/L04-common-image-mapper-and-relocations.md) | L02, L03, M02 | Verify |
| 4 | [M05 — Refcounted physical backing for shared mappings](Tasks/M05-refcounted-physical-backing-for-shared-mappings.md) | M02 | Verify |
| 4 | [M07 — Remove identity-map lifetime assumptions](Tasks/M07-remove-identity-map-lifetime-assumptions.md) | M02 | Verify |
| 4 | [M08 — Migrate BSP RSP0 and IST stacks](Tasks/M08-migrate-bsp-rsp0-and-ist-stacks.md) | M03 | VERIFIED (x64 build/runtime) |
| 4 | [M09 — Move scheduler dispatcher onto a guarded stack](Tasks/M09-move-scheduler-dispatcher-onto-a-guarded-stack.md) | M03, S01 | VERIFIED (x64/ARM64 builds and runtime) |
| 4 | [P07 — Legacy x86 scope and RISC-V64 bootstrap plan](Tasks/P07-legacy-x86-scope-and-risc-v64-bootstrap-plan.md) | B01, I01 | Verify |
| 4 | [S02 — Timed wait hardening and common time conversions](Tasks/S02-timed-wait-hardening-and-common-time-conversions.md) | S01 | VERIFIED (x64/ARM64 Debug/Release; x64 max/qemu64 and ARM64 GICv2/v3 repeated runtime; see task evidence) |
| 4 | [S04 — Kernel work queues](Tasks/S04-kernel-work-queues.md) | S01 | VERIFIED (x64/ARM64 Debug/Release and repeated runtime acceptance; see task evidence) |
| 5 | [D07 — Parse and validate driver manifests](Tasks/D07-parse-and-validate-driver-manifests.md) | D01 | Verify |
| 5 | [D08 — Logical rings and principal identity](Tasks/D08-logical-rings-and-principal-identity.md) | D01, O01 | Verify |
| 5 | [F03 — FAT12/16/32 read validation](Tasks/F03-fat12-16-32-read-validation.md) | F02 | Verify |
| 5 | [F04 — exFAT read validation and hardening](Tasks/F04-exfat-read-validation-and-hardening.md) | F02 | Verify |
| 5 | [F05 — Ext2 and clean Ext3 validation](Tasks/F05-ext2-and-clean-ext3-validation.md) | F02 | Verify |
| 5 | [F11 — DMA timeout recovery and device quiescence](Tasks/F11-dma-timeout-recovery-and-device-quiescence.md) | F01, S04 | Verify |
| 5 | [I07 — Split exception dispatch from interrupt dispatch on x64](Tasks/I07-split-exception-dispatch-from-interrupt-dispatch-on-x64.md) | I01, I06, I05 | VERIFIED (current-source x64/ARM64 builds and runtime) |
| 5 | [L06 — PE imports/exports and ELF dynamic linking](Tasks/L06-pe-imports-exports-and-elf-dynamic-linking.md) | L04 | Verify |
| 5 | [M06 — Executable publication and instruction cache sync](Tasks/M06-executable-publication-and-instruction-cache-sync.md) | M05 | Verify |
| 5 | [S03 — Bounded deadline manager](Tasks/S03-bounded-deadline-manager.md) | S02 | Verify |
| 5 | [S05 — User thread and scheduler context model](Tasks/S05-user-thread-and-scheduler-context-model.md) | M03, S02 | VERIFIED (x64/ARM64 builds and current-source runtime validate process-owned prepared-context retention and rollback; user entry remains gated by U03) |
| 5 | [S07 — ARM64 scheduler runtime validation](Tasks/S07-arm64-scheduler-runtime-validation.md) | S02, I05 | PARTIAL / VERIFICATION_REQUIRED (current repeated tests pass; historical exception findings unresolved) |
| 5 | [S09 — Independent wall clock service](Tasks/S09-independent-wall-clock-service.md) | S02 | Verify |
| 5 | [S10 — Repair intermittent x64 timer-preemption regression](Tasks/S10-repair-intermittent-x64-timer-preemption.md) | S01, M09 | VERIFIED (x64 Debug/Release; 10 qemu64 and 5 max captures pass) |
| 5 | [SER01 — Common serial receive contract](Tasks/SER01-common-serial-receive-contract.md) | B04, I06 | VERIFIED (x64/ARM64 Debug/Release; API contract only, no receive runtime claim) |
| 6 | [D10 — Reserve kernel core resources](Tasks/D10-reserve-kernel-core-resources.md) | D08, I07 | Verify |
| 6 | [F06 — Ext4 extent and feature coverage](Tasks/F06-ext4-extent-and-feature-coverage.md) | F05 | Verify |
| 6 | [F09 — VFS mount, handle and path lifetime](Tasks/F09-vfs-mount-handle-and-path-lifetime.md) | F03, F04, F05 | Verify |
| 6 | [I02 — Source-aware IRQ acknowledgment](Tasks/I02-source-aware-irq-acknowledgment.md) | I01, I06, I07 | VERIFIED (x64 max/qemu64 x3 each; ARM64 GICv2/v3 baseline/no-framebuffer PASS; see task evidence) |
| 6 | [M04 — Safe user memory copy primitives](Tasks/M04-safe-user-memory-copy-primitives.md) | M02, M03, I07 | Verify |
| 6 | [S06 — Process exit and fault cleanup state machine](Tasks/S06-process-exit-and-fault-cleanup-state-machine.md) | S04, S05 | Verify |
| 6 | [S08 — Scheduler scale and waitable thread joins](Tasks/S08-scheduler-scale-and-waitable-thread-joins.md) | S05 | Verify |
| 6 | [SER02 — x64 polling serial reception](Tasks/SER02-x64-polling-serial-reception.md) | SER01 | VERIFIED (x64 Debug/Release, max/qemu64, raw LSR error decoding and scripted bidirectional input; see task evidence) |
| 6 | [SER03 — ARM64 polling serial reception](Tasks/SER03-arm64-polling-serial-reception.md) | SER01 | VERIFIED (ARM64 Debug/Release, GICv2/v3 baseline/no-framebuffer, PL011 error/discovery checks and scripted bidirectional input; see task evidence) |
| 6 | [SER04 — Common serial receive ring buffer](Tasks/SER04-common-serial-receive-buffer.md) | SER01 | VERIFIED (x64/ARM64 Debug+Release; x64 max/qemu64 and ARM64 GICv2/v3 profiles pass) |
| 6 | [SER05 — QemuRunner interactive serial input](Tasks/SER05-qemurunner-interactive-serial-input.md) | B02, B09 | VERIFIED (x64/ARM64 scripted stdio echo and noninteractive regressions pass; see task evidence) |
| 7 | [F07 — Ext4 indexed directories and metadata checksums](Tasks/F07-ext4-indexed-directories-and-metadata-checksums.md) | F06 | Verify |
| 7 | [F13 — Writable filesystem and storage policy](Tasks/F13-writable-filesystem-and-storage-policy.md) | F09, F11 | Verify |
| 7 | [O02 — Kernel object and handle manager](Tasks/O02-kernel-object-and-handle-manager.md) | O01, S06 | Verify |
| 7 | [P01 — x64 CPU discovery and per-CPU state](Tasks/P01-x64-cpu-discovery-and-per-cpu-state.md) | I02, S05 | Verify |
| 7 | [S11 — Repair and verify x64 extended-state preservation](Tasks/S11-repair-and-verify-x64-extended-state-preservation.md) | I02, I07, M09, S02, S10 | VERIFIED (x64 Debug/Release; 10 qemu64 and 10 max captures pass; ARM64 ABI audit) |
| 7 | [SER06 — Persistent serial service and blocking reads](Tasks/SER06-persistent-serial-service-and-blocking-reads.md) | SER02, SER03, SER04, S01, S02 | VERIFIED (x64/ARM64 Debug/Release, x64 max/qemu64, ARM64 GICv2/v3 baseline/no-framebuffer, and bidirectional Stdio captures; see task evidence) |
| 7 | [U01 — Prepare x64 trusted user entry frames](Tasks/U01-prepare-x64-trusted-user-entry-frames.md) | M03, S05, M08, I07, M04 | Verify |
| 7 | [X07 — x86 legacy trap and native compatibility groundwork](Tasks/X07-x86-legacy-trap-and-native-compatibility-groundwork.md) | I07, I02, P07 | Verify |
| 8 | [F08 — Ext journal recovery design and read-only replay](Tasks/F08-ext-journal-recovery-design-and-read-only-replay.md) | F07 | Verify |
| 8 | [F14 — First FAT32 write transaction and flush path](Tasks/F14-first-fat32-write-transaction-and-flush-path.md) | F13, F03, F11 | Verify |
| 8 | [O03 — Wrap native threads, events and processes as typed objects](Tasks/O03-wrap-native-threads-events-and-processes-as-typed-objects.md) | O02, S08 | Verify |
| 8 | [O04 — Asynchronous operation objects and completion queues](Tasks/O04-asynchronous-operation-objects-and-completion-queues.md) | O02, S03, S04 | Verify |
| 8 | [O05 — Capability enforcement for resource objects](Tasks/O05-capability-enforcement-for-resource-objects.md) | O02 | Verify |
| 8 | [P02 — x64 AP startup and per-CPU interrupt resources](Tasks/P02-x64-ap-startup-and-per-cpu-interrupt-resources.md) | P01, M03, M08, I06 | Verify |
| 8 | [P09 — Common processor inventory and topology](Tasks/P09-common-processor-inventory-and-topology.md) | P01 | Proposed / not assigned |
| 8 | [I09 — ARM GIC revision and capability coverage audit](Tasks/I09-arm-gic-revision-and-capability-coverage-audit.md) | I02, I05 | VERIFIED (ARM64 design-only; implementation gaps tracked by I10-I13) |
| 8 | [SER10 — Common console provider and session contract](Tasks/SER10-common-console-provider-and-session-contract.md) | SER06 | Not started |
| 8 | [T01 — System type registry](Tasks/T01-system-type-registry.md) | O01, O02 | Verify |
| 8 | [U02 — Recoverable user exceptions](Tasks/U02-recoverable-user-exceptions.md) | U01, S06 | Verify |
| 9 | [C01 — IPC endpoint and bounded message queues](Tasks/C01-ipc-endpoint-and-bounded-message-queues.md) | O02, O04, O05 | Verify |
| 9 | [D09 — Unify capability and ring policy](Tasks/D09-unify-capability-and-ring-policy.md) | D08, O05 | Verify |
| 9 | [H01 — Opaque shared memory object descriptor](Tasks/H01-opaque-shared-memory-object-descriptor.md) | M05, O02, O05 | Verify |
| 9 | [P08 — IPI transport and core cross-CPU operations](Tasks/P08-ipi-transport-and-core-cross-cpu-operations.md) | P02, I02 | Verify |
| 9 | [T02 — Versioned typed value and interface contract](Tasks/T02-versioned-typed-value-and-interface-contract.md) | T01 | Verify |
| 9 | [U03 — First isolated x64 user program](Tasks/U03-first-isolated-x64-user-program.md) | U01, U02, M04 | Verify |
| 9 | [I10 — GICv3.1 and GICv4 physical interrupt capability support](Tasks/I10-gicv31-gicv4-physical-interrupt-capability-support.md) | I02, I05, I09 | VERIFICATION_REQUIRED (current-source matrix, self-SGI, timer PPI and PL011 SPI delivery pass; live EPPI/ESPI remains platform-blocked) |
| 9 | [I11 — GICv5 backend separation and firmware plan](Tasks/I11-gicv5-backend-separation-and-firmware-plan.md) | I09 | Not started |
| 9 | [SER11 — Terminal decoding and line editing](Tasks/SER11-terminal-decoding-and-line-editing.md) | SER10 | Not started |
| 9 | [SER12 — Capability-controlled console access](Tasks/SER12-capability-controlled-console-access.md) | SER10 | Not started |
| 10 | [D11 — Signed image trust policy](Tasks/D11-signed-image-trust-policy.md) | D07, D09, L02, L03 | Verify |
| 10 | [D12 — Driver registry and execution references](Tasks/D12-driver-registry-and-execution-references.md) | D07, D09, D10, O02 | Verify |
| 10 | [H02 — Unique process participant and reverse index](Tasks/H02-unique-process-participant-and-reverse-index.md) | H01 | Verify |
| 10 | [O06 — Capability delegation and revocation audit](Tasks/O06-capability-delegation-and-revocation-audit.md) | D09, O05 | Verify |
| 10 | [P04 — SMP TLB shootdown and address-space quiescence](Tasks/P04-smp-tlb-shootdown-and-address-space-quiescence.md) | P02, M02, P08 | Verify |
| 10 | [T03 — Blittability and bounded conversion plans](Tasks/T03-blittability-and-bounded-conversion-plans.md) | T02, M04 | Verify |
| 10 | [T06 — Managed system object factory protocol](Tasks/T06-managed-system-object-factory-protocol.md) | T02, O03, O04 | Verify |
| 10 | [U08 — Trusted syscall context and ABI decoder](Tasks/U08-trusted-syscall-context-and-abi-decoder.md) | U03, M04, I06 | Verify |
| 10 | [SER13 — Bounded kernel command dispatcher](Tasks/SER13-bounded-kernel-command-dispatcher.md) | SER11, SER12 | Not started |
| 10 | [I12 — ARM64 GIC LPI and ITS delivery](Tasks/I12-arm64-gic-lpi-and-its-delivery.md) | I02, I09, I10 | Not started |
| 10 | [I13 — ARM64 GIC virtual interrupt delivery](Tasks/I13-arm64-gic-virtual-interrupt-delivery.md) | I05, I09, I10 | Not started |
| 10 | [I14 — Portable GIC register-access seam](Tasks/I14-portable-gic-register-access-seam.md) | I10 | Not started; I10 implementation capability gate only |
| 10 | [SER07 — Core external interrupt routing](Tasks/SER07-core-external-interrupt-routing.md) | I02, I05, I10 | Verification required; x64/ARM64 implementation and partial runtime evidence recorded, activation disabled |
| 11 | [D13 — Dependency graph and interface broker](Tasks/D13-dependency-graph-and-interface-broker.md) | D12 | Verify |
| 11 | [D14 — Device registry and resource assignment](Tasks/D14-device-registry-and-resource-assignment.md) | D09, D12, F01 | Verify |
| 11 | [H03 — Map, borrow and revoke shared memory](Tasks/H03-map-borrow-and-revoke-shared-memory.md) | H02, M05, O05 | Verify |
| 11 | [H08 — Conservative cross-runtime strong ownership cycle checks](Tasks/H08-conservative-cross-runtime-strong-ownership-cycle-checks.md) | H02, O05 | Verify |
| 11 | [P03 — SMP scheduler and lock audit](Tasks/P03-smp-scheduler-and-lock-audit.md) | P02, S08, P04, P08, M09 | Verify |
| 11 | [T05 — Reusable transition stub generation and cache](Tasks/T05-reusable-transition-stub-generation-and-cache.md) | T03, M06 | Verify |
| 11 | [U04 — Secure native x64 syscall entry](Tasks/U04-secure-native-x64-syscall-entry.md) | U03, M04, U08 | Verify |
| 11 | [U07 — ARM64 user mode and syscall entry](Tasks/U07-arm64-user-mode-and-syscall-entry.md) | B03, I05, S07, U03, I06, U08 | Verify |
| 11 | [SER08 — x64 interrupt-driven serial reception](Tasks/SER08-x64-interrupt-driven-serial-reception.md) | SER06, SER07 | Not started |
| 11 | [SER09 — ARM64 interrupt-driven serial reception](Tasks/SER09-arm64-interrupt-driven-serial-reception.md) | SER06, SER07 | Not started |
| 11 | [I15 — Synthetic GIC register model](Tasks/I15-synthetic-gic-register-model.md) | I14 | Not started |
| 12 | [C03 — Transition provenance and callback/deadlock control](Tasks/C03-transition-provenance-and-callback-deadlock-control.md) | C01, H08 | Verify |
| 12 | [D02 — Static module registry and service table](Tasks/D02-static-module-registry-and-service-table.md) | D01, O02, D12, D13 | Verify |
| 12 | [H04 — Owner exit and explicit release recovery](Tasks/H04-owner-exit-and-explicit-release-recovery.md) | H03, S06 | Verify |
| 12 | [H07 — Exclusive buffer ownership transfer](Tasks/H07-exclusive-buffer-ownership-transfer.md) | H03, O04 | Verify |
| 12 | [I08 — Resource-owned IRQ registration and PCI routing](Tasks/I08-resource-owned-irq-registration-and-pci-routing.md) | I02, D10, D14, SER07 | Verify |
| 12 | [L05 — Native executable process launch](Tasks/L05-native-executable-process-launch.md) | L04, U03, S06, U07 | Verify |
| 12 | [P06 — ARM64 SMP and TLB backend](Tasks/P06-arm64-smp-and-tlb-backend.md) | B03, I05, S07, P03, P04, P09 | Verify |
| 12 | [U05 — Kernel syscall service registration and ABI table](Tasks/U05-kernel-syscall-service-registration-and-abi-table.md) | U04, D10, U07 | Verify |
| 12 | [SER14 — Headless kernel console integration](Tasks/SER14-headless-kernel-console-integration.md) | SER08, SER09, SER10, SER11, SER12, SER13 | Not started |
| 12 | [I16 — GIC capability and range conformance](Tasks/I16-gic-capability-and-range-conformance.md) | I14, I15 | Not started |
| 12 | [I17 — GIC configuration and state conformance](Tasks/I17-gic-configuration-and-state-conformance.md) | I14, I15 | Not started |
| 12 | [I18 — GIC acknowledgment and lifecycle conformance](Tasks/I18-gic-acknowledgment-and-lifecycle-conformance.md) | I14, I15 | Not started |
| 13 | [C02 — IPC copy, borrow, share and move attachments](Tasks/C02-ipc-copy-borrow-share-and-move-attachments.md) | C01, H07 | Verify |
| 13 | [D03 — Trusted dynamic module loading](Tasks/D03-trusted-dynamic-module-loading.md) | D02, L04, F09, D11, D13 | Verify |
| 13 | [D16 — Migrate built-in storage and device drivers](Tasks/D16-migrate-built-in-storage-and-device-drivers.md) | D02, D14, F09 | Verify |
| 13 | [F10 — Capability-gated VFS syscalls](Tasks/F10-capability-gated-vfs-syscalls.md) | F09, O02, O05, U05 | Verify |
| 13 | [F12 — DMA scatter/gather and IOMMU groundwork](Tasks/F12-dma-scatter-gather-and-iommu-groundwork.md) | F11, P04, D14, I08 | Verify |
| 13 | [H05 — Bounded kernel custodianship](Tasks/H05-bounded-kernel-custodianship.md) | H04, O04, S03, S04 | Verify |
| 13 | [I04 — Interrupt module lifetime and deferred dispatch](Tasks/I04-interrupt-module-lifetime-and-deferred-dispatch.md) | I01, I08, S04 | Verify |
| 13 | [U06 — Process/thread/memory/event native syscalls](Tasks/U06-process-thread-memory-event-native-syscalls.md) | U05, O03, O05, O06 | Verify |
| 13 | [X03 — 32-bit compatibility feasibility and gating](Tasks/X03-32-bit-compatibility-feasibility-and-gating.md) | U05, L05, D01, U08 | Verify |
| 13 | [X05 — RISC-V64 architecture implementation planning gate](Tasks/X05-risc-v64-architecture-implementation-planning-gate.md) | P07, U07, P06 | Verify |
| 13 | [L07 — TLS, CRT and unwind contract](Tasks/L07-tls-crt-and-unwind-contract.md) | L05, L06 | Verify |
| 13 | [P05 — SMP time and preemption validation](Tasks/P05-smp-time-and-preemption-validation.md) | P03, P04, P06 | Verify |
| 13 | [Z05 — Full native x86 execution](Tasks/Z05-full-native-x86-execution.md) | X07, U04, L05 | Planning gate |
| 13 | [SER15 — PS/2 keyboard console provider](Tasks/SER15-ps2-keyboard-console-provider.md) | SER14, I08, D14 | Not started |
| 13 | [I19 — Cross-architecture synthetic GIC integration](Tasks/I19-cross-architecture-synthetic-gic-integration.md) | I16, I17, I18 | Not started |
| 14 | [Z02 — ARM64 multicore execution](Tasks/Z02-arm64-multicore-execution.md) | P06, U07, P05 | Planning gate |
| 14 | [C04 — Runtime notification and subscription delivery](Tasks/C04-runtime-notification-and-subscription-delivery.md) | C01, O04, I04 | Verify |
| 14 | [D04 — Driver lifecycle quiescence and update](Tasks/D04-driver-lifecycle-quiescence-and-update.md) | D02, S04, D03 | Verify |
| 14 | [D06 — Loadable exception, interrupt and syscall policy modules](Tasks/D06-loadable-exception-interrupt-and-syscall-policy-modules.md) | D02, I04, U05, D10, D12 | Verify |
| 14 | [D17 — Driver packaging and boot module discovery](Tasks/D17-driver-packaging-and-boot-module-discovery.md) | D03, B04 | Verify |
| 14 | [H06 — Secure reclamation and quarantine](Tasks/H06-secure-reclamation-and-quarantine.md) | H05, F11 | Verify |
| 14 | [O09 — Threat model and gate stronger privileged-driver isolation](Tasks/O09-threat-model-and-gate-stronger-privileged-driver-isolation.md) | D10, F12, D16 | Verify |
| 14 | [T04 — Typed IPC and native typed service calls](Tasks/T04-typed-ipc-and-native-typed-service-calls.md) | T03, C02, C03, U06 | Verify |
| 14 | [U09 — Native memory, handles and shared-memory services](Tasks/U09-native-memory-handles-and-shared-memory-services.md) | U05, O05, H03, U06 | Verify |
| 14 | [X08 — RISC-V64 architecture enablement plan and first backend](Tasks/X08-risc-v64-architecture-enablement-plan-and-first-backend.md) | X05, I02 | Verify |
| 14 | [Z01 — Demand paging and copy-on-write](Tasks/Z01-demand-paging-and-copy-on-write.md) | M04, L05, U02, P04, F10 | Planning gate |
| 14 | [Z04 — Architecture controller variants and CPU hotplug](Tasks/Z04-architecture-controller-variants-and-cpu-hotplug.md) | P05, I05, F12 | Planning gate |
| 14 | [SER16 — Protected user-mode console service](Tasks/SER16-protected-user-mode-console-service.md) | SER12, O02, O05, U03, U05, U06, U07, L05 | Not started |
| 15 | [D05 — R2 isolated driver and subsystem hosting](Tasks/D05-r2-isolated-driver-and-subsystem-hosting.md) | D03, D04, U06, C02, L05, D13 | Verify |
| 15 | [D15 — Authorised syscall filters and redirection](Tasks/D15-authorised-syscall-filters-and-redirection.md) | U05, D09, D06, C03 | Verify |
| 15 | [D18 — On-demand service activation](Tasks/D18-on-demand-service-activation.md) | D03, D04, D06, U05 | Verify |
| 15 | [R01 — Runtime registry and trusted process attributes](Tasks/R01-runtime-registry-and-trusted-process-attributes.md) | O05, C04, T01 | Verify |
| 15 | [T07 — Opaque exported object proxies](Tasks/T07-opaque-exported-object-proxies.md) | T04, H08 | Verify |
| 15 | [T08 — Binding/IDL generator](Tasks/T08-binding-idl-generator.md) | T02, T04 | Verify |
| 15 | [U10 — Synchronization, timers and IPC syscall services](Tasks/U10-synchronization-timers-and-ipc-syscall-services.md) | U05, C02, U09, O04 | Verify |
| 15 | [U11 — Native security, device and module administration services](Tasks/U11-native-security-device-and-module-administration-services.md) | U05, D09, D04, D14, O05 | Verify |
| 15 | [X01 — Windows compatibility subsystem groundwork](Tasks/X01-windows-compatibility-subsystem-groundwork.md) | U05, L05, T04 | Verify |
| 15 | [X02 — Linux compatibility subsystem groundwork](Tasks/X02-linux-compatibility-subsystem-groundwork.md) | U05, L05, T04 | Verify |
| 15 | [Z06 — RISC-V64 execution and SMP](Tasks/Z06-risc-v64-execution-and-smp.md) | X08, P05, U04 | Planning gate |
| 16 | [D19 — Subsystem service families and provider contracts](Tasks/D19-subsystem-service-families-and-provider-contracts.md) | D06, D05, D18, U09 | Verify |
| 16 | [G01 — Integration gates and roadmap reconciliation](Tasks/G01-integration-gates-and-roadmap-reconciliation.md) | B02, P05, U06, U07, U09, U10, U11, F10, D16, D17, D18, D15, O06, M09, B08, B09 | Verify |
| 16 | [O07 — Trusted permission broker request protocol](Tasks/O07-trusted-permission-broker-request-protocol.md) | O06, D05 | Verify |
| 16 | [R02 — Managed heap region registry](Tasks/R02-managed-heap-region-registry.md) | R01, M02 | Verify |
| 16 | [R05 — Managed shared-memory lifecycle adapter contract](Tasks/R05-managed-shared-memory-lifecycle-adapter-contract.md) | R01, H02, H05, C04 | Verify |
| 16 | [R09 — Minimal .NET port feasibility and native host](Tasks/R09-minimal-net-port-feasibility-and-native-host.md) | R01, T06, T08, U06, C04, M06, L07, F10 | Verify |
| 16 | [R11 — Minimal JVM port feasibility and native host](Tasks/R11-minimal-jvm-port-feasibility-and-native-host.md) | R01, T06, T08, U06, C04, M06, L07, F10 | Verify |
| 16 | [X04 — Future WebAssembly adapter feasibility](Tasks/X04-future-webassembly-adapter-feasibility.md) | T04, R01, M06 | Verify |
| 17 | [O08 — Persistent permission policy storage](Tasks/O08-persistent-permission-policy-storage.md) | O07, F13 | Verify |
| 17 | [R03 — Heap telemetry and memory budgets](Tasks/R03-heap-telemetry-and-memory-budgets.md) | R02, C04 | Verify |
| 17 | [R10 — .NET runtime integration and managed API bindings](Tasks/R10-net-runtime-integration-and-managed-api-bindings.md) | R09, R02, R05 | Verify |
| 17 | [R12 — JVM runtime integration and managed API bindings](Tasks/R12-jvm-runtime-integration-and-managed-api-bindings.md) | R11, R02, R05 | Verify |
| 17 | [VAUD — Audio provider contract and first test provider](Tasks/VAUD-audio-provider-contract-and-first-test-provider.md) | D19 | Verify |
| 17 | [VCFG — Configuration provider contract and first test provider](Tasks/VCFG-configuration-provider-contract-and-first-test-provider.md) | D19 | Verify |
| 17 | [VCRYPTO — Cryptography provider contract and first test provider](Tasks/VCRYPTO-cryptography-provider-contract-and-first-test-provider.md) | D19 | Verify |
| 17 | [VDBG — Debug and diagnostics provider contract and first test provider](Tasks/VDBG-debug-and-diagnostics-provider-contract-and-first-test-provider.md) | D19 | Verify |
| 17 | [VGFX — Graphics and display provider contract and first test provider](Tasks/VGFX-graphics-and-display-provider-contract-and-first-test-provider.md) | D19 | Verify |
| 17 | [VINP — Input provider contract and first test provider](Tasks/VINP-input-provider-contract-and-first-test-provider.md) | D19 | Verify |
| 17 | [VNET — Networking provider contract and first test provider](Tasks/VNET-networking-provider-contract-and-first-test-provider.md) | D19 | Verify |
| 17 | [VPWR — Power and firmware provider contract and first test provider](Tasks/VPWR-power-and-firmware-provider-contract-and-first-test-provider.md) | D19 | Verify |
| 17 | [VRES — Resource management provider contract and first test provider](Tasks/VRES-resource-management-provider-contract-and-first-test-provider.md) | D19 | Verify |
| 17 | [VVM — Virtualization provider contract and first test provider](Tasks/VVM-virtualization-provider-contract-and-first-test-provider.md) | D19 | Verify |
| 17 | [Z03 — Advanced native service completion](Tasks/Z03-advanced-native-service-completion.md) | U06, U09, U10, U11, D19 | Planning gate |
| 18 | [R04 — Memory pressure protocol](Tasks/R04-memory-pressure-protocol.md) | R03, S04, C04 | Verify |
| 18 | [R13 — Cross-runtime interoperability end-to-end](Tasks/R13-cross-runtime-interoperability-end-to-end.md) | R10, R12, T07, T05, H06 | Verify |
| 19 | [R06 — System GC coordinator worker](Tasks/R06-system-gc-coordinator-worker.md) | R04, S03, S04 | Verify |
| 19 | [R14 — Managed R2 driver pilot](Tasks/R14-managed-r2-driver-pilot.md) | D05, R13 | Verify |
| 19 | [X06 — Optional restricted managed privileged runtime research](Tasks/X06-optional-restricted-managed-privileged-runtime-research.md) | R13, D05 | Verify |
| 20 | [R07 — GC-aware scheduler service classes](Tasks/R07-gc-aware-scheduler-service-classes.md) | R06, P05 | Verify |
| 21 | [R08 — Adaptive collection policy and benchmarks](Tasks/R08-adaptive-collection-policy-and-benchmarks.md) | R06, R07 | Verify |
