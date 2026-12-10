# U07 — ARM64 user mode and syscall entry

**Repository checkpoint:** `deedcfe96bd7508e6f178dcd3c72f38d84635527` (2026-12-10 18:54:48 UTC)

**Status:** VERIFICATION_REQUIRED  
**Prerequisites:** B03, I05, S07, U03, I06, U08  
**Unverified prerequisites:** S07, U03, I06, U08  
**Wave:** 11  
**Architecture scope:** `paired_backend` — ARM64  
**Parity tracking links (not dependencies):** U01, U02, U03, U04  
**Canonical task:** [`docs/Tasks/U07-arm64-user-mode-and-syscall-entry.md`](https://github.com/TheEndHunter/MyOSProj/blob/deedcfe96bd7508e6f178dcd3c72f38d84635527/docs/Tasks/U07-arm64-user-mode-and-syscall-entry.md)

Read [agent contract](../AGENT-CONTRACT.md) and the matching entry of the repository `docs/task-manifest.json` first. The repository task and schema-v2 parity scope override this dispatch copy.

## Scope supplement

ARM64 EL0/SVC/ERET, guarded stack, isolated fixture and fault recovery; U08 decoder; U05 services later.

## Agent execution order

1. Open the canonical task at the pinned revision and read its current implementation steps and acceptance tests. Compare HEAD and the working tree; if newer, use the current manifest and evidence.
2. Verify prerequisites; if any are not accepted, report the ID and stop. `VERIFICATION_REQUIRED` means inspect/verify first, not necessarily unimplemented.
3. Inspect current implementation and run targeted checks before making changes. Reuse present code; implement only missing scoped behavior.
4. Run exact applicable architecture checks, report build/runtime results separately, and update the repository task evidence, index and roadmap consistently.

## Earlier detailed implementation notes — subordinate to canonical task

These are retained from the original work pack for continuity; use the current scope supplement and repository task if any step conflicts. Do not re-run completed work or resurrect removed x64 resume-stack designs.

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: ARM64 CPU/exception backend, ProcessManager, SyscallDispatcher. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Implement EL0 entry/return, SP_EL0 and kernel stack selection, validated SPSR/ELR, SVC decoding and architecture-specific register capture
2. reuse generic service authorization
3. test EL0 isolation before enabling SVC


## Acceptance tests and evidence

- [ ] ARM64 user fixture and denied kernel access, SVC smoke and invalid return test.
- [ ] unsupported firmware configuration stays disabled.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.


## Completion

Record changed paths, tested source/commit or diff, build configuration, exact commands, profile, log location, PASS/FAIL/SKIP and limitations. No fake success, broad refactor, unapproved scope expansion or push.
