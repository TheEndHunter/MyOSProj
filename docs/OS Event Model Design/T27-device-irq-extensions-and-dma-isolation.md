# T27 — Device IRQ extensions and DMA isolation

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T07, T15, T20  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
Contiguous identity-mapped DMA with explicit ownership and ceiling; no IOMMU, scatter/gather or SMP device quiescence. MSI path exists.

## Source anchors and likely edit scope
System/IO/PciEcam.*; System/IO/Drivers/Ahci.*; interrupt controllers; existing DmaBuffer/CacheMaintenance; proposed IOMMU/DeviceResources

## Implementation steps
1. Add device resource registry for MMIO, port ranges, DMA and IRQ assignment; validate ownership and access, revoke on removal. No unrestricted physical mapping for drivers.
2. Implement MSI-X table validation and bounded vector allocation where hardware supports it; mask entries during programming and teardown. Add IOAPIC/legacy routing completion if T07 deferred it.
3. Extend DMA mapping descriptor with direction, device mask, segments and lifetime; preserve current contiguous fallback. Implement IOMMU backend only for a validated platform (e.g. VT-d) with explicit domain, map/unmap and invalidation completion; otherwise report unsupported and prohibit untrusted bus mastering.
4. Require device quiescence before freeing DMA or reassigning resources; timeout leaves allocation device-owned. Integrate IRQ/deferred completion and hot-unplug state machine.
5. Use controlled disk images to investigate earlier unexplained sector-zero signature discrepancy; log actual sector data/hash and configuration.

## Acceptance tests / definition of done
- [ ] Wrong device/resource access denied; MSI-X bounds and rollback; DMA ownership and timeout tests.
- [ ] With supported IOMMU, device cannot reach outside domain; invalidation before reuse verified. Unsupported platform cannot falsely claim isolation.
- [ ] AHCI read/IRQ regressions and controlled image signature reproducibility.

## Out of scope / safety boundary
No full USB/network/GPU driver; no IOMMU support claims from fake backend.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
