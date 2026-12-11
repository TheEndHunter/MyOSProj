# SER08 — x64 interrupt-driven serial reception

**Baseline:** `c13670b06995bd59139f265214627e36dda03f87`

**Prerequisites:** SER06, SER07  
**Wave:** 9 | **Status:** NOT_STARTED  
**Architecture scope:** `paired_backend` (x64)

## Objective and scope

Register COM1 through the common external interrupt dispatcher and route its validated legacy source (normally IRQ4). Drain the 16550 FIFO within a bounded handler, record errors, enqueue bytes and signal the receive event. Do not issue APIC EOI from the driver or allow polling and IRQ paths to read simultaneously.

## Acceptance criteria

- Actual UART IRQ delivery, wake-up, full-duplex traffic, disable/re-enable, rollback to polling and safe teardown are verified where hardware supports them.
- Handler work is bounded and allocation-free; no duplicate acknowledgement or interrupt storm occurs.
- x64 diagnostics pass. ARM64 parity remains tracked by SER09 and the Phase 2 gate.
