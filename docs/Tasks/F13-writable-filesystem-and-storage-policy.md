# F13 — Writable filesystem and storage policy

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** F09, F11

**Wave:** 7 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: VFS, block devices, FAT/Ext/exFAT adapters. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Define flush, ordering, write capability and read-only mount defaults
2. first add mock RAM-backed writer to validate create/write/truncate/rename/delete and partial failure
3. then split real FAT, exFAT, Ext writes into follow-up tickets with format-specific crash consistency
4. do not enable production write from this task


## Acceptance tests and evidence

- [ ] RAM-backed write and fault tests pass, existing disks read-only, unsupported writes rejected.
- [ ] follow-up tickets enumerate each filesystem's persistence invariants.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Consolidated requirements / baseline-specific correction
This ticket defines writable filesystem policy and flush/failure contract; F14 implements first bounded write. Do not mark full filesystem write support complete.
These corrections take precedence over older overlapping steps above; do not expand scope into named sibling tasks.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#F13
