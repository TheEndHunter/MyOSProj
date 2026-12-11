# SER07 — Core external interrupt routing

**Baseline:** `c13670b06995bd59139f265214627e36dda03f87`

**Prerequisites:** I02, I05  
**Wave:** 8 | **Status:** NOT_STARTED  
**Architecture scope:** `hardware_conditional` (x64, ARM64)

## Objective and scope

Provide the minimum common external-source routing/configuration foundation needed by serial IRQ reception and resource-owned devices. Reuse the existing interrupt source descriptor, completion plan and architecture operations. Implement native IOAPIC routing on x64 and validated GIC SPI routing on ARM64. Do not create a second router, bypass I02 fail-closed completion, or grant device ownership.

## Acceptance criteria

- Validated source IDs, vector allocation, mask/unmask/query, rollback and reserved/duplicate rejection have equivalent contracts.
- x64 MADT IOAPIC ranges/source overrides and ARM64 GICv2/v3 SPI configuration use validated firmware data.
- Timer PPI behavior is preserved. Actual external delivery is reported only when a suitable device is present; unsupported hardware is an explicit SKIP.
- I08 depends on this core and remains responsible for resource ownership, capabilities, PCI routing and safe teardown.
