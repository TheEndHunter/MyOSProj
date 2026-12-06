# M04 — Safe user memory copy primitives

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** M02, M03, I07

**Wave:** 6 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: VMM, ProcessManager, proposed UserMemory.h/.cpp. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Implement CopyFromUser/CopyToUser and bounded string copy using trusted address space and page permission checks
2. validate overflow, every page, direction and user range
3. stabilize mappings during copy and copy input metadata once
4. no arbitrary dereference of user virtual addresses in privileged code


## Acceptance tests and evidence

- [ ] Cross-page success and unmapped, supervisor, readonly, overflow and concurrent unmap failures.
- [ ] zero-length defined.
- [ ] no kernel panic or partial output disclosure.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Consolidated requirements / baseline-specific correction
Depend on classified exception dispatch and guarded stacks. Controlled fault recovery only for annotated copy region and trusted execution context; reject other kernel faults. Snapshot inputs once, never trust caller-provided output pointers.
These corrections take precedence over older overlapping steps above; do not expand scope into named sibling tasks.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#M04
- Design Driver Interface/Tasks/T11-guarded-kernel-stacks-and-trusted-user-memory-copy.md
- OS Event Model Design/T05-fault-recovery-and-user-access-copy-primitives.md
