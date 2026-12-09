# L07 — TLS, CRT and unwind contract

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** L05, L06

**Wave:** 13 | **Status:** Verification required / not assigned

**Architecture scope:** `shared`; preserve the common TLS/CRT/unwind contract across x64 and ARM64, using each native ABI and validating both required architectures.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: Native loader, LibCPP, ThreadManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Define initial and per-thread TLS storage and alignment, ABI-specific TLS initialization
2. run supported user initializers and finalizers in user context
3. document supported unwind metadata and reject unsupported cases
4. do not run user constructors in kernel


## Acceptance tests and evidence

- [ ] Two threads observe independent TLS, initializer ordering and failure cleanup tested.
- [ ] normal exit versus crash distinguished.
- [ ] no unsupported unwind claim.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#L07
