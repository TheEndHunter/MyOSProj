# All current tasks — dispatch index

| Task | Status | Wave | Required ISA | Unverified prerequisites |
|---|---|---:|---|---|
| [B01 — Restore reproducible build matrix](tasks/B01-restore-reproducible-build-matrix.md) | VERIFIED | 1 | x64, ARM64 | — |
| [B02 — Automate kernel regression captures](tasks/B02-automate-kernel-regression-captures.md) | VERIFIED | 2 | x64 | — |
| [B03 — Fix ARM64 EFI build and boot baseline](tasks/B03-fix-arm64-efi-build-and-boot-baseline.md) | VERIFIED | 2 | ARM64 | — |
| [B04 — Audit boot handoff and optional resources](tasks/B04-audit-boot-handoff-and-optional-resources.md) | VERIFIED | 2 | x64, ARM64 | — |
| [B05 — Freestanding CRT and dependency audit](tasks/B05-freestanding-crt-and-dependency-audit.md) | VERIFIED | 2 | x64, ARM64 | — |
| [L01 — Common executable image contract](tasks/L01-common-executable-image-contract.md) | VERIFICATION_REQUIRED | 2 | x64, ARM64 | — |
| [M01 — Virtual address range reservation](tasks/M01-virtual-address-range-reservation.md) | VERIFIED | 2 | x64, ARM64 | — |
| [O01 — Common kernel status and compact ABI definitions](tasks/O01-common-kernel-status-and-compact-abi-definitions.md) | VERIFICATION_REQUIRED | 2 | x64, ARM64 | — |
| [B06 — Abstract virtual machine runner backend](tasks/B06-abstract-virtual-machine-runner-backend.md) | VERIFICATION_REQUIRED | 3 | x64, ARM64 | — |
| [B09 — Automate ARM64 kernel regression captures](tasks/B09-automate-arm64-kernel-regression-captures.md) | VERIFIED | 3 | ARM64 | — |
| [F01 — Deterministic disk image and AHCI read validation](tasks/F01-deterministic-disk-image-and-ahci-read-validation.md) | VERIFICATION_REQUIRED | 3 | x64, ARM64 | — |
| [I01 — Exception and interrupt source catalogue](tasks/I01-exception-and-interrupt-source-catalogue.md) | VERIFIED | 3 | x64 | — |
| [L02 — PE32 and PE32+ image validation](tasks/L02-pe32-and-pe32-image-validation.md) | VERIFICATION_REQUIRED | 3 | x64, ARM64 | L01 |
| [L03 — ELF32 and ELF64 image validation](tasks/L03-elf32-and-elf64-image-validation.md) | VERIFICATION_REQUIRED | 3 | x64, ARM64 | L01 |
| [L08 — MyOS ABI metadata and toolchain probes](tasks/L08-myos-abi-metadata-and-toolchain-probes.md) | VERIFICATION_REQUIRED | 3 | x64, ARM64 | L01 |
| [M02 — Commit, decommit and protection changes](tasks/M02-commit-decommit-and-protection-changes.md) | VERIFIED | 3 | x64, ARM64 | — |
| [M03 — Guarded kernel stacks](tasks/M03-guarded-kernel-stacks.md) | VERIFIED | 3 | x64, ARM64 | — |
| [S01 — Persistent kernel idle and worker execution](tasks/S01-persistent-kernel-idle-and-worker-execution.md) | VERIFICATION_REQUIRED | 3 | x64, ARM64 | — |
| [B07 — Add VirtualBox x64 runner backend](tasks/B07-add-virtualbox-x64-runner-backend.md) | VERIFICATION_REQUIRED | 4 | x64 | B06 |
| [B08 — Produce reusable deterministic VM disk images](tasks/B08-produce-reusable-deterministic-vm-disk-images.md) | VERIFICATION_REQUIRED | 4 | x64, ARM64 | F01 |
| [D01 — Driver ABI and privilege domain specification](tasks/D01-driver-abi-and-privilege-domain-specification.md) | VERIFICATION_REQUIRED | 4 | x64, ARM64 | L08 |
| [F02 — Partition parser and block-cache adversarial tests](tasks/F02-partition-parser-and-block-cache-adversarial-tests.md) | VERIFICATION_REQUIRED | 4 | x64, ARM64 | F01 |
| [I03 — NMI and fatal exception diagnostics](tasks/I03-nmi-and-fatal-exception-diagnostics.md) | VERIFICATION_REQUIRED | 4 | x64, ARM64 | — |
| [I05 — ARM64 exception entry and GIC](tasks/I05-arm64-exception-entry-and-gic.md) | VERIFIED | 4 | ARM64 | — |
| [I06 — Execution-context tracking and dispatch rules](tasks/I06-execution-context-tracking-and-dispatch-rules.md) | VERIFICATION_REQUIRED | 4 | x64, ARM64 | — |
| [L04 — Common image mapper and relocations](tasks/L04-common-image-mapper-and-relocations.md) | VERIFICATION_REQUIRED | 4 | x64, ARM64 | L02, L03 |
| [M05 — Refcounted physical backing for shared mappings](tasks/M05-refcounted-physical-backing-for-shared-mappings.md) | VERIFICATION_REQUIRED | 4 | x64, ARM64 | — |
| [M07 — Remove identity-map lifetime assumptions](tasks/M07-remove-identity-map-lifetime-assumptions.md) | VERIFICATION_REQUIRED | 4 | x64, ARM64 | — |
| [M08 — Migrate BSP RSP0 and IST stacks](tasks/M08-migrate-bsp-rsp0-and-ist-stacks.md) | VERIFICATION_REQUIRED | 4 | x64 | — |
| [M09 — Move scheduler dispatcher onto a guarded stack](tasks/M09-move-scheduler-dispatcher-onto-a-guarded-stack.md) | VERIFICATION_REQUIRED | 4 | x64, ARM64 | S01 |
| [P07 — Legacy x86 scope and RISC-V64 bootstrap plan](tasks/P07-legacy-x86-scope-and-risc-v64-bootstrap-plan.md) | VERIFICATION_REQUIRED | 4 | x86, RISCV64 | — |
| [S02 — Timed wait hardening and common time conversions](tasks/S02-timed-wait-hardening-and-common-time-conversions.md) | VERIFICATION_REQUIRED | 4 | x64, ARM64 | S01 |
| [S04 — Kernel work queues](tasks/S04-kernel-work-queues.md) | VERIFICATION_REQUIRED | 4 | x64, ARM64 | S01 |
| [D07 — Parse and validate driver manifests](tasks/D07-parse-and-validate-driver-manifests.md) | VERIFICATION_REQUIRED | 5 | x64, ARM64 | D01 |
| [D08 — Logical rings and principal identity](tasks/D08-logical-rings-and-principal-identity.md) | VERIFICATION_REQUIRED | 5 | x64, ARM64 | D01, O01 |
| [F03 — FAT12/16/32 read validation](tasks/F03-fat12-16-32-read-validation.md) | VERIFICATION_REQUIRED | 5 | x64, ARM64 | F02 |
| [F04 — exFAT read validation and hardening](tasks/F04-exfat-read-validation-and-hardening.md) | VERIFICATION_REQUIRED | 5 | x64, ARM64 | F02 |
| [F05 — Ext2 and clean Ext3 validation](tasks/F05-ext2-and-clean-ext3-validation.md) | VERIFICATION_REQUIRED | 5 | x64, ARM64 | F02 |
| [F11 — DMA timeout recovery and device quiescence](tasks/F11-dma-timeout-recovery-and-device-quiescence.md) | VERIFICATION_REQUIRED | 5 | x64, ARM64 | F01, S04 |
| [I07 — Split exception dispatch from interrupt dispatch on x64](tasks/I07-split-exception-dispatch-from-interrupt-dispatch-on-x64.md) | VERIFICATION_REQUIRED | 5 | x64, ARM64 | I06 |
| [L06 — PE imports/exports and ELF dynamic linking](tasks/L06-pe-imports-exports-and-elf-dynamic-linking.md) | VERIFICATION_REQUIRED | 5 | x64, ARM64 | L04 |
| [M06 — Executable publication and instruction cache sync](tasks/M06-executable-publication-and-instruction-cache-sync.md) | VERIFICATION_REQUIRED | 5 | x64, ARM64 | M05 |
| [S03 — Bounded deadline manager](tasks/S03-bounded-deadline-manager.md) | VERIFICATION_REQUIRED | 5 | x64, ARM64 | S02 |
| [S05 — User thread and scheduler context model](tasks/S05-user-thread-and-scheduler-context-model.md) | VERIFICATION_REQUIRED | 5 | x64, ARM64 | S02 |
| [S07 — ARM64 scheduler runtime validation](tasks/S07-arm64-scheduler-runtime-validation.md) | VERIFICATION_REQUIRED | 5 | ARM64 | S02 |
| [S09 — Independent wall clock service](tasks/S09-independent-wall-clock-service.md) | VERIFICATION_REQUIRED | 5 | x64, ARM64 | S02 |
| [D10 — Reserve kernel core resources](tasks/D10-reserve-kernel-core-resources.md) | VERIFICATION_REQUIRED | 6 | x64, ARM64 | D08, I07 |
| [F06 — Ext4 extent and feature coverage](tasks/F06-ext4-extent-and-feature-coverage.md) | VERIFICATION_REQUIRED | 6 | x64, ARM64 | F05 |
| [F09 — VFS mount, handle and path lifetime](tasks/F09-vfs-mount-handle-and-path-lifetime.md) | VERIFICATION_REQUIRED | 6 | x64, ARM64 | F03, F04, F05 |
| [I02 — Source-aware IRQ acknowledgment](tasks/I02-source-aware-irq-acknowledgment.md) | VERIFICATION_REQUIRED | 6 | x64, ARM64 | I06, I07 |
| [M04 — Safe user memory copy primitives](tasks/M04-safe-user-memory-copy-primitives.md) | VERIFICATION_REQUIRED | 6 | x64, ARM64 | I07 |
| [S06 — Process exit and fault cleanup state machine](tasks/S06-process-exit-and-fault-cleanup-state-machine.md) | VERIFICATION_REQUIRED | 6 | x64, ARM64 | S04, S05 |
| [S08 — Scheduler scale and waitable thread joins](tasks/S08-scheduler-scale-and-waitable-thread-joins.md) | VERIFICATION_REQUIRED | 6 | x64, ARM64 | S05 |
| [F07 — Ext4 indexed directories and metadata checksums](tasks/F07-ext4-indexed-directories-and-metadata-checksums.md) | VERIFICATION_REQUIRED | 7 | x64, ARM64 | F06 |
| [F13 — Writable filesystem and storage policy](tasks/F13-writable-filesystem-and-storage-policy.md) | VERIFICATION_REQUIRED | 7 | x64, ARM64 | F09, F11 |
| [O02 — Kernel object and handle manager](tasks/O02-kernel-object-and-handle-manager.md) | VERIFICATION_REQUIRED | 7 | x64, ARM64 | O01, S06 |
| [P01 — x64 CPU discovery and per-CPU state](tasks/P01-x64-cpu-discovery-and-per-cpu-state.md) | VERIFICATION_REQUIRED | 7 | x64 | I02, S05 |
| [U01 — Prepare x64 trusted user entry frames](tasks/U01-prepare-x64-trusted-user-entry-frames.md) | VERIFICATION_REQUIRED | 7 | x64 | S05, M08, I07, M04 |
| [X07 — x86 legacy trap and native compatibility groundwork](tasks/X07-x86-legacy-trap-and-native-compatibility-groundwork.md) | VERIFICATION_REQUIRED | 7 | x86 | I07, I02, P07 |
| [F08 — Ext journal recovery design and read-only replay](tasks/F08-ext-journal-recovery-design-and-read-only-replay.md) | VERIFICATION_REQUIRED | 8 | x64, ARM64 | F07 |
| [F14 — First FAT32 write transaction and flush path](tasks/F14-first-fat32-write-transaction-and-flush-path.md) | VERIFICATION_REQUIRED | 8 | x64, ARM64 | F13, F03, F11 |
| [O03 — Wrap native threads, events and processes as typed objects](tasks/O03-wrap-native-threads-events-and-processes-as-typed-objects.md) | VERIFICATION_REQUIRED | 8 | x64, ARM64 | O02, S08 |
| [O04 — Asynchronous operation objects and completion queues](tasks/O04-asynchronous-operation-objects-and-completion-queues.md) | VERIFICATION_REQUIRED | 8 | x64, ARM64 | O02, S03, S04 |
| [O05 — Capability enforcement for resource objects](tasks/O05-capability-enforcement-for-resource-objects.md) | VERIFICATION_REQUIRED | 8 | x64, ARM64 | O02 |
| [P02 — x64 AP startup and per-CPU interrupt resources](tasks/P02-x64-ap-startup-and-per-cpu-interrupt-resources.md) | VERIFICATION_REQUIRED | 8 | x64 | P01, M08, I06 |
| [T01 — System type registry](tasks/T01-system-type-registry.md) | VERIFICATION_REQUIRED | 8 | x64, ARM64 | O01, O02 |
| [U02 — Recoverable user exceptions](tasks/U02-recoverable-user-exceptions.md) | VERIFICATION_REQUIRED | 8 | x64 | U01, S06 |
| [C01 — IPC endpoint and bounded message queues](tasks/C01-ipc-endpoint-and-bounded-message-queues.md) | VERIFICATION_REQUIRED | 9 | x64, ARM64 | O02, O04, O05 |
| [D09 — Unify capability and ring policy](tasks/D09-unify-capability-and-ring-policy.md) | VERIFICATION_REQUIRED | 9 | x64, ARM64 | D08, O05 |
| [H01 — Opaque shared memory object descriptor](tasks/H01-opaque-shared-memory-object-descriptor.md) | VERIFICATION_REQUIRED | 9 | x64, ARM64 | M05, O02, O05 |
| [P08 — IPI transport and core cross-CPU operations](tasks/P08-ipi-transport-and-core-cross-cpu-operations.md) | VERIFICATION_REQUIRED | 9 | x64 | P02, I02 |
| [T02 — Versioned typed value and interface contract](tasks/T02-versioned-typed-value-and-interface-contract.md) | VERIFICATION_REQUIRED | 9 | x64, ARM64 | T01 |
| [U03 — First isolated x64 user program](tasks/U03-first-isolated-x64-user-program.md) | VERIFICATION_REQUIRED | 9 | x64 | U01, U02, M04 |
| [D11 — Signed image trust policy](tasks/D11-signed-image-trust-policy.md) | VERIFICATION_REQUIRED | 10 | x64, ARM64 | D07, D09, L02, L03 |
| [D12 — Driver registry and execution references](tasks/D12-driver-registry-and-execution-references.md) | VERIFICATION_REQUIRED | 10 | x64, ARM64 | D07, D09, D10, O02 |
| [H02 — Unique process participant and reverse index](tasks/H02-unique-process-participant-and-reverse-index.md) | VERIFICATION_REQUIRED | 10 | x64, ARM64 | H01 |
| [O06 — Capability delegation and revocation audit](tasks/O06-capability-delegation-and-revocation-audit.md) | VERIFICATION_REQUIRED | 10 | x64, ARM64 | D09, O05 |
| [P04 — SMP TLB shootdown and address-space quiescence](tasks/P04-smp-tlb-shootdown-and-address-space-quiescence.md) | VERIFICATION_REQUIRED | 10 | x64 | P02, P08 |
| [T03 — Blittability and bounded conversion plans](tasks/T03-blittability-and-bounded-conversion-plans.md) | VERIFICATION_REQUIRED | 10 | x64, ARM64 | T02, M04 |
| [T06 — Managed system object factory protocol](tasks/T06-managed-system-object-factory-protocol.md) | VERIFICATION_REQUIRED | 10 | x64, ARM64 | T02, O03, O04 |
| [U08 — Trusted syscall context and ABI decoder](tasks/U08-trusted-syscall-context-and-abi-decoder.md) | VERIFICATION_REQUIRED | 10 | x64, ARM64 | U03, M04, I06 |
| [D13 — Dependency graph and interface broker](tasks/D13-dependency-graph-and-interface-broker.md) | VERIFICATION_REQUIRED | 11 | x64, ARM64 | D12 |
| [D14 — Device registry and resource assignment](tasks/D14-device-registry-and-resource-assignment.md) | VERIFICATION_REQUIRED | 11 | x64, ARM64 | D09, D12, F01 |
| [H03 — Map, borrow and revoke shared memory](tasks/H03-map-borrow-and-revoke-shared-memory.md) | VERIFICATION_REQUIRED | 11 | x64, ARM64 | H02, M05, O05 |
| [H08 — Conservative cross-runtime strong ownership cycle checks](tasks/H08-conservative-cross-runtime-strong-ownership-cycle-checks.md) | VERIFICATION_REQUIRED | 11 | x64, ARM64 | H02, O05 |
| [P03 — SMP scheduler and lock audit](tasks/P03-smp-scheduler-and-lock-audit.md) | VERIFICATION_REQUIRED | 11 | x64 | P02, S08, P04, P08, M09 |
| [T05 — Reusable transition stub generation and cache](tasks/T05-reusable-transition-stub-generation-and-cache.md) | VERIFICATION_REQUIRED | 11 | x64, ARM64 | T03, M06 |
| [U04 — Secure native x64 syscall entry](tasks/U04-secure-native-x64-syscall-entry.md) | VERIFICATION_REQUIRED | 11 | x64 | U03, M04, U08 |
| [U07 — ARM64 user mode and syscall entry](tasks/U07-arm64-user-mode-and-syscall-entry.md) | VERIFICATION_REQUIRED | 11 | ARM64 | S07, U03, I06, U08 |
| [C03 — Transition provenance and callback/deadlock control](tasks/C03-transition-provenance-and-callback-deadlock-control.md) | VERIFICATION_REQUIRED | 12 | x64, ARM64 | C01, H08 |
| [D02 — Static module registry and service table](tasks/D02-static-module-registry-and-service-table.md) | VERIFICATION_REQUIRED | 12 | x64, ARM64 | D01, O02, D12, D13 |
| [H04 — Owner exit and explicit release recovery](tasks/H04-owner-exit-and-explicit-release-recovery.md) | VERIFICATION_REQUIRED | 12 | x64, ARM64 | H03, S06 |
| [H07 — Exclusive buffer ownership transfer](tasks/H07-exclusive-buffer-ownership-transfer.md) | VERIFICATION_REQUIRED | 12 | x64, ARM64 | H03, O04 |
| [I08 — Resource-owned IRQ registration and PCI routing](tasks/I08-resource-owned-irq-registration-and-pci-routing.md) | VERIFICATION_REQUIRED | 12 | x64, ARM64 | I02, D10, D14 |
| [L05 — Native executable process launch](tasks/L05-native-executable-process-launch.md) | VERIFICATION_REQUIRED | 12 | x64, ARM64 | L04, U03, S06, U07 |
| [P06 — ARM64 SMP and TLB backend](tasks/P06-arm64-smp-and-tlb-backend.md) | VERIFICATION_REQUIRED | 12 | ARM64 | S07, P03, P04 |
| [U05 — Kernel syscall service registration and ABI table](tasks/U05-kernel-syscall-service-registration-and-abi-table.md) | VERIFICATION_REQUIRED | 12 | x64, ARM64 | U04, D10, U07 |
| [C02 — IPC copy, borrow, share and move attachments](tasks/C02-ipc-copy-borrow-share-and-move-attachments.md) | VERIFICATION_REQUIRED | 13 | x64, ARM64 | C01, H07 |
| [D03 — Trusted dynamic module loading](tasks/D03-trusted-dynamic-module-loading.md) | VERIFICATION_REQUIRED | 13 | x64, ARM64 | D02, L04, F09, D11, D13 |
| [D16 — Migrate built-in storage and device drivers](tasks/D16-migrate-built-in-storage-and-device-drivers.md) | VERIFICATION_REQUIRED | 13 | x64, ARM64 | D02, D14, F09 |
| [F10 — Capability-gated VFS syscalls](tasks/F10-capability-gated-vfs-syscalls.md) | VERIFICATION_REQUIRED | 13 | x64, ARM64 | F09, O02, O05, U05 |
| [F12 — DMA scatter/gather and IOMMU groundwork](tasks/F12-dma-scatter-gather-and-iommu-groundwork.md) | VERIFICATION_REQUIRED | 13 | x64, ARM64 | F11, P04, D14, I08 |
| [H05 — Bounded kernel custodianship](tasks/H05-bounded-kernel-custodianship.md) | VERIFICATION_REQUIRED | 13 | x64, ARM64 | H04, O04, S03, S04 |
| [I04 — Interrupt module lifetime and deferred dispatch](tasks/I04-interrupt-module-lifetime-and-deferred-dispatch.md) | VERIFICATION_REQUIRED | 13 | x64, ARM64 | I08, S04 |
| [L07 — TLS, CRT and unwind contract](tasks/L07-tls-crt-and-unwind-contract.md) | VERIFICATION_REQUIRED | 13 | x64, ARM64 | L05, L06 |
| [P05 — SMP time and preemption validation](tasks/P05-smp-time-and-preemption-validation.md) | VERIFICATION_REQUIRED | 13 | x64, ARM64 | P03, P04, P06 |
| [U06 — Process/thread/memory/event native syscalls](tasks/U06-process-thread-memory-event-native-syscalls.md) | VERIFICATION_REQUIRED | 13 | x64, ARM64 | U05, O03, O05, O06 |
| [X03 — 32-bit compatibility feasibility and gating](tasks/X03-32-bit-compatibility-feasibility-and-gating.md) | VERIFICATION_REQUIRED | 13 | x64, ARM64 | U05, L05, D01, U08 |
| [X05 — RISC-V64 architecture implementation planning gate](tasks/X05-risc-v64-architecture-implementation-planning-gate.md) | VERIFICATION_REQUIRED | 13 | RISCV64 | P07, U07, P06 |
| [Z05 — Full native x86 execution](tasks/Z05-full-native-x86-execution.md) | VERIFICATION_REQUIRED | 13 | x86 | X07, U04, L05 |
| [C04 — Runtime notification and subscription delivery](tasks/C04-runtime-notification-and-subscription-delivery.md) | VERIFICATION_REQUIRED | 14 | x64, ARM64 | C01, O04, I04 |
| [D04 — Driver lifecycle quiescence and update](tasks/D04-driver-lifecycle-quiescence-and-update.md) | VERIFICATION_REQUIRED | 14 | x64, ARM64 | D02, S04, D03 |
| [D06 — Loadable exception, interrupt and syscall policy modules](tasks/D06-loadable-exception-interrupt-and-syscall-policy-modules.md) | VERIFICATION_REQUIRED | 14 | x64, ARM64 | D02, I04, U05, D10, D12 |
| [D17 — Driver packaging and boot module discovery](tasks/D17-driver-packaging-and-boot-module-discovery.md) | VERIFICATION_REQUIRED | 14 | x64, ARM64 | D03 |
| [H06 — Secure reclamation and quarantine](tasks/H06-secure-reclamation-and-quarantine.md) | VERIFICATION_REQUIRED | 14 | x64, ARM64 | H05, F11 |
| [O09 — Threat model and gate stronger privileged-driver isolation](tasks/O09-threat-model-and-gate-stronger-privileged-driver-isolation.md) | VERIFICATION_REQUIRED | 14 | x64, ARM64 | D10, F12, D16 |
| [T04 — Typed IPC and native typed service calls](tasks/T04-typed-ipc-and-native-typed-service-calls.md) | VERIFICATION_REQUIRED | 14 | x64, ARM64 | T03, C02, C03, U06 |
| [U09 — Native memory, handles and shared-memory services](tasks/U09-native-memory-handles-and-shared-memory-services.md) | VERIFICATION_REQUIRED | 14 | x64, ARM64 | U05, O05, H03, U06 |
| [X08 — RISC-V64 architecture enablement plan and first backend](tasks/X08-risc-v64-architecture-enablement-plan-and-first-backend.md) | VERIFICATION_REQUIRED | 14 | RISCV64 | X05, I02 |
| [Z01 — Demand paging and copy-on-write](tasks/Z01-demand-paging-and-copy-on-write.md) | VERIFICATION_REQUIRED | 14 | x64, ARM64 | M04, L05, U02, P04, F10 |
| [Z02 — ARM64 multicore execution](tasks/Z02-arm64-multicore-execution.md) | VERIFICATION_REQUIRED | 14 | ARM64 | P06, U07, P05 |
| [Z04 — Architecture controller variants and CPU hotplug](tasks/Z04-architecture-controller-variants-and-cpu-hotplug.md) | VERIFICATION_REQUIRED | 14 | x64, ARM64 | P05, F12 |
| [D05 — R2 isolated driver and subsystem hosting](tasks/D05-r2-isolated-driver-and-subsystem-hosting.md) | VERIFICATION_REQUIRED | 15 | x64, ARM64 | D03, D04, U06, C02, L05, D13 |
| [D15 — Authorised syscall filters and redirection](tasks/D15-authorised-syscall-filters-and-redirection.md) | VERIFICATION_REQUIRED | 15 | x64, ARM64 | U05, D09, D06, C03 |
| [D18 — On-demand service activation](tasks/D18-on-demand-service-activation.md) | VERIFICATION_REQUIRED | 15 | x64, ARM64 | D03, D04, D06, U05 |
| [R01 — Runtime registry and trusted process attributes](tasks/R01-runtime-registry-and-trusted-process-attributes.md) | VERIFICATION_REQUIRED | 15 | x64, ARM64 | O05, C04, T01 |
| [T07 — Opaque exported object proxies](tasks/T07-opaque-exported-object-proxies.md) | VERIFICATION_REQUIRED | 15 | x64, ARM64 | T04, H08 |
| [T08 — Binding/IDL generator](tasks/T08-binding-idl-generator.md) | VERIFICATION_REQUIRED | 15 | x64, ARM64 | T02, T04 |
| [U10 — Synchronization, timers and IPC syscall services](tasks/U10-synchronization-timers-and-ipc-syscall-services.md) | VERIFICATION_REQUIRED | 15 | x64, ARM64 | U05, C02, U09, O04 |
| [U11 — Native security, device and module administration services](tasks/U11-native-security-device-and-module-administration-services.md) | VERIFICATION_REQUIRED | 15 | x64, ARM64 | U05, D09, D04, D14, O05 |
| [X01 — Windows compatibility subsystem groundwork](tasks/X01-windows-compatibility-subsystem-groundwork.md) | VERIFICATION_REQUIRED | 15 | x64, ARM64 | U05, L05, T04 |
| [X02 — Linux compatibility subsystem groundwork](tasks/X02-linux-compatibility-subsystem-groundwork.md) | VERIFICATION_REQUIRED | 15 | x64, ARM64 | U05, L05, T04 |
| [Z06 — RISC-V64 execution and SMP](tasks/Z06-risc-v64-execution-and-smp.md) | VERIFICATION_REQUIRED | 15 | RISCV64 | X08, P05, U04 |
| [D19 — Subsystem service families and provider contracts](tasks/D19-subsystem-service-families-and-provider-contracts.md) | VERIFICATION_REQUIRED | 16 | x64, ARM64 | D06, D05, D18, U09 |
| [G01 — Integration gates and roadmap reconciliation](tasks/G01-integration-gates-and-roadmap-reconciliation.md) | VERIFICATION_REQUIRED | 16 | x64, ARM64 | P05, U06, U07, U09, U10, U11, F10, D16, D17, D18, D15, O06, M09, B08 |
| [O07 — Trusted permission broker request protocol](tasks/O07-trusted-permission-broker-request-protocol.md) | VERIFICATION_REQUIRED | 16 | x64, ARM64 | O06, D05 |
| [R02 — Managed heap region registry](tasks/R02-managed-heap-region-registry.md) | VERIFICATION_REQUIRED | 16 | x64, ARM64 | R01 |
| [R05 — Managed shared-memory lifecycle adapter contract](tasks/R05-managed-shared-memory-lifecycle-adapter-contract.md) | VERIFICATION_REQUIRED | 16 | x64, ARM64 | R01, H02, H05, C04 |
| [R09 — Minimal .NET port feasibility and native host](tasks/R09-minimal-net-port-feasibility-and-native-host.md) | VERIFICATION_REQUIRED | 16 | x64, ARM64 | R01, T06, T08, U06, C04, M06, L07, F10 |
| [R11 — Minimal JVM port feasibility and native host](tasks/R11-minimal-jvm-port-feasibility-and-native-host.md) | VERIFICATION_REQUIRED | 16 | x64, ARM64 | R01, T06, T08, U06, C04, M06, L07, F10 |
| [X04 — Future WebAssembly adapter feasibility](tasks/X04-future-webassembly-adapter-feasibility.md) | VERIFICATION_REQUIRED | 16 | x64, ARM64 | T04, R01, M06 |
| [O08 — Persistent permission policy storage](tasks/O08-persistent-permission-policy-storage.md) | VERIFICATION_REQUIRED | 17 | x64, ARM64 | O07, F13 |
| [R03 — Heap telemetry and memory budgets](tasks/R03-heap-telemetry-and-memory-budgets.md) | VERIFICATION_REQUIRED | 17 | x64, ARM64 | R02, C04 |
| [R10 — .NET runtime integration and managed API bindings](tasks/R10-net-runtime-integration-and-managed-api-bindings.md) | VERIFICATION_REQUIRED | 17 | x64, ARM64 | R09, R02, R05 |
| [R12 — JVM runtime integration and managed API bindings](tasks/R12-jvm-runtime-integration-and-managed-api-bindings.md) | VERIFICATION_REQUIRED | 17 | x64, ARM64 | R11, R02, R05 |
| [VAUD — Audio provider contract and first test provider](tasks/VAUD-audio-provider-contract-and-first-test-provider.md) | VERIFICATION_REQUIRED | 17 | x64, ARM64 | D19 |
| [VCFG — Configuration provider contract and first test provider](tasks/VCFG-configuration-provider-contract-and-first-test-provider.md) | VERIFICATION_REQUIRED | 17 | x64, ARM64 | D19 |
| [VCRYPTO — Cryptography provider contract and first test provider](tasks/VCRYPTO-cryptography-provider-contract-and-first-test-provider.md) | VERIFICATION_REQUIRED | 17 | x64, ARM64 | D19 |
| [VDBG — Debug and diagnostics provider contract and first test provider](tasks/VDBG-debug-and-diagnostics-provider-contract-and-first-test-provider.md) | VERIFICATION_REQUIRED | 17 | x64, ARM64 | D19 |
| [VGFX — Graphics and display provider contract and first test provider](tasks/VGFX-graphics-and-display-provider-contract-and-first-test-provider.md) | VERIFICATION_REQUIRED | 17 | x64, ARM64 | D19 |
| [VINP — Input provider contract and first test provider](tasks/VINP-input-provider-contract-and-first-test-provider.md) | VERIFICATION_REQUIRED | 17 | x64, ARM64 | D19 |
| [VNET — Networking provider contract and first test provider](tasks/VNET-networking-provider-contract-and-first-test-provider.md) | VERIFICATION_REQUIRED | 17 | x64, ARM64 | D19 |
| [VPWR — Power and firmware provider contract and first test provider](tasks/VPWR-power-and-firmware-provider-contract-and-first-test-provider.md) | VERIFICATION_REQUIRED | 17 | x64, ARM64 | D19 |
| [VRES — Resource management provider contract and first test provider](tasks/VRES-resource-management-provider-contract-and-first-test-provider.md) | VERIFICATION_REQUIRED | 17 | x64, ARM64 | D19 |
| [VVM — Virtualization provider contract and first test provider](tasks/VVM-virtualization-provider-contract-and-first-test-provider.md) | VERIFICATION_REQUIRED | 17 | x64, ARM64 | D19 |
| [Z03 — Advanced native service completion](tasks/Z03-advanced-native-service-completion.md) | VERIFICATION_REQUIRED | 17 | x64, ARM64 | U06, U09, U10, U11, D19 |
| [R04 — Memory pressure protocol](tasks/R04-memory-pressure-protocol.md) | VERIFICATION_REQUIRED | 18 | x64, ARM64 | R03, S04, C04 |
| [R13 — Cross-runtime interoperability end-to-end](tasks/R13-cross-runtime-interoperability-end-to-end.md) | VERIFICATION_REQUIRED | 18 | x64, ARM64 | R10, R12, T07, T05, H06 |
| [R06 — System GC coordinator worker](tasks/R06-system-gc-coordinator-worker.md) | VERIFICATION_REQUIRED | 19 | x64, ARM64 | R04, S03, S04 |
| [R14 — Managed R2 driver pilot](tasks/R14-managed-r2-driver-pilot.md) | VERIFICATION_REQUIRED | 19 | x64, ARM64 | D05, R13 |
| [X06 — Optional restricted managed privileged runtime research](tasks/X06-optional-restricted-managed-privileged-runtime-research.md) | VERIFICATION_REQUIRED | 19 | x64, ARM64 | R13, D05 |
| [R07 — GC-aware scheduler service classes](tasks/R07-gc-aware-scheduler-service-classes.md) | VERIFICATION_REQUIRED | 20 | x64, ARM64 | R06, P05 |
| [R08 — Adaptive collection policy and benchmarks](tasks/R08-adaptive-collection-policy-and-benchmarks.md) | VERIFICATION_REQUIRED | 21 | x64, ARM64 | R06, R07 |

