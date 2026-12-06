# T06 — Managed system object factory protocol

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** T02, O03, O04

**Wave:** 10 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: R2 adapters, type registry, native object and async APIs. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Define typed return contract for well-known handle/value types and runtime-specific factory registration
2. adapter constructs wrappers in its own runtime, kernel fills only validated flat writable representation or returns opaque handle
3. keep actual System.Object/java.lang.Object headers and GC write barriers runtime-owned
4. no constructors executed in R0


## Acceptance tests and evidence

- [ ] Mock CLR/JVM factory tests consume thread/process/event/async handles, failed construction closes handle.
- [ ] return of wrong type denied.
- [ ] object wrapper lifetime separate from underlying resource.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Consolidated requirements / baseline-specific correction
Kernel fills flat typed records/buffers only; actual CLR/JVM wrapper construction and reference write barriers run in runtime. No generation embedded in managed allocation; stale handle protection separate.
These corrections take precedence over older overlapping steps above; do not expand scope into named sibling tasks.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#T06
- Design Driver Interface/Tasks/T34-managed-runtime-provider-interface.md
