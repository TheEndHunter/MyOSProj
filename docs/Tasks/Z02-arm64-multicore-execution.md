# Z02 — ARM64 multicore execution

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** P06, U07, P05

**Wave:** 14 | **Status:** Verification required / not assigned

**Architecture scope:** `architecture_planning`; ARM64 multicore follow-on planning only. P06 implements the initial ARM64 backend and P05 is the x64/ARM64 SMP acceptance gate; do not postpone initial ARM64 SMP work until this task.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Assignment: planning only
Produce a short architecture-specific implementation plan, with separate numbered one-patch tasks, prerequisites, exact source anchors and tests. Do not implement the whole epic in this assignment.


## Implementation direction
Implement platform CPU enumeration and PSCI CPU_ON where supported; per-PE stacks/VBAR/GIC redistributor and SGI IPIs; per-CPU timer and idle/wake. Implement TTBR/TLBI shareability barriers and cross-PE synchronization consistent with selected translation regime. Reuse scheduler ownership contract; enable APs only after validation.

## Acceptance
- [ ] After P05 passes, produce decomposed follow-on ARM64 multicore tasks with explicit prerequisites, source anchors, acceptance criteria and hardware/tooling limitations.
- [ ] Distinguish planning from implementation/runtime evidence; do not claim unsupported PSCI/GIC functionality or defer initial SMP backend requirements from P06/P05.

These are later epics, not fully decomposed implementation tickets. Split into one architecture/backend or operation patch before assigning to a small agent.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- OS Event Model Design/F02.md
