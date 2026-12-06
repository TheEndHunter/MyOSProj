# S06 — Process exit and fault cleanup state machine

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** S04, S05

**Wave:** 6 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: ProcessManager, ThreadManager, SecurityManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Add running/exiting/zombie/reaped states
2. reject new resource acquisition after exiting, stop threads and drain in-flight work
3. call registered bounded cleanup hooks outside process locks
4. revoke grants, release mappings only after active CPUs leave, handle child policy explicitly (initially reparent or documented controlled termination)


## Acceptance tests and evidence

- [ ] Normal and forced exit release resources once.
- [ ] concurrent exit idempotent, new acquisition denied, retryable teardown, child behavior tested.
- [ ] kernel never waits for exited GC.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#S06
- OS Event Model Design/T10-runnable-process-lifecycle-and-image-binding.md
