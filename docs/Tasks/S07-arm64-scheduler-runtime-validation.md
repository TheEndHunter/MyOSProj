# S07 — ARM64 scheduler runtime validation

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** S02, I05

**Wave:** 5 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: ARM64 CpuArchitecture and ThreadManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. After B03/I05, run cooperative context test before enabling timer preemption
2. verify Q0-Q31, FPCR/FPSR, DAIF and stack alignment
3. implement validated idle/wakeup and timer integration, then asynchronous frame switching as distinct step within this task
4. keep SVE/SME disabled


## Acceptance tests and evidence

- [ ] ARM64 cooperative and preemptive tests each recorded separately.
- [ ] no enabled async path until preservation/deferral tests pass.
- [ ] unsupported features rejected.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#S07
- OS Event Model Design/T17-arm64-boot-and-cooperative-runtime-validation.md
