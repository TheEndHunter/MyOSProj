# L05 — Native executable process launch

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** L04, U03, S06, U07

**Wave:** 12 | **Status:** Verification required / not assigned

**Architecture scope:** `shared`; exercise matching native PE/ELF fixtures on x64 and ARM64 with equivalent process binding, isolation, exit and rollback behavior.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: ProcessManager, ThreadManager, image mapper, startup ABI. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Bind loader result to trusted process creation and capabilities
2. build user stack/entry parameters, initial environment and exit route
3. choose PE/ELF native fixture compiled for MyOS
4. rollback on image or thread failure


## Acceptance tests and evidence

- [ ] Native process launches, exits and faults safely on both x64 and ARM64 using architecture-matched fixtures.
- [ ] no leaked pages or process slot.
- [ ] incompatible CPU/ABI denied.
- [ ] Failure rollback and process ownership semantics are equivalent on both required architectures; do not mark launch parity complete with only one backend.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#L05
- Design Driver Interface/Tasks/T20-map-native-r2-executable-and-launch-host.md
