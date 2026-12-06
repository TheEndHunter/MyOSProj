# H08 — Conservative cross-runtime strong ownership cycle checks

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** H02, O05

**Wave:** 11 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: proposed System/RuntimeInterop/OwnershipGraph, ObjectManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Track declared process/ownership-domain dependency edges only for persistent owning exports, not value copies or ordinary IPC
2. for new edge A->B test B reaches A under graph lock
3. bounded traversal fails closed, reference counts per edge checked
4. remove edges on release/exit, require weak/borrow alternatives
5. document false positives and hidden local graph limits


## Acceptance tests and evidence

- [ ] A->B->A and A->B->C->A rejected including concurrent attempts.
- [ ] weak/copy allowed.
- [ ] unrelated local cycles not inspected.
- [ ] graph capacity/rollback and process exit tested.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#H08
