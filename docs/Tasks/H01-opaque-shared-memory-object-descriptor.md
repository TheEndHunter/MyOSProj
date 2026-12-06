# H01 — Opaque shared memory object descriptor

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** M05, O02, O05

**Wave:** 9 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: proposed System/Memory/Shared, ObjectManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Create page-backed opaque blocks with requested size, backing handle, owner ProcessId (UINT64), participant index, 32-bit control flags and UINT16 strong/weak counts if capacity permits
2. keep metadata kernel-only
3. use owner kind/state not fake process ID
4. keep mapping/DMA counts in backing subsystem
5. no per-language generation field


## Acceptance tests and evidence

- [ ] Descriptor layout asserted for actual typedefs.
- [ ] allocation size distinct from page-rounded size.
- [ ] payload writes cannot alter descriptor.
- [ ] count limits enforced.
- [ ] no object-heap inspection.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Consolidated requirements / baseline-specific correction
Memory-backed allocation is opaque designated-size bytes; no object generation or required in-band header. Kernel metadata separate; type awareness optional and schema-validated.
These corrections take precedence over older overlapping steps above; do not expand scope into named sibling tasks.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#H01
