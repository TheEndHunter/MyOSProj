# U09 — Native memory, handles and shared-memory services

**Repository checkpoint:** `deedcfe96bd7508e6f178dcd3c72f38d84635527` (2026-12-10 18:54:48 UTC)

**Status:** VERIFICATION_REQUIRED  
**Prerequisites:** U05, O05, H03, U06  
**Unverified prerequisites:** U05, O05, H03, U06  
**Wave:** 14  
**Architecture scope:** `shared` — x64, ARM64  
**Parity tracking links (not dependencies):** None  
**Canonical task:** [`docs/Tasks/U09-native-memory-handles-and-shared-memory-services.md`](https://github.com/TheEndHunter/MyOSProj/blob/deedcfe96bd7508e6f178dcd3c72f38d84635527/docs/Tasks/U09-native-memory-handles-and-shared-memory-services.md)

Read [agent contract](../AGENT-CONTRACT.md) and the matching entry of the repository `docs/task-manifest.json` first. The repository task and schema-v2 parity scope override this dispatch copy.

## Agent execution order

1. Open the canonical task at the pinned revision and read its current implementation steps and acceptance tests. Compare HEAD and the working tree; if newer, use the current manifest and evidence.
2. Verify prerequisites; if any are not accepted, report the ID and stop. `VERIFICATION_REQUIRED` means inspect/verify first, not necessarily unimplemented.
3. Inspect current implementation and run targeted checks before making changes. Reuse present code; implement only missing scoped behavior.
4. Run exact applicable architecture checks, report build/runtime results separately, and update the repository task evidence, index and roadmap consistently.

## Implementation brief (local summary)

Expose per-process typed opaque handles with stale protection, attenuated duplicate/transfer, allocate/free/query/map/unmap/protect with W^X, quotas and rollback; shared backing must not double-free UserPage frames; provide copy alternative, SMP quiescence before reuse; publish native ABI descriptors.

## Acceptance focus

Stale/wrong-type and escalation denied; two-process alias and last release exactly once; bounds/W+X/kernel mappings denied; SMP tests when enabled.

## Completion

Record changed paths, tested source/commit or diff, build configuration, exact commands, profile, log location, PASS/FAIL/SKIP and limitations. No fake success, broad refactor, unapproved scope expansion or push.
