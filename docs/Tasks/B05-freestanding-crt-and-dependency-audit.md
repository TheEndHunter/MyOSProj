# B05 — Freestanding CRT and dependency audit

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** B01

**Wave:** 2 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: LibCPP, LibCommon, LibBoot, LibKernel, project files. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Audit compiler helper declarations, calling conventions, CRT initializer boundaries and stack probes
2. test x86 arithmetic edge cases, memory routines and initializer order
3. verify bootloader does not pull kernel or hosted symbols and kernel does not pull LibBoot
4. measure linker map size before/after targeted property-sheet consolidation


## Acceptance tests and evidence

- [ ] No new unresolved CRT or duplicate macro warnings.
- [ ] initialized static objects run exactly once or are explicitly unsupported.
- [ ] size evidence for changes.
- [ ] compile matrix recorded.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#B05
