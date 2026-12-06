# S02 — Timed wait hardening and common time conversions

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** S01

**Wave:** 4 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: ThreadManager.cpp, KernelClock. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Extract checked duration-to-absolute-tick conversion
2. explicitly define zero, overflow, clock unavailable, timeout vs signal ordering and wake cancellation
3. test race at block/switch boundary and use monotonic source not APIC ticks


## Acceptance tests and evidence

- [ ] Boundary and simultaneous signal/timeout tests, no double wake, no lost wake.
- [ ] masked IRQ expiry test passes.
- [ ] unsupported architecture returns explicit error.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Consolidated requirements / baseline-specific correction
Existing timed waits and sleep are implemented in 91232f6; harden and test overflow, zero duration, timeout/signal ordering and no-clock/no-timer statuses. Do not rebuild the existing single-CPU scheduler.
These corrections take precedence over older overlapping steps above; do not expand scope into named sibling tasks.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#S02
