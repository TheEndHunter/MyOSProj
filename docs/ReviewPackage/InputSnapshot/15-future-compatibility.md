# Compatibility and future work

14 tasks; 0 verified. Canonical task specifications linked within each card.

| Task | Status | Wave | Required ISA | Unverified prerequisites |
|---|---|---:|---|---|
| [X07 — x86 legacy trap and native compatibility groundwork](tasks/X07-x86-legacy-trap-and-native-compatibility-groundwork.md) | VERIFICATION_REQUIRED | 7 | x86 | I07, I02, P07 |
| [X03 — 32-bit compatibility feasibility and gating](tasks/X03-32-bit-compatibility-feasibility-and-gating.md) | VERIFICATION_REQUIRED | 13 | x64, ARM64 | U05, L05, D01, U08 |
| [X05 — RISC-V64 architecture implementation planning gate](tasks/X05-risc-v64-architecture-implementation-planning-gate.md) | VERIFICATION_REQUIRED | 13 | RISCV64 | P07, U07, P06 |
| [Z05 — Full native x86 execution](tasks/Z05-full-native-x86-execution.md) | VERIFICATION_REQUIRED | 13 | x86 | X07, U04, L05 |
| [X08 — RISC-V64 architecture enablement plan and first backend](tasks/X08-risc-v64-architecture-enablement-plan-and-first-backend.md) | VERIFICATION_REQUIRED | 14 | RISCV64 | X05, I02 |
| [Z01 — Demand paging and copy-on-write](tasks/Z01-demand-paging-and-copy-on-write.md) | VERIFICATION_REQUIRED | 14 | x64, ARM64 | M04, L05, U02, P04, F10 |
| [Z02 — ARM64 multicore execution](tasks/Z02-arm64-multicore-execution.md) | VERIFICATION_REQUIRED | 14 | ARM64 | P06, U07, P05 |
| [Z04 — Architecture controller variants and CPU hotplug](tasks/Z04-architecture-controller-variants-and-cpu-hotplug.md) | VERIFICATION_REQUIRED | 14 | x64, ARM64 | P05, F12 |
| [X01 — Windows compatibility subsystem groundwork](tasks/X01-windows-compatibility-subsystem-groundwork.md) | VERIFICATION_REQUIRED | 15 | x64, ARM64 | U05, L05, T04 |
| [X02 — Linux compatibility subsystem groundwork](tasks/X02-linux-compatibility-subsystem-groundwork.md) | VERIFICATION_REQUIRED | 15 | x64, ARM64 | U05, L05, T04 |
| [Z06 — RISC-V64 execution and SMP](tasks/Z06-risc-v64-execution-and-smp.md) | VERIFICATION_REQUIRED | 15 | RISCV64 | X08, P05, U04 |
| [X04 — Future WebAssembly adapter feasibility](tasks/X04-future-webassembly-adapter-feasibility.md) | VERIFICATION_REQUIRED | 16 | x64, ARM64 | T04, R01, M06 |
| [Z03 — Advanced native service completion](tasks/Z03-advanced-native-service-completion.md) | VERIFICATION_REQUIRED | 17 | x64, ARM64 | U06, U09, U10, U11, D19 |
| [X06 — Optional restricted managed privileged runtime research](tasks/X06-optional-restricted-managed-privileged-runtime-research.md) | VERIFICATION_REQUIRED | 19 | x64, ARM64 | R13, D05 |
