# SER09 — ARM64 interrupt-driven serial reception

**Baseline:** `c13670b06995bd59139f265214627e36dda03f87`

**Prerequisites:** SER06, SER07  
**Wave:** 9 | **Status:** NOT_STARTED  
**Architecture scope:** `paired_backend` (ARM64)

## Objective and scope

Extend discovered PL011 metadata with validated device-tree interrupt-controller/specifier data and ACPI SPCR interrupt information. Route receive, timeout and error IRQs through the common GIC/dispatcher path; retain polling fallback with explicit ownership transfer.

## Acceptance criteria

- Raw FDT interrupt cells are translated through the referenced interrupt controller; all accessed registers and MMIO ordering are validated.
- GICv2 and GICv3 paths mask, configure, query and safely disable/re-enable the UART source without duplicate EOI.
- Actual delivery and wake-up are tested when available; missing firmware data or device support is reported as an explicit SKIP, never fabricated success.
- ARM64 diagnostics pass. x64 parity remains tracked by SER08 and the Phase 2 gate.
