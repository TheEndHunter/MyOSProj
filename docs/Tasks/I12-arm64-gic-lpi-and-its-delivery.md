# I12 — ARM64 GIC LPI and ITS delivery

**Baseline:** `cf9b7fdf1d972720b37606ff4dd3be476ec403e8` | **Prerequisites:** I02, I09, I10 | **Wave:** 10 | **Status:** NOT_STARTED
**Architecture scope:** `paired_backend`; ARM64 only.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement capability-gated ARM64 LPI and ITS delivery for platforms that expose the required GICv3-family components and validated firmware resources. This is an optional message-signaled interrupt extension. Do not make ordinary physical SPI routing, timer delivery, or SER07 depend on LPIs or ITS. Do not interpret absent ITS/LPI support as a successful no-op.

## Acceptance criteria

- [ ] Discover and validate ITS/LPI capabilities, register regions, identifier ranges, collection/target topology, and firmware contracts before enabling any feature.
- [ ] Validate LPI property/pending table sizes, alignment, addressability, ownership, and lifetime with checked arithmetic; prevent DMA or device programming from using unowned or reclaimed memory.
- [ ] Define allocation and ownership for device/event/collection identifiers and translate hardware INTIDs without truncation or collision with software vectors.
- [ ] Implement bounded ITS command submission, synchronization, timeout/error handling, and safe teardown. Unsupported commands, topology, or hardware fail explicitly and leave the device path disabled.
- [ ] Reuse the common source registry, dispatcher, source-aware completion, and capability/security checks; do not expose ITS register access to drivers.
- [ ] Add synthetic capability/range/lifetime diagnostics and runtime tests on a real or emulated platform that supports ITS/LPI. If no such platform is available, retain the implementation as unvalidated rather than claiming runtime support.
- [ ] Re-run GICv2/GICv3 physical baseline profiles to prove optional LPI/ITS support does not regress ordinary interrupts.

## Non-goals

This task does not add GICv5, virtual interrupt delivery, PCI resource ownership, or a dependency from basic SPI routing to MSI/ITS.