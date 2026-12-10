# Interrupts and exceptions

8 tasks; 2 verified. Canonical task specifications linked within each card.

| Task | Status | Wave | Required ISA | Unverified prerequisites |
|---|---|---:|---|---|
| [I01 — Exception and interrupt source catalogue](tasks/I01-exception-and-interrupt-source-catalogue.md) | VERIFIED | 3 | x64 | — |
| [I03 — NMI and fatal exception diagnostics](tasks/I03-nmi-and-fatal-exception-diagnostics.md) | VERIFICATION_REQUIRED | 4 | x64, ARM64 | — |
| [I05 — ARM64 exception entry and GIC](tasks/I05-arm64-exception-entry-and-gic.md) | VERIFIED | 4 | ARM64 | — |
| [I06 — Execution-context tracking and dispatch rules](tasks/I06-execution-context-tracking-and-dispatch-rules.md) | VERIFICATION_REQUIRED | 4 | x64, ARM64 | — |
| [I07 — Split exception dispatch from interrupt dispatch on x64](tasks/I07-split-exception-dispatch-from-interrupt-dispatch-on-x64.md) | VERIFICATION_REQUIRED | 5 | x64, ARM64 | I06 |
| [I02 — Source-aware IRQ acknowledgment](tasks/I02-source-aware-irq-acknowledgment.md) | VERIFICATION_REQUIRED | 6 | x64, ARM64 | I06, I07 |
| [I08 — Resource-owned IRQ registration and PCI routing](tasks/I08-resource-owned-irq-registration-and-pci-routing.md) | VERIFICATION_REQUIRED | 12 | x64, ARM64 | I02, D10, D14 |
| [I04 — Interrupt module lifetime and deferred dispatch](tasks/I04-interrupt-module-lifetime-and-deferred-dispatch.md) | VERIFICATION_REQUIRED | 13 | x64, ARM64 | I08, S04 |
