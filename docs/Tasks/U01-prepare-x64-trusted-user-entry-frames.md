# U01 — Prepare x64 trusted user entry frames

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** M03, S05, M08, I07, M04

**Wave:** 7 | **Status:** Verification required / not assigned

**Architecture scope:** `paired_backend`; x64 entry-frame preparation only. U07 is the ARM64 counterpart; shared native-execution parity remains subject to the manifest checkpoint gate.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: GDT/TSS, CpuArchitecture, TrapFrameX64, ThreadManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Define distinct kernel-owned entry/return snapshots with asserted offsets, complete enabled CPU state and per-thread kernel stack
2. validate user code/data selectors, canonical RIP/RSP, permitted RFLAGS and mapped executable/writable pages
3. set TSS RSP0 before transition
4. keep public syscall gate disabled


## Acceptance tests and evidence

- [ ] Malformed return context rejected without entering user.
- [ ] assembly offset checks.
- [ ] supervisor mappings not exposed.
- [ ] existing kernel preemption unaffected.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Consolidated requirements / baseline-specific correction
Prepare per-thread trusted kernel entry stack, sanitized user CS/SS/RFLAGS, canonical user RIP/RSP and bounded extended state. Preserve voluntary vs async frame distinction. M08 owns BSP TSS stack migration.
These corrections take precedence over older overlapping steps above; do not expand scope into named sibling tasks.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#U01
- Design Driver Interface/Tasks/T12-native-user-thread-execution-x64.md
- OS Event Model Design/T09-x64-user-mode-context-and-privilege-transitions.md
