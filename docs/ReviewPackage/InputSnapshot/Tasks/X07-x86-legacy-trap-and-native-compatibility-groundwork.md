# X07 — x86 legacy trap and native compatibility groundwork

**Repository checkpoint:** `deedcfe96bd7508e6f178dcd3c72f38d84635527` (2026-12-10 18:54:48 UTC)

**Status:** VERIFICATION_REQUIRED  
**Prerequisites:** I07, I02, P07  
**Unverified prerequisites:** I07, I02, P07  
**Wave:** 7  
**Architecture scope:** `other_architecture` — x86  
**Parity tracking links (not dependencies):** None  
**Canonical task:** [`docs/Tasks/X07-x86-legacy-trap-and-native-compatibility-groundwork.md`](https://github.com/TheEndHunter/MyOSProj/blob/deedcfe96bd7508e6f178dcd3c72f38d84635527/docs/Tasks/X07-x86-legacy-trap-and-native-compatibility-groundwork.md)

Read [agent contract](../AGENT-CONTRACT.md) and the matching entry of the repository `docs/task-manifest.json` first. The repository task and schema-v2 parity scope override this dispatch copy.

## Agent execution order

1. Open the canonical task at the pinned revision and read its current implementation steps and acceptance tests. Compare HEAD and the working tree; if newer, use the current manifest and evidence.
2. Verify prerequisites; if any are not accepted, report the ID and stop. `VERIFICATION_REQUIRED` means inspect/verify first, not necessarily unimplemented.
3. Inspect current implementation and run targeted checks before making changes. Reuse present code; implement only missing scoped behavior.
4. Run exact applicable architecture checks, report build/runtime results separately, and update the repository task evidence, index and roadmap consistently.

## Implementation brief (local summary)

Replace shared x86 stubs with unique normalized 32-bit frames; integrate present PIC/APIC handling, spurious/EOI and fatal diagnostics; document paging and syscall prerequisites; keep DPL3 disabled.

## Acceptance focus

Win32 compile and actual runtime distinguished; validate frame shapes and unique vectors when boot available; unsupported APIs fail explicitly.

## Completion

Record changed paths, tested source/commit or diff, build configuration, exact commands, profile, log location, PASS/FAIL/SKIP and limitations. No fake success, broad refactor, unapproved scope expansion or push.
