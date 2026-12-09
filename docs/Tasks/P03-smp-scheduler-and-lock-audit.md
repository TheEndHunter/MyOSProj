# P03 — SMP scheduler and lock audit

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** P02, S08, P04, P08, M09

**Wave:** 11 | **Status:** Verification required / not assigned

**Architecture scope:** `paired_backend`; x64 scheduler/lock validation only. Keep the scheduler contract architecture-independent and coordinate the ARM64 backend with P06; P05 is the dual-architecture acceptance gate.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: ThreadManager, SpinLock, Preemption, ProcessManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Move scheduler current context and preemption state per CPU
2. serialize ready queues and thread state ownership, add wake/reschedule IPI, prohibit simultaneous execution of one thread
3. document lock order and IRQ-safe call sites
4. initially no migration while pinned


## Acceptance tests and evidence

- [ ] 2/4 CPU stress proves no double-run, deadlock, lost wake or state corruption.
- [ ] affinity respected.
- [ ] failure keeps unsupported SMP features disabled.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Consolidated requirements / baseline-specific correction
Do not enable simultaneous scheduling until P04 remote TLB lifetime and P08 IPIs validated. Per-CPU current thread, run queues, timer scheduling and affinity; preserve x64 register/extended state and IRQ accounting.
These corrections take precedence over older overlapping steps above; do not expand scope into named sibling tasks.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#P03
- OS Event Model Design/T16-smp-scheduler-and-per-cpu-timers.md
