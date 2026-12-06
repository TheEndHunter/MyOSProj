# F12 — DMA scatter/gather and IOMMU groundwork

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** F11, P04, D14, I08

**Wave:** 13 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: DMA manager, PCI/device discovery, VMM. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Define device address masks, segments, direction and mapping lifetime
2. implement scatter/gather with bounds and contiguous fallback
3. introduce IOMMU backend contract with explicit Unsupported if absent
4. never grant direct device DMA to untrusted process without enforced isolation


## Acceptance tests and evidence

- [ ] Segment bounds/mask/failure rollback tests.
- [ ] device mapping revoked before page release.
- [ ] no unsupported IOMMU security claim.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Consolidated requirements / baseline-specific correction
Device resource registry D14 and IRQ ownership I08 precede isolation. Without IOMMU, R2 direct DMA denied; use trusted bounce buffers and explicit ownership. No freeing hardware-owned buffers after timeout.
These corrections take precedence over older overlapping steps above; do not expand scope into named sibling tasks.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#F12
- Design Driver Interface/Tasks/T27-dma-resource-isolation-and-safe-mediation.md
- OS Event Model Design/T27-device-irq-extensions-and-dma-isolation.md
