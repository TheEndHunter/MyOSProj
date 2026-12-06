# Exceptions and interrupts

Read [Agent contract](AGENT-CONTRACT.md) and [Baseline](BASELINE.md). Assign one task per agent; prerequisites must be completed and validated before integration.

| ID | Task | Prerequisites | Wave |
|---|---|---|---:|
| I01 | [Exception and interrupt source catalogue](tasks/I01-exception-and-interrupt-source-catalogue.md) | B02 | 3 |
| I02 | [Source-aware IRQ acknowledgment](tasks/I02-source-aware-irq-acknowledgment.md) | I01 | 4 |
| I03 | [NMI and fatal exception diagnostics](tasks/I03-nmi-and-fatal-exception-diagnostics.md) | I01, B02 | 4 |
| I04 | [Interrupt module lifetime and deferred dispatch](tasks/I04-interrupt-module-lifetime-and-deferred-dispatch.md) | I01 | 4 |
| I05 | [ARM64 exception entry and GIC](tasks/I05-arm64-exception-entry-and-gic.md) | B03, I01 | 4 |

## Implementation checklist

- [ ] [I01 — Exception and interrupt source catalogue](tasks/I01-exception-and-interrupt-source-catalogue.md)
- [ ] [I02 — Source-aware IRQ acknowledgment](tasks/I02-source-aware-irq-acknowledgment.md)
- [ ] [I03 — NMI and fatal exception diagnostics](tasks/I03-nmi-and-fatal-exception-diagnostics.md)
- [ ] [I04 — Interrupt module lifetime and deferred dispatch](tasks/I04-interrupt-module-lifetime-and-deferred-dispatch.md)
- [ ] [I05 — ARM64 exception entry and GIC](tasks/I05-arm64-exception-entry-and-gic.md)
