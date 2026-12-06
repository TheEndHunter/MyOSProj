# U06 — Process/thread/memory/event native syscalls

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** U05, O03, O05, O06

**Wave:** 13 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: ProcessManager, ThreadManager, VMM, Object/Handle Manager after O02. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Expose minimal create/query/exit, thread wait/yield, VM reserve/commit/protect/release and event create/signal/wait through checked handles and safe copies
2. apply common security policy and timeout semantics
3. never expose kernel pointers or raw privileged operations


## Acceptance tests and evidence

- [ ] User tests success plus cross-process denial, malformed handles, timeout, revoked grant and W^X.
- [ ] process exit cleans resources.
- [ ] no unbounded service work with IRQs disabled.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#U06
- OS Event Model Design/T28-core-native-services-system-time-process-and-thread.md
