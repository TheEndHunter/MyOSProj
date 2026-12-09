# U02 — Recoverable user exceptions

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** U01, S06

**Wave:** 8 | **Status:** Verification required / not assigned

**Architecture scope:** `paired_backend`; x64 user-exception handling only. ARM64 equivalent user-fault recovery is part of U07; do not infer shared exception-delivery parity from this backend alone.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: InterruptDispatcher, KernelPanic, ProcessManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Distinguish user-origin synchronous faults from kernel faults via trusted saved privilege
2. record normalized fault information and route to process termination worker or registered policy
3. keep fatal kernel faults allocation-free
4. provide controlled copy-fault recovery only for approved safe-copy context


## Acceptance tests and evidence

- [ ] User fault fixture terminates only process after U03.
- [ ] kernel fault remains fatal.
- [ ] no arbitrary instruction retry or execution of user callback in R0.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#U02
- OS Event Model Design/T11-recoverable-user-exceptions-and-debugger-runtime-delivery.md
