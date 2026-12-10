# U08 — Trusted syscall context and ABI decoder

**Repository checkpoint:** `deedcfe96bd7508e6f178dcd3c72f38d84635527` (2026-12-10 18:54:48 UTC)

**Status:** VERIFICATION_REQUIRED  
**Prerequisites:** U03, M04, I06  
**Unverified prerequisites:** U03, M04, I06  
**Wave:** 10  
**Architecture scope:** `shared` — x64, ARM64  
**Parity tracking links (not dependencies):** None  
**Canonical task:** [`docs/Tasks/U08-trusted-syscall-context-and-abi-decoder.md`](https://github.com/TheEndHunter/MyOSProj/blob/deedcfe96bd7508e6f178dcd3c72f38d84635527/docs/Tasks/U08-trusted-syscall-context-and-abi-decoder.md)

Read [agent contract](../AGENT-CONTRACT.md) and the matching entry of the repository `docs/task-manifest.json` first. The repository task and schema-v2 parity scope override this dispatch copy.

## Scope supplement

Both native register layouts synthetic tests; no active entry or service registration.

## Agent execution order

1. Open the canonical task at the pinned revision and read its current implementation steps and acceptance tests. Compare HEAD and the working tree; if newer, use the current manifest and evidence.
2. Verify prerequisites; if any are not accepted, report the ID and stop. `VERIFICATION_REQUIRED` means inspect/verify first, not necessarily unimplemented.
3. Inspect current implementation and run targeted checks before making changes. Reuse present code; implement only missing scoped behavior.
4. Run exact applicable architecture checks, report build/runtime results separately, and update the repository task evidence, index and roadmap consistently.

## Implementation brief (local summary)

Separate ABI personality and ISA/width; immutable native snapshot, sanitized request, kernel-owned return; decode synthetic x64 and ARM64 frames, validate schemas/handles/user ranges via M04; restrict return registers and clobbers; keep entry disabled.

## Acceptance focus

Correct register mappings on both; invalid ABI/context/number, overflow, handles and forged IP/flags rejected; original snapshot unchanged; no DPL3/MSR enabled.

## Completion

Record changed paths, tested source/commit or diff, build configuration, exact commands, profile, log location, PASS/FAIL/SKIP and limitations. No fake success, broad refactor, unapproved scope expansion or push.
