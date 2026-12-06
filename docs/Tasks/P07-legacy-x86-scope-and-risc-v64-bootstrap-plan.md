# P07 — Legacy x86 scope and RISC-V64 bootstrap plan

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** B01, I01

**Wave:** 4 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: Architecture and build configurations, docs. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Keep Win32 compilation where practical
2. document x86 paging/interrupt/scheduler gaps and 32-bit execution policy
3. for RISC-V64 define toolchain, UEFI/SBI, privilege, traps, atomics, Sv39/Sv48, timer and build targets
4. do not enable unsupported code
5. separate future backend implementation into follow-up tickets


## Acceptance tests and evidence

- [ ] Architecture feature matrix and reproducible build probes.
- [ ] no success-returning stubs.
- [ ] explicit owner decision needed before expanding legacy scope.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#P07
- Design Driver Interface/Tasks/T30-x86-and-risc-v-architecture-gaps.md
