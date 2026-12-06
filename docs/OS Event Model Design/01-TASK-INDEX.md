# Task index and dependency graph

All dependencies are hard gates for completion, not a requirement to wait before drafting isolated code or tests. Within a wave, tasks can still touch shared files: assign one integration owner for `Kernel.cpp`, project files, dispatcher and security headers, and serialize merges touching the same interface. Rebase after each merge; do not resolve semantic conflicts by dropping tests.

Priority: T00–T16 form the x64 execution/dispatch/SMP critical path; T17–T19 bring ARM64 to validated execution; T20–T33 implement the module and native service framework; T34–T37 are extension tracks; T38 is the integration gate. T20 may start early. T31/T34–T37 are not mandatory dependencies of T38; their own acceptance gates remain open until individually completed.

| ID | Task file | Prerequisites | Track |
|---|---|---|---|
| T00 | [Restore reproducible build and runtime evidence](T00-restore-reproducible-build-and-runtime-evidence.md) | — | Foundation / x64 |
| T01 | [Portable event identifiers and ABI contracts](T01-portable-event-identifiers-and-abi-contracts.md) | T00 | Foundation / x64 |
| T02 | [Execution-context tracking and dispatch rules](T02-execution-context-tracking-and-dispatch-rules.md) | T01 | Foundation / x64 |
| T03 | [Guarded kernel stacks and safe stack ownership](T03-guarded-kernel-stacks-and-safe-stack-ownership.md) | T00 | Foundation / x64 |
| T04 | [Split exception dispatch from interrupt dispatch on x64](T04-split-exception-dispatch-from-interrupt-dispatch-on-x64.md) | T01, T02 | Foundation / x64 |
| T05 | [Fault recovery and user-access copy primitives](T05-fault-recovery-and-user-access-copy-primitives.md) | T03, T04 | Foundation / x64 |
| T06 | [Interrupt controller and source-aware EOI contract](T06-interrupt-controller-and-source-aware-eoi-contract.md) | T01, T02, T04 | Foundation / x64 |
| T07 | [Resource-owned IRQ registration and PCI routing](T07-resource-owned-irq-registration-and-pci-routing.md) | T06 | Foundation / x64 |
| T08 | [Deferred work and asynchronous interrupt completion](T08-deferred-work-and-asynchronous-interrupt-completion.md) | T02, T07 | Foundation / x64 |
| T09 | [x64 user-mode context and privilege transitions](T09-x64-user-mode-context-and-privilege-transitions.md) | T03, T04, T05 | Foundation / x64 |
| T10 | [Runnable process lifecycle and image binding](T10-runnable-process-lifecycle-and-image-binding.md) | T05, T09 | Foundation / x64 |
| T11 | [Recoverable user exceptions and debugger/runtime delivery](T11-recoverable-user-exceptions-and-debugger-runtime-delivery.md) | T04, T05, T10 | Foundation / x64 |
| T12 | [Native x64 syscall entry and trusted ABI dispatch](T12-native-x64-syscall-entry-and-trusted-abi-dispatch.md) | T02, T05, T09, T10 | Foundation / x64 |
| T13 | [Per-CPU state and application processor bootstrap](T13-per-cpu-state-and-application-processor-bootstrap.md) | T02, T03, T06 | Foundation / x64 |
| T14 | [IPI transport and core cross-CPU operations](T14-ipi-transport-and-core-cross-cpu-operations.md) | T06, T13 | Foundation / x64 |
| T15 | [SMP page-table lifetime and TLB shootdown](T15-smp-page-table-lifetime-and-tlb-shootdown.md) | T13, T14, T05 | Foundation / x64 |
| T16 | [SMP scheduler and per-CPU timers](T16-smp-scheduler-and-per-cpu-timers.md) | T13, T14, T15 | Foundation / x64 |
| T17 | [ARM64 boot and cooperative runtime validation](T17-arm64-boot-and-cooperative-runtime-validation.md) | T00 | ARM64 |
| T18 | [ARM64 vector entry, GIC and timer](T18-arm64-vector-entry-gic-and-timer.md) | T01, T02, T06, T17 | ARM64 |
| T19 | [ARM64 async scheduling and EL0 native syscalls](T19-arm64-async-scheduling-and-el0-native-syscalls.md) | T05, T10, T11, T12, T18 | ARM64 |
| T20 | [Core module manifest, trust and registration policy](T20-core-module-manifest-trust-and-registration-policy.md) | T01, T02 | Modules / services |
| T21 | [Module-owned handler and service registries](T21-module-owned-handler-and-service-registries.md) | T06, T08, T20 | Modules / services |
| T22 | [R2 IPC and mediated event delivery](T22-r2-ipc-and-mediated-event-delivery.md) | T08, T10, T11, T20 | Modules / services |
| T23 | [Kernel lifecycle notifications and subscriptions](T23-kernel-lifecycle-notifications-and-subscriptions.md) | T08, T20, T22 | Modules / services |
| T24 | [Validated executable module loading and signatures](T24-validated-executable-module-loading-and-signatures.md) | T10, T20, T21 | Modules / services |
| T25 | [Module lifecycle, quiescence and replacement](T25-module-lifecycle-quiescence-and-replacement.md) | T21, T22, T24 | Modules / services |
| T26 | [On-demand service activation](T26-on-demand-service-activation.md) | T12, T21, T24, T25 | Modules / services |
| T27 | [Device IRQ extensions and DMA isolation](T27-device-irq-extensions-and-dma-isolation.md) | T07, T15, T20 | Modules / services |
| T28 | [Core native services: system, time, process and thread](T28-core-native-services-system-time-process-and-thread.md) | T12, T20 | Modules / services |
| T29 | [Native memory, handles and shared-memory services](T29-native-memory-handles-and-shared-memory-services.md) | T05, T12, T20 | Modules / services |
| T30 | [Synchronization, timers and IPC syscall services](T30-synchronization-timers-and-ipc-syscall-services.md) | T12, T22, T29 | Modules / services |
| T31 | [Typed memory-backed objects and managed runtime bridge](T31-typed-memory-backed-objects-and-managed-runtime-bridge.md) | T22, T29, T30 | Modules / services |
| T32 | [Native security, device and module administration services](T32-native-security-device-and-module-administration-services.md) | T20, T21, T25, T27, T29 | Modules / services |
| T33 | [Filesystem and storage service adapter](T33-filesystem-and-storage-service-adapter.md) | T12, T20, T29 | Modules / services |
| T34 | [Compatibility ABI providers and 32-bit R2 marshalling](T34-compatibility-abi-providers-and-32-bit-r2-marshalling.md) | T12, T21, T22, T28, T29 | Extension |
| T35 | [x86 legacy trap and native compatibility groundwork](T35-x86-legacy-trap-and-native-compatibility-groundwork.md) | T01, T04, T06 | Extension |
| T36 | [RISC-V64 architecture enablement plan and first backend](T36-risc-v64-architecture-enablement-plan-and-first-backend.md) | T01, T06, T17 | Extension |
| T37 | [Subsystem service families and provider contracts](T37-subsystem-service-families-and-provider-contracts.md) | T21, T22, T26, T29 | Extension |
| T38 | [Integration gates and roadmap reconciliation](T38-integration-gates-and-roadmap-reconciliation.md) | T07, T11, T12, T16, T19, T25, T26, T28, T29, T30, T32, T33 | Integration |

## Computed dependency waves

- Wave 0: T00
- Wave 1: T01, T03, T17
- Wave 2: T02
- Wave 3: T04, T20
- Wave 4: T05, T06
- Wave 5: T07, T09, T13, T18, T35, T36
- Wave 6: T08, T10, T14
- Wave 7: T11, T12, T15, T21
- Wave 8: T16, T19, T22, T24, T27, T28, T29
- Wave 9: T23, T25, T30, T33, T34
- Wave 10: T26, T31, T32
- Wave 11: T37, T38

## Suggested agent handoff

Copy the task file plus `00-START-HERE.md`, `02-CATALOGUE.md` and any prerequisite interface documentation into the agent context. Ask it to implement **only** that ticket, report exact evidence and stop at the stated boundaries. Do not feed an entire wave to one small agent.

## Independent optional provider sub-tickets (after T37)

- [T37-NET — Networking](T37-NET.md)
- [T37-GFX — Graphics and display](T37-GFX.md)
- [T37-AUD — Audio](T37-AUD.md)
- [T37-INP — Input](T37-INP.md)
- [T37-PWR — Power and firmware](T37-PWR.md)
- [T37-DBG — Debug and diagnostics](T37-DBG.md)
- [T37-CFG — Configuration](T37-CFG.md)
- [T37-CRYPTO — Cryptography](T37-CRYPTO.md)
- [T37-RES — Resource management](T37-RES.md)
- [T37-VM — Virtualization](T37-VM.md)

## Later follow-on epics (decompose further before assignment)

- [F01 — Demand paging and copy-on-write](F01.md), prerequisites: T05, T10, T11, T15, T33
- [F02 — ARM64 multicore execution](F02.md), prerequisites: T13–T16, T18, T19
- [F03 — Advanced native service completion](F03.md), prerequisites: T28–T33, T37
- [F04 — Architecture controller variants and CPU hotplug](F04.md), prerequisites: T14, T16, T18, T27
- [F05 — Full native x86 execution](F05.md), prerequisites: T35, T05, T10, T12
- [F06 — RISC-V64 execution and SMP](F06.md), prerequisites: T36, T10, T12, T15, T16
