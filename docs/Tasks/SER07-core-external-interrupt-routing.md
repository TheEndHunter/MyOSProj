# SER07 — Core external interrupt routing

**Baseline:** `c13670b06995bd59139f265214627e36dda03f87`

**Prerequisites:** I02, I05, I10

**Wave:** 10 | **Status:** NOT_STARTED

## Objective and scope

Provide the minimum common external-source routing/configuration foundation needed by serial IRQ reception and resource-owned devices. Reuse the existing interrupt source descriptor, completion plan and architecture operations. Implement native IOAPIC routing on x64 and validated GICv2/GICv3-family physical SPI routing on ARM64 using the capability contract established by I10. Do not create a second router, bypass I02 fail-closed completion, require GIC virtualization or ITS, or grant device ownership.

## Acceptance criteria

- Validated source IDs, vector allocation, mask/unmask/query, rollback and reserved/duplicate rejection have equivalent contracts.
- x64 MADT IOAPIC ranges/source overrides and ARM64 GICv2/GICv3-family SPI configuration use validated firmware data and capability-gated register access. GICv5, LPIs/ITS and virtual interrupt delivery are outside this task.
- Timer PPI behavior is preserved. Actual external delivery is reported only when a suitable device is present; unsupported hardware is an explicit SKIP.
- I08 depends on this core and remains responsible for resource ownership, capabilities, PCI routing and safe teardown.
