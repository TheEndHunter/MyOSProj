# T06 — Interrupt controller and source-aware EOI contract

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T01, T02, T04  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
InterruptArchitecture exposes global AcknowledgeInterrupt and MSI message creation. KernelInterruptDispatch sends EOI for vector range 32..254 except 0x80 and schedules after timer EOI.

## Source anchors and likely edit scope
LibKernel/System/Interrupts/InterruptArchitecture.h/.cpp; InterruptDispatcher.cpp; System/IO/PciEcam.*

## Implementation steps
1. Define core-owned interrupt source descriptor: controller identity, hardware ID, allocated vector, trigger, polarity, maskability, affinity, device owner and delivery type. Use distinct hardware source IDs and vectors.
2. Introduce internal controller operations mask/unmask/configure/acknowledge/complete/query; retain current xAPIC code as first backend. Describe controller-specific edge/level completion semantics; for level sources ensure device condition cleared or source masked before completion.
3. Replace range-based EOI with dispatch metadata for actual hardware delivery. Preserve timer order: notify then EOI then safe scheduling. Do not acknowledge software injection, exception or spurious vector incorrectly.
4. Implement vector allocation excluding exceptions, 0x30 timer, 0x80 syscall and 0xFF spurious, plus future IPI reservations from T14. Unknown physical sources are safely masked when identifiable, counted and completed as required; no interrupt storm.
5. Keep legacy register interface only as core/internal compatibility adapter until T07 migrates consumers.

## Acceptance tests / definition of done
- [ ] Fake controller records exact mask/ack/EOI counts for edge, level, unknown and spurious cases.
- [ ] Reserved vector allocation and exhaustion fail without leaks.
- [ ] QEMU local timer and AHCI IRQ diagnostics pass; timer preemption still occurs after EOI.

## Out of scope / safety boundary
Do not implement GIC/PLIC or IOMMU in this task.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
