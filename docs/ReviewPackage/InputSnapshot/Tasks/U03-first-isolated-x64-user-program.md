# U03 — First isolated x64 user program

**Repository checkpoint:** `deedcfe96bd7508e6f178dcd3c72f38d84635527` (2026-12-10 18:54:48 UTC)

**Status:** VERIFICATION_REQUIRED  
**Prerequisites:** U01, U02, M04  
**Unverified prerequisites:** U01, U02, M04  
**Wave:** 9  
**Architecture scope:** `paired_backend` — x64  
**Parity tracking links (not dependencies):** U07  
**Canonical task:** [`docs/Tasks/U03-first-isolated-x64-user-program.md`](https://github.com/TheEndHunter/MyOSProj/blob/deedcfe96bd7508e6f178dcd3c72f38d84635527/docs/Tasks/U03-first-isolated-x64-user-program.md)

Read [agent contract](../AGENT-CONTRACT.md) and the matching entry of the repository `docs/task-manifest.json` first. The repository task and schema-v2 parity scope override this dispatch copy.

## Scope supplement

x64 isolated fixture; ARM64 U07.

## Agent execution order

1. Open the canonical task at the pinned revision and read its current implementation steps and acceptance tests. Compare HEAD and the working tree; if newer, use the current manifest and evidence.
2. Verify prerequisites; if any are not accepted, report the ID and stop. `VERIFICATION_REQUIRED` means inspect/verify first, not necessarily unimplemented.
3. Inspect current implementation and run targeted checks before making changes. Reuse present code; implement only missing scoped behavior.
4. Run exact applicable architecture checks, report build/runtime results separately, and update the repository task evidence, index and roadmap consistently.

## Earlier detailed implementation notes — subordinate to canonical task

These are retained from the original work pack for continuity; use the current scope supplement and repository task if any step conflicts. Do not re-run completed work or resurrect removed x64 resume-stack designs.

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: ProcessManager, ThreadManager, architecture entry assembly, test image. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Map tiny known user code and stack with separate permissions, switch to process root and enter via validated IRETQ path
2. use controlled user exception to return to kernel scheduler
3. verify kernel pages inaccessible and user context restored
4. do not enable arbitrary syscalls


## Acceptance tests and evidence

- [ ] User instruction marker observed and expected fault isolated.
- [ ] second process still runs.
- [ ] malformed selectors/stack rejected.
- [ ] no kernel address leakage.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.


## Completion

Record changed paths, tested source/commit or diff, build configuration, exact commands, profile, log location, PASS/FAIL/SKIP and limitations. No fake success, broad refactor, unapproved scope expansion or push.
