# Modules and drivers

Read [Agent contract](AGENT-CONTRACT.md) and [Baseline](BASELINE.md). Assign one task per agent; prerequisites must be completed and validated before integration.

| ID | Task | Prerequisites | Wave |
|---|---|---|---:|
| D01 | [Driver ABI and privilege domain specification](tasks/D01-driver-abi-and-privilege-domain-specification.md) | L08 | 4 |
| D02 | [Static module registry and service table](tasks/D02-static-module-registry-and-service-table.md) | D01, O02 | 8 |
| D03 | [Trusted dynamic module loading](tasks/D03-trusted-dynamic-module-loading.md) | D02, L04, F09 | 9 |
| D04 | [Driver lifecycle quiescence and update](tasks/D04-driver-lifecycle-quiescence-and-update.md) | D02, S04 | 9 |
| D05 | [R2 isolated driver and subsystem hosting](tasks/D05-r2-isolated-driver-and-subsystem-hosting.md) | D03, D04, U06, C02 | 14 |
| D06 | [Loadable exception, interrupt and syscall policy modules](tasks/D06-loadable-exception-interrupt-and-syscall-policy-modules.md) | D02, I04, U05 | 11 |

## Implementation checklist

- [ ] [D01 — Driver ABI and privilege domain specification](tasks/D01-driver-abi-and-privilege-domain-specification.md)
- [ ] [D02 — Static module registry and service table](tasks/D02-static-module-registry-and-service-table.md)
- [ ] [D03 — Trusted dynamic module loading](tasks/D03-trusted-dynamic-module-loading.md)
- [ ] [D04 — Driver lifecycle quiescence and update](tasks/D04-driver-lifecycle-quiescence-and-update.md)
- [ ] [D05 — R2 isolated driver and subsystem hosting](tasks/D05-r2-isolated-driver-and-subsystem-hosting.md)
- [ ] [D06 — Loadable exception, interrupt and syscall policy modules](tasks/D06-loadable-exception-interrupt-and-syscall-policy-modules.md)
