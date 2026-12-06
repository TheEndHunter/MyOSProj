# T05 — Reusable transition stub generation and cache

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** T03, M06

**Wave:** 11 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: R2 runtime adapters, RIE plan cache, executable publication service. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Start with AOT/generated user-mode stubs from verified plans
2. cache key includes source/target schema+version, ABI, architecture/features and provider lifetime
3. invalidate on provider unload/contract change
4. revalidate dynamic rights on privileged call
5. optional user-mode JIT only after W^X
6. no unrestricted kernel JIT


## Acceptance tests and evidence

- [ ] Cached stub matches interpreter result for fixtures.
- [ ] invalidation and revoked grants tested.
- [ ] malformed plan never executes.
- [ ] benchmark first vs cached invocation and baseline copying.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#T05
