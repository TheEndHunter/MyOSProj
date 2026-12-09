# U03 — First isolated x64 user program

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** U01, U02, M04

**Wave:** 9 | **Status:** Verification required / not assigned

**Architecture scope:** `paired_backend`; x64 isolated-user-program acceptance only. U07 provides the ARM64 user-entry counterpart; U08 defines shared trusted syscall context and L05 later gates native launch on both architectures.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: ProcessManager, ThreadManager, architecture entry assembly, test image. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Map tiny known user code and stack with separate permissions, switch to process root and enter via validated IRETQ path
2. use controlled user exception to return to kernel scheduler
3. verify kernel pages inaccessible and user context restored
4. do not enable arbitrary syscalls


## Acceptance tests and evidence

- [ ] User instruction marker observed and expected fault isolated.
- [ ] second process still runs.
- [ ] malformed selectors/stack rejected.
- [ ] no kernel address leakage.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#U03
