# SMP and architecture

8 tasks; 0 verified. Canonical task specifications linked within each card.

| Task | Status | Wave | Required ISA | Unverified prerequisites |
|---|---|---:|---|---|
| [P07 — Legacy x86 scope and RISC-V64 bootstrap plan](tasks/P07-legacy-x86-scope-and-risc-v64-bootstrap-plan.md) | VERIFICATION_REQUIRED | 4 | x86, RISCV64 | — |
| [P01 — x64 CPU discovery and per-CPU state](tasks/P01-x64-cpu-discovery-and-per-cpu-state.md) | VERIFICATION_REQUIRED | 7 | x64 | I02, S05 |
| [P02 — x64 AP startup and per-CPU interrupt resources](tasks/P02-x64-ap-startup-and-per-cpu-interrupt-resources.md) | VERIFICATION_REQUIRED | 8 | x64 | P01, M08, I06 |
| [P08 — IPI transport and core cross-CPU operations](tasks/P08-ipi-transport-and-core-cross-cpu-operations.md) | VERIFICATION_REQUIRED | 9 | x64 | P02, I02 |
| [P04 — SMP TLB shootdown and address-space quiescence](tasks/P04-smp-tlb-shootdown-and-address-space-quiescence.md) | VERIFICATION_REQUIRED | 10 | x64 | P02, P08 |
| [P03 — SMP scheduler and lock audit](tasks/P03-smp-scheduler-and-lock-audit.md) | VERIFICATION_REQUIRED | 11 | x64 | P02, S08, P04, P08, M09 |
| [P06 — ARM64 SMP and TLB backend](tasks/P06-arm64-smp-and-tlb-backend.md) | VERIFICATION_REQUIRED | 12 | ARM64 | S07, P03, P04 |
| [P05 — SMP time and preemption validation](tasks/P05-smp-time-and-preemption-validation.md) | VERIFICATION_REQUIRED | 13 | x64, ARM64 | P03, P04, P06 |
