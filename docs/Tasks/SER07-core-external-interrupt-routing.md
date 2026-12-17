# SER07 — Core external interrupt routing

**Baseline:** `c13670b06995bd59139f265214627e36dda03f87`

**Prerequisites:** I02, I05, I10

**Wave:** 10 | **Status:** NOT_STARTED

## Objective and scope

Provide the minimum common external-source routing/configuration foundation needed by serial IRQ reception and resource-owned devices. Reuse the existing interrupt source descriptor, completion plan and architecture operations. Implement native IOAPIC routing on x64 and validated GICv2/GICv3-family physical SPI routing on ARM64 using the capability contract established by I10. Do not create a second router, bypass I02 fail-closed completion, require GIC virtualization or ITS, or grant device ownership.

## Capability prerequisite and activation gates

I02 and I05 remain strict complete-task prerequisites. The I10 edge may satisfy SER07 implementation eligibility only through the exact ARM64 `gic.arm64.standard_physical_interrupt_delivery` capability, with interface, implementation, build, emulator-runtime and applicable source-aware security evidence passing. I10's EPPI/ESPI acceptance remains deferred and does not provide evidence for standard SPI routing. The gate permits implementation only after its review; it does not change this task's `NOT_STARTED` status or authorize activation.

Production activation remains disabled until SER07's own x64 and ARM64 implementation, build, synthetic, emulator-runtime and security evidence passes for the applicable requirements. Hardware verification is recorded separately and is required only when the acceptance case needs physical hardware. Keep source validation, masking/rollback, acknowledgment/completion, timer preservation and lifetime/ownership safety fail-closed; implementation eligibility cannot grant interrupt ownership or device permissions.

## Acceptance criteria

- Validated source IDs, vector allocation, mask/unmask/query, rollback and reserved/duplicate rejection have equivalent contracts.
- x64 MADT IOAPIC ranges/source overrides and ARM64 GICv2/GICv3-family SPI configuration use validated firmware data and capability-gated register access. GICv5, LPIs/ITS and virtual interrupt delivery are outside this task.
- Timer PPI behavior is preserved. Actual external delivery is reported only when a suitable device is present; unsupported hardware is an explicit SKIP.
- I08 depends on this core and remains responsible for resource ownership, capabilities, PCI routing and safe teardown.
