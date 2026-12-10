# M04 — Safe user memory copy primitives

**Repository checkpoint:** `deedcfe96bd7508e6f178dcd3c72f38d84635527` (2026-12-10 18:54:48 UTC)

**Status:** VERIFICATION_REQUIRED  
**Prerequisites:** M02, M03, I07  
**Unverified prerequisites:** I07  
**Wave:** 6  
**Architecture scope:** `shared` — x64, ARM64  
**Parity tracking links (not dependencies):** None  
**Canonical task:** [`docs/Tasks/M04-safe-user-memory-copy-primitives.md`](https://github.com/TheEndHunter/MyOSProj/blob/deedcfe96bd7508e6f178dcd3c72f38d84635527/docs/Tasks/M04-safe-user-memory-copy-primitives.md)

Read [agent contract](../AGENT-CONTRACT.md) and the matching entry of the repository `docs/task-manifest.json` first. The repository task and schema-v2 parity scope override this dispatch copy.

## Scope supplement

Equivalent permissions, ranges, lifetime and controlled fault recovery on both.

## Agent execution order

1. Open the canonical task at the pinned revision and read its current implementation steps and acceptance tests. Compare HEAD and the working tree; if newer, use the current manifest and evidence.
2. Verify prerequisites; if any are not accepted, report the ID and stop. `VERIFICATION_REQUIRED` means inspect/verify first, not necessarily unimplemented.
3. Inspect current implementation and run targeted checks before making changes. Reuse present code; implement only missing scoped behavior.
4. Run exact applicable architecture checks, report build/runtime results separately, and update the repository task evidence, index and roadmap consistently.

## Earlier detailed implementation notes — subordinate to canonical task

These are retained from the original work pack for continuity; use the current scope supplement and repository task if any step conflicts. Do not re-run completed work or resurrect removed x64 resume-stack designs.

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


## Completion

Record changed paths, tested source/commit or diff, build configuration, exact commands, profile, log location, PASS/FAIL/SKIP and limitations. No fake success, broad refactor, unapproved scope expansion or push.
