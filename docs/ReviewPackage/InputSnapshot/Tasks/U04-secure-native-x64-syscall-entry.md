# U04 — Secure native x64 syscall entry

**Repository checkpoint:** `deedcfe96bd7508e6f178dcd3c72f38d84635527` (2026-12-10 18:54:48 UTC)

**Status:** VERIFICATION_REQUIRED  
**Prerequisites:** U03, M04, U08  
**Unverified prerequisites:** U03, M04, U08  
**Wave:** 11  
**Architecture scope:** `paired_backend` — x64  
**Parity tracking links (not dependencies):** U07  
**Canonical task:** [`docs/Tasks/U04-secure-native-x64-syscall-entry.md`](https://github.com/TheEndHunter/MyOSProj/blob/deedcfe96bd7508e6f178dcd3c72f38d84635527/docs/Tasks/U04-secure-native-x64-syscall-entry.md)

Read [agent contract](../AGENT-CONTRACT.md) and the matching entry of the repository `docs/task-manifest.json` first. The repository task and schema-v2 parity scope override this dispatch copy.

## Scope supplement

x64 secure native entry; ARM64 SVC/ERET U07.

## Agent execution order

1. Open the canonical task at the pinned revision and read its current implementation steps and acceptance tests. Compare HEAD and the working tree; if newer, use the current manifest and evidence.
2. Verify prerequisites; if any are not accepted, report the ID and stop. `VERIFICATION_REQUIRED` means inspect/verify first, not necessarily unimplemented.
3. Inspect current implementation and run targeted checks before making changes. Reuse present code; implement only missing scoped behavior.
4. Run exact applicable architecture checks, report build/runtime results separately, and update the repository task evidence, index and roadmap consistently.

## Earlier detailed implementation notes — subordinate to canonical task

These are retained from the original work pack for continuity; use the current scope supplement and repository task if any step conflicts. Do not re-run completed work or resurrect removed x64 resume-stack designs.

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: SyscallDispatcher.h/.cpp, x64 entry assembly, GDT/TSS. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Keep EntryDisabled until full tests ready
2. implement separate architecture entry for one chosen mechanism (initial controlled INT 0x80 or SYSCALL with explicit ABI), save immutable original and separate validated return frame
3. derive caller identity from scheduler, handle stack/flags and complete state
4. decode NativeMyOS only, allow preemptible service context after safe entry


## Acceptance tests and evidence

- [ ] Invalid caller/number/return and bad pointers fail closed.
- [ ] valid get-process-id/exit smoke service works.
- [ ] no unsafe user gate until tests pass.
- [ ] no Linux/Windows claim.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.


## Completion

Record changed paths, tested source/commit or diff, build configuration, exact commands, profile, log location, PASS/FAIL/SKIP and limitations. No fake success, broad refactor, unapproved scope expansion or push.
