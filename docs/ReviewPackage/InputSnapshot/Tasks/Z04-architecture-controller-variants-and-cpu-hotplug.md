# Z04 — Architecture controller variants and CPU hotplug

**Repository checkpoint:** `deedcfe96bd7508e6f178dcd3c72f38d84635527` (2026-12-10 18:54:48 UTC)

**Status:** VERIFICATION_REQUIRED  
**Prerequisites:** P05, I05, F12  
**Unverified prerequisites:** P05, F12  
**Wave:** 14  
**Architecture scope:** `hardware_conditional` — x64, ARM64  
**Parity tracking links (not dependencies):** None  
**Canonical task:** [`docs/Tasks/Z04-architecture-controller-variants-and-cpu-hotplug.md`](https://github.com/TheEndHunter/MyOSProj/blob/deedcfe96bd7508e6f178dcd3c72f38d84635527/docs/Tasks/Z04-architecture-controller-variants-and-cpu-hotplug.md)

Read [agent contract](../AGENT-CONTRACT.md) and the matching entry of the repository `docs/task-manifest.json` first. The repository task and schema-v2 parity scope override this dispatch copy.

## Scope supplement

Equivalent common behavior on both primary ISAs where hardware is available; report unsupported variants.

## Agent execution order

1. Open the canonical task at the pinned revision and read its current implementation steps and acceptance tests. Compare HEAD and the working tree; if newer, use the current manifest and evidence.
2. Verify prerequisites; if any are not accepted, report the ID and stop. `VERIFICATION_REQUIRED` means inspect/verify first, not necessarily unimplemented.
3. Inspect current implementation and run targeted checks before making changes. Reuse present code; implement only missing scoped behavior.
4. Run exact applicable architecture checks, report build/runtime results separately, and update the repository task evidence, index and roadmap consistently.

## Implementation brief (local summary)

Plan additional controller variants and CPU hotplug; require validated controller capabilities, offline/admission and quiescence protocol; split work for approved hardware.

## Acceptance focus

Controller-specific proof, no new work to offline target, unsupported explicit; preserve regressions.

## Completion

Record changed paths, tested source/commit or diff, build configuration, exact commands, profile, log location, PASS/FAIL/SKIP and limitations. No fake success, broad refactor, unapproved scope expansion or push.
