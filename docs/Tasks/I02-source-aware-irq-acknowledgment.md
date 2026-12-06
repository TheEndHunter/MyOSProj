# I02 — Source-aware IRQ acknowledgment

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** I01, I06, I07

**Wave:** 6 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Current implementation / gap
InterruptArchitecture exposes global AcknowledgeInterrupt and MSI message creation. KernelInterruptDispatch sends EOI for vector range 32..254 except 0x80 and schedules after timer EOI.

## Source anchors and likely edit scope
LibKernel/System/Interrupts/InterruptArchitecture.h/.cpp; InterruptDispatcher.cpp; System/IO/PciEcam.*

## Implementation steps
1. Define core-owned interrupt source descriptor: controller identity, hardware ID, allocated vector, trigger, polarity, maskability, affinity, device owner and delivery type. Use distinct hardware source IDs and vectors.
2. Introduce internal controller operations mask/unmask/configure/acknowledge/complete/query; retain current xAPIC code as first backend. Describe controller-specific edge/level completion semantics; for level sources ensure device condition cleared or source masked before completion.
3. Replace range-based EOI with dispatch metadata for actual hardware delivery. Preserve timer order: notify then EOI then safe scheduling. Do not acknowledge software injection, exception or spurious vector incorrectly.
4. Implement vector allocation excluding exceptions, 0x30 timer, 0x80 syscall and 0xFF spurious, plus future IPI reservations from P08. Unknown physical sources are safely masked when identifiable, counted and completed as required; no interrupt storm.
5. Keep legacy register interface only as core/internal compatibility adapter until I08 migrates consumers.

## Acceptance tests / definition of done
- [ ] Fake controller records exact mask/ack/EOI counts for edge, level, unknown and spurious cases.
- [ ] Reserved vector allocation and exhaustion fail without leaks.
- [ ] QEMU local timer and AHCI IRQ diagnostics pass; timer preemption still occurs after EOI.

## Out of scope / safety boundary
Do not implement GIC/PLIC or IOMMU in this task.

## Consolidated requirements / baseline-specific correction
Acknowledge only controller-owned IRQs; no EOI for exception, NMI, spurious or reserved syscall 0x80; timer acknowledgement must precede safe scheduling. Preserve existing 0x30 timer.
These corrections take precedence over older overlapping steps above; do not expand scope into named sibling tasks.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#I02
- OS Event Model Design/T06-interrupt-controller-and-source-aware-eoi-contract.md
