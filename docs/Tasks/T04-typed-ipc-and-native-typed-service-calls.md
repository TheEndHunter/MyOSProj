# T04 — Typed IPC and native typed service calls

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** T03, C02, C03, U06

**Wave:** 14 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: IPC, SyscallDispatcher, RuntimeInterop. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Register versioned interface signatures and bind argument/result types, modes and rights
2. validate typed message against contract before dispatch
3. select copy/blit/marshal/borrow/share/move/proxy/construct
4. enforce per-field limits and rollback attachment on error
5. keep simple native calls fast


## Acceptance tests and evidence

- [ ] Native fixture sends typed process info and buffer.
- [ ] malformed schema and unauthorized transfer denied.
- [ ] copy has no ownership edge.
- [ ] failed call leaves no partial object publication.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#T04
- OS Event Model Design/T31-typed-memory-backed-objects-and-managed-runtime-bridge.md
