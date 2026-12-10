# M09 — Move scheduler dispatcher onto a guarded stack

**Repository checkpoint:** `deedcfe96bd7508e6f178dcd3c72f38d84635527` (2026-12-10 18:54:48 UTC)

**Status:** VERIFICATION_REQUIRED  
**Prerequisites:** M03, S01  
**Unverified prerequisites:** S01  
**Wave:** 4  
**Architecture scope:** `shared` — x64, ARM64  
**Parity tracking links (not dependencies):** None  
**Canonical task:** [`docs/Tasks/M09-move-scheduler-dispatcher-onto-a-guarded-stack.md`](https://github.com/TheEndHunter/MyOSProj/blob/deedcfe96bd7508e6f178dcd3c72f38d84635527/docs/Tasks/M09-move-scheduler-dispatcher-onto-a-guarded-stack.md)

Read [agent contract](../AGENT-CONTRACT.md) and the matching entry of the repository `docs/task-manifest.json` first. The repository task and schema-v2 parity scope override this dispatch copy.

## Scope supplement

Both ISAs; existing x64 integration must be verified; ARM64 guarded scheduler stack still unvalidated.

## Recorded evidence

x64 implementation recorded with partial runtime evidence; ARM64 allocator present but dispatcher integration not established.

## Agent execution order

1. Open the canonical task at the pinned revision and read its current implementation steps and acceptance tests. Compare HEAD and the working tree; if newer, use the current manifest and evidence.
2. Verify prerequisites; if any are not accepted, report the ID and stop. `VERIFICATION_REQUIRED` means inspect/verify first, not necessarily unimplemented.
3. Inspect current implementation and run targeted checks before making changes. Reuse present code; implement only missing scoped behavior.
4. Run exact applicable architecture checks, report build/runtime results separately, and update the repository task evidence, index and roadmap consistently.

## Implementation brief (local summary)

Inspect existing x64 guarded scheduler path; allocate guarded dispatcher stack, hold execution reference before switching, preserve caller context; switch off before release, roll back failures; implement equivalent ARM64 integration without duplicating context mechanism.

## Acceptance focus

Stack local lies within guard-bounded usable range on both; repeated Run, allocation failure, wait and asynchronous register tests pass; no active-stack free.

## Completion

Record changed paths, tested source/commit or diff, build configuration, exact commands, profile, log location, PASS/FAIL/SKIP and limitations. No fake success, broad refactor, unapproved scope expansion or push.
