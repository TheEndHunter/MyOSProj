# Legacy source crosswalk

Driver and event IDs were reused in different packs; the columns below are namespaced. The new index is authoritative. Some legacy tickets spanned multiple new tasks: see task-specific scope corrections. Original Library files are retained.

| Driver old ID | Canonical task | Event old ID | Canonical task |
|---|---|---|---|
| — | — | T00 | B02 |
| T01 | B01 | T01 | I01 |
| T02 | D01 | T02 | I06 |
| T03 | D07 | T03 | M03 |
| T04 | D08 | T04 | I07 |
| T05 | D09 | T05 | M04 |
| T06 | D10 | T06 | I02 |
| T07 | D11 | T07 | I08 |
| T08 | D12 | T08 | I04 |
| T09 | D02 | T09 | U01 |
| T10 | D13 | T10 | S06 |
| T11 | M04 | T11 | U02 |
| T12 | U01 | T12 | U04 |
| T13 | U08 | T13 | P02 |
| T14 | U04 | T14 | P08 |
| T15 | U05 | T15 | P04 |
| T16 | L02 | T16 | P03 |
| T17 | L03 | T17 | S07 |
| T18 | D03 | T18 | I05 |
| T19 | D14 | T19 | U07 |
| T20 | L05 | T20 | D07 |
| T21 | D05 | T21 | D06 |
| T22 | D15 | T22 | D05 |
| T23 | C04 | T23 | C04 |
| T24 | D16 | T24 | D03 |
| T25 | D04 | T25 | D04 |
| T26 | I04 | T26 | D18 |
| T27 | F12 | T27 | F12 |
| T28 | X03 | T28 | U06 |
| T29 | I05 | T29 | U09 |
| T30 | P07 | T30 | U10 |
| T31 | U07 | T31 | T04 |
| T32 | P05 | T32 | U11 |
| T33 | D17 | T33 | F10 |
| T34 | T06 | T34 | X03 |
| T35 | G01 | T35 | X07 |
| — | — | T36 | X08 |
| — | — | T37 | D19 |
| — | — | T38 | G01 |

Managed Runtime Interfaces: original 111 IDs retained, split from ALL-TASKS.md; source manifest retained ID lineage. Event T37 provider subtasks become V-prefixed IDs; F01–F06 become Z01–Z06 planning gates. Wider roadmap W01–W14 map to B04/B05, B08/M07, F09, F03/F04, F05–F08, F13/F14, F01/F11/F12, O02/O05/O06, O07/O08, L05/L07/L08, X01–X03/D15, O09, S09/V PWR/I03, G01 respectively.

## Source inventory
All 131 Library files were copied for consolidation. The managed task manifest and prompt_08/09 came from mixed retrieval batches; the inventory records their true Library paths. Individual original tickets are mapped by ID; some detail is retained only in original Library documents, not repeated in the new task. This is a curated planning consolidation, not a line-by-line equivalence audit.

- ARCHITECTURE_ROADMAP.md
- Design Driver Interface/00-BASELINE.md
- Design Driver Interface/01-CONTRACT.md
- Design Driver Interface/02-TASK-INDEX.md
- Design Driver Interface/03-OTHER-ROADMAP-WORK.md
- Design Driver Interface/Tasks/T01-reproduce-build-and-test-baseline.md
- Design Driver Interface/Tasks/T02-freeze-shared-driver-abi.md
- Design Driver Interface/Tasks/T03-parse-and-validate-driver-manifests.md
- Design Driver Interface/Tasks/T04-logical-rings-and-principal-identity.md
- Design Driver Interface/Tasks/T05-unify-capability-and-ring-policy.md
- Design Driver Interface/Tasks/T06-reserve-kernel-core-resources.md
- Design Driver Interface/Tasks/T07-signed-image-trust-policy.md
- Design Driver Interface/Tasks/T08-driver-registry-and-execution-references.md
- Design Driver Interface/Tasks/T09-static-driver-lifecycle-manager.md
- Design Driver Interface/Tasks/T10-dependency-graph-and-interface-broker.md
- Design Driver Interface/Tasks/T11-guarded-kernel-stacks-and-trusted-user-memory-copy.md
- Design Driver Interface/Tasks/T12-native-user-thread-execution-x64.md
- Design Driver Interface/Tasks/T13-syscall-context-and-abi-decoder.md
- Design Driver Interface/Tasks/T14-trusted-x64-syscall-entry-and-return.md
- Design Driver Interface/Tasks/T15-syscall-service-registry-and-safe-dispatch.md
- Design Driver Interface/Tasks/T16-common-executable-image-plan-and-pe-reader.md
- Design Driver Interface/Tasks/T17-elf-executable-plan-and-manifest-discovery.md
- Design Driver Interface/Tasks/T18-verified-image-mapping-and-native-module-loader.md
- Design Driver Interface/Tasks/T19-device-registry-and-resource-assignment.md
- Design Driver Interface/Tasks/T20-map-native-r2-executable-and-launch-host.md
- Design Driver Interface/Tasks/T21-r2-authenticated-ipc-and-lifecycle-proxy.md
- Design Driver Interface/Tasks/T22-authorised-syscall-filters-and-redirection.md
- Design Driver Interface/Tasks/T23-kernel-event-registry-and-deferred-delivery.md
- Design Driver Interface/Tasks/T24-migrate-built-in-storage-and-device-drivers.md
- Design Driver Interface/Tasks/T25-suspend-configure-update-and-recovery.md
- Design Driver Interface/Tasks/T26-interrupt-ownership-deferred-work-and-fault-routing.md
- Design Driver Interface/Tasks/T27-dma-resource-isolation-and-safe-mediation.md
- Design Driver Interface/Tasks/T28-compatibility-host-abi-and-32-bit-r2.md
- Design Driver Interface/Tasks/T29-arm64-build-boot-and-interrupt-backend.md
- Design Driver Interface/Tasks/T30-x86-and-risc-v-architecture-gaps.md
- Design Driver Interface/Tasks/T31-non-x64-native-syscall-and-user-entry.md
- Design Driver Interface/Tasks/T32-multiprocessor-foundation-and-scheduler-safety.md
- Design Driver Interface/Tasks/T33-driver-packaging-and-boot-module-discovery.md
- Design Driver Interface/Tasks/T34-managed-runtime-provider-interface.md
- Design Driver Interface/Tasks/T35-integration-security-and-lifecycle-test-gate.md
- Managed Runtime Interfaces/task-manifest.json
- KERNEL_EXECUTION_ROADMAP.md
- Managed Runtime Interfaces/01-build-boot.md
- Managed Runtime Interfaces/02-memory.md
- Managed Runtime Interfaces/03-interrupts.md
- Managed Runtime Interfaces/04-scheduling.md
- Managed Runtime Interfaces/05-user-syscalls.md
- Managed Runtime Interfaces/06-smp.md
- Managed Runtime Interfaces/07-storage.md
- Managed Runtime Interfaces/08-executables.md
- Managed Runtime Interfaces/09-objects.md
- Managed Runtime Interfaces/10-shared-memory.md
- Managed Runtime Interfaces/11-ipc.md
- Managed Runtime Interfaces/12-drivers.md
- Managed Runtime Interfaces/13-types.md
- Managed Runtime Interfaces/14-managed-runtime.md
- Managed Runtime Interfaces/15-future-compatibility.md
- Managed Runtime Interfaces/AGENT-CONTRACT.md
- Managed Runtime Interfaces/ALL-TASKS.md
- Managed Runtime Interfaces/BASELINE.md
- Managed Runtime Interfaces/IMPLEMENTATION-CONTRACTS.md
- Managed Runtime Interfaces/README.md
- My OS Security Roadmap.md
- OS Event Model Design/00-START-HERE.md
- OS Event Model Design/01-TASK-INDEX.md
- OS Event Model Design/02-CATALOGUE.md
- OS Event Model Design/F01.md
- OS Event Model Design/F02.md
- OS Event Model Design/F03.md
- OS Event Model Design/F04.md
- OS Event Model Design/F05.md
- OS Event Model Design/F06.md
- OS Event Model Design/T00-restore-reproducible-build-and-runtime-evidence.md
- OS Event Model Design/T01-portable-event-identifiers-and-abi-contracts.md
- OS Event Model Design/T02-execution-context-tracking-and-dispatch-rules.md
- OS Event Model Design/T03-guarded-kernel-stacks-and-safe-stack-ownership.md
- OS Event Model Design/T04-split-exception-dispatch-from-interrupt-dispatch-on-x64.md
- OS Event Model Design/T05-fault-recovery-and-user-access-copy-primitives.md
- OS Event Model Design/T06-interrupt-controller-and-source-aware-eoi-contract.md
- OS Event Model Design/T07-resource-owned-irq-registration-and-pci-routing.md
- OS Event Model Design/T08-deferred-work-and-asynchronous-interrupt-completion.md
- OS Event Model Design/T09-x64-user-mode-context-and-privilege-transitions.md
- OS Event Model Design/T10-runnable-process-lifecycle-and-image-binding.md
- OS Event Model Design/T11-recoverable-user-exceptions-and-debugger-runtime-delivery.md
- OS Event Model Design/T12-native-x64-syscall-entry-and-trusted-abi-dispatch.md
- OS Event Model Design/T13-per-cpu-state-and-application-processor-bootstrap.md
- OS Event Model Design/T14-ipi-transport-and-core-cross-cpu-operations.md
- OS Event Model Design/T15-smp-page-table-lifetime-and-tlb-shootdown.md
- OS Event Model Design/T16-smp-scheduler-and-per-cpu-timers.md
- OS Event Model Design/T17-arm64-boot-and-cooperative-runtime-validation.md
- OS Event Model Design/T18-arm64-vector-entry-gic-and-timer.md
- OS Event Model Design/T19-arm64-async-scheduling-and-el0-native-syscalls.md
- OS Event Model Design/T20-core-module-manifest-trust-and-registration-policy.md
- OS Event Model Design/T21-module-owned-handler-and-service-registries.md
- OS Event Model Design/T22-r2-ipc-and-mediated-event-delivery.md
- OS Event Model Design/T23-kernel-lifecycle-notifications-and-subscriptions.md
- OS Event Model Design/T24-validated-executable-module-loading-and-signatures.md
- OS Event Model Design/T25-module-lifecycle-quiescence-and-replacement.md
- OS Event Model Design/T26-on-demand-service-activation.md
- OS Event Model Design/T27-device-irq-extensions-and-dma-isolation.md
- OS Event Model Design/T28-core-native-services-system-time-process-and-thread.md
- OS Event Model Design/T29-native-memory-handles-and-shared-memory-services.md
- OS Event Model Design/T30-synchronization-timers-and-ipc-syscall-services.md
- OS Event Model Design/T31-typed-memory-backed-objects-and-managed-runtime-bridge.md
- OS Event Model Design/T32-native-security-device-and-module-administration-services.md
- OS Event Model Design/T33-filesystem-and-storage-service-adapter.md
- OS Event Model Design/T34-compatibility-abi-providers-and-32-bit-r2-marshalling.md
- OS Event Model Design/T35-x86-legacy-trap-and-native-compatibility-groundwork.md
- OS Event Model Design/T36-risc-v64-architecture-enablement-plan-and-first-backend.md
- OS Event Model Design/T37-AUD.md
- OS Event Model Design/T37-CFG.md
- OS Event Model Design/T37-CRYPTO.md
- OS Event Model Design/T37-DBG.md
- OS Event Model Design/T37-GFX.md
- OS Event Model Design/T37-INP.md
- OS Event Model Design/T37-NET.md
- OS Event Model Design/T37-PWR.md
- OS Event Model Design/T37-RES.md
- OS Event Model Design/T37-VM.md
- OS Event Model Design/T37-subsystem-service-families-and-provider-contracts.md
- OS Event Model Design/T38-integration-gates-and-roadmap-reconciliation.md
- prompt_08.md
- prompt_09.md
- prompt_00.md
- prompt_01.md
- prompt_02.md
- prompt_03.md
- prompt_04.md
- prompt_05.md
- prompt_06.md
- prompt_07.md
