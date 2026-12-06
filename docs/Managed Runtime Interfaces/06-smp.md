# SMP and architecture portability

Read [Agent contract](AGENT-CONTRACT.md) and [Baseline](BASELINE.md). Assign one task per agent; prerequisites must be completed and validated before integration.

| ID | Task | Prerequisites | Wave |
|---|---|---|---:|
| P01 | [x64 CPU discovery and per-CPU state](tasks/P01-x64-cpu-discovery-and-per-cpu-state.md) | I02, S05 | 6 |
| P02 | [x64 AP startup and per-CPU interrupt resources](tasks/P02-x64-ap-startup-and-per-cpu-interrupt-resources.md) | P01, M03 | 7 |
| P03 | [SMP scheduler and lock audit](tasks/P03-smp-scheduler-and-lock-audit.md) | P02, S08 | 8 |
| P04 | [SMP TLB shootdown and address-space quiescence](tasks/P04-smp-tlb-shootdown-and-address-space-quiescence.md) | P02, M02 | 8 |
| P05 | [SMP time and preemption validation](tasks/P05-smp-time-and-preemption-validation.md) | P03, P04 | 9 |
| P06 | [ARM64 SMP and TLB backend](tasks/P06-arm64-smp-and-tlb-backend.md) | B03, I05, S07, P03, P04 | 9 |
| P07 | [Legacy x86 scope and RISC-V64 bootstrap plan](tasks/P07-legacy-x86-scope-and-risc-v64-bootstrap-plan.md) | B01, I01 | 4 |

## Implementation checklist

- [ ] [P01 — x64 CPU discovery and per-CPU state](tasks/P01-x64-cpu-discovery-and-per-cpu-state.md)
- [ ] [P02 — x64 AP startup and per-CPU interrupt resources](tasks/P02-x64-ap-startup-and-per-cpu-interrupt-resources.md)
- [ ] [P03 — SMP scheduler and lock audit](tasks/P03-smp-scheduler-and-lock-audit.md)
- [ ] [P04 — SMP TLB shootdown and address-space quiescence](tasks/P04-smp-tlb-shootdown-and-address-space-quiescence.md)
- [ ] [P05 — SMP time and preemption validation](tasks/P05-smp-time-and-preemption-validation.md)
- [ ] [P06 — ARM64 SMP and TLB backend](tasks/P06-arm64-smp-and-tlb-backend.md)
- [ ] [P07 — Legacy x86 scope and RISC-V64 bootstrap plan](tasks/P07-legacy-x86-scope-and-risc-v64-bootstrap-plan.md)
