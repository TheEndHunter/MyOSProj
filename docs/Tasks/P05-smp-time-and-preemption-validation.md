# P05 — SMP time and preemption validation

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** P03, P04, P06

**Wave:** 13 | **Status:** Verification required / not assigned

**Architecture scope:** `shared`; this is the dual-architecture SMP validation gate for x64 and ARM64. P06 supplies the ARM64 backend; architecture-specific task PASS results do not replace this gate.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: KernelClock, scheduler timers, CPU affinity. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Validate monotonic source across CPUs, prefer verified global source or calibrated synchronized TSC
2. per-CPU timer setup and reschedule delivery
3. stress deadline expiry across migration, extended state and locks
4. document unsupported CPU features


## Acceptance tests and evidence

- [ ] 1-CPU regression and 2/4-CPU monotonic readings, affinity, timed waits, preemption, wakeups and register preservation pass on x64 and ARM64; 8-CPU stress when practical.
- [ ] Remote invalidation and capability expiry cannot be bypassed on migration on either architecture.
- [ ] no enabled backend without evidence.
- [ ] Preserve equivalent CPU lifecycle, memory-lifetime and failure semantics; report hardware-dependent blockers per architecture.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#P05
- Design Driver Interface/Tasks/T32-multiprocessor-foundation-and-scheduler-safety.md
