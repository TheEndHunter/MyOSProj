# M01 — Virtual address range reservation

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** B01

**Wave:** 2 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: LibKernel/System/Memory/VirtualMemoryManager.h/.cpp, PageAllocator. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Add kernel-owned region records for reserved ranges with checked size and alignment
2. implement reserve/release without allocating data pages, reject overlap and overflow
3. maintain per-address-space region ownership
4. preserve existing UserPage token API


## Acceptance tests and evidence

- [ ] Reserve adjacent ranges, reject overlapping/cross-boundary requests.
- [ ] releasing a reservation with mappings is rejected.
- [ ] rollback on capacity failure leaves state unchanged.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Consolidated requirements / baseline-specific correction
Library §34: reserve supervisor-only ranges in an unused high-half PML4 subtree established before cloning address spaces; map caller-owned NX pages with unmapped guards, reject release while mapped, test stale reservation reuse and visibility in an older clone. Verify whether already implemented locally first.
These corrections take precedence over older overlapping steps above; do not expand scope into named sibling tasks.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#M01
