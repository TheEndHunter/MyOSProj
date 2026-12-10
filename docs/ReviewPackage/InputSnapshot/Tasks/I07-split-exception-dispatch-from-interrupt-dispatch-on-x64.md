# I07 — Split exception dispatch from interrupt dispatch on x64

**Repository checkpoint:** `deedcfe96bd7508e6f178dcd3c72f38d84635527` (2026-12-10 18:54:48 UTC)

**Status:** VERIFICATION_REQUIRED  
**Prerequisites:** I01, I06, I05  
**Unverified prerequisites:** I06  
**Wave:** 5  
**Architecture scope:** `shared` — x64, ARM64  
**Parity tracking links (not dependencies):** None  
**Canonical task:** [`docs/Tasks/I07-split-exception-dispatch-from-interrupt-dispatch-on-x64.md`](https://github.com/TheEndHunter/MyOSProj/blob/deedcfe96bd7508e6f178dcd3c72f38d84635527/docs/Tasks/I07-split-exception-dispatch-from-interrupt-dispatch-on-x64.md)

Read [agent contract](../AGENT-CONTRACT.md) and the matching entry of the repository `docs/task-manifest.json` first. The repository task and schema-v2 parity scope override this dispatch copy.

## Scope supplement

Despite title, both ISAs required; separate exception and IRQ dispatch, do not duplicate I05.

## Agent execution order

1. Open the canonical task at the pinned revision and read its current implementation steps and acceptance tests. Compare HEAD and the working tree; if newer, use the current manifest and evidence.
2. Verify prerequisites; if any are not accepted, report the ID and stop. `VERIFICATION_REQUIRED` means inspect/verify first, not necessarily unimplemented.
3. Inspect current implementation and run targeted checks before making changes. Reuse present code; implement only missing scoped behavior.
4. Run exact applicable architecture checks, report build/runtime results separately, and update the repository task evidence, index and roadmap consistently.

## Implementation brief (local summary)

Classify native trap frames into portable exception categories; capture fault address promptly; route exceptions before IRQ lookup, reserve NMI/emergency paths; controlled breakpoint recovery only; protect reserved vectors; keep async and trap frames separate.

## Acceptance focus

Synthetic fault/access classification, controlled breakpoint, fatal no-lock logging; no spurious exception EOI; equivalent ARM64 dispatch tests without duplicating I05.

## Completion

Record changed paths, tested source/commit or diff, build configuration, exact commands, profile, log location, PASS/FAIL/SKIP and limitations. No fake success, broad refactor, unapproved scope expansion or push.
