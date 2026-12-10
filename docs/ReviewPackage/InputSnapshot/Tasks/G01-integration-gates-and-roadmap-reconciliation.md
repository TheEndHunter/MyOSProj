# G01 — Integration gates and roadmap reconciliation

**Repository checkpoint:** `deedcfe96bd7508e6f178dcd3c72f38d84635527` (2026-12-10 18:54:48 UTC)

**Status:** VERIFICATION_REQUIRED  
**Prerequisites:** B02, P05, U06, U07, U09, U10, U11, F10, D16, D17, D18, D15, O06, M09, B08, B09  
**Unverified prerequisites:** P05, U06, U07, U09, U10, U11, F10, D16, D17, D18, D15, O06, M09, B08  
**Wave:** 16  
**Architecture scope:** `shared` — x64, ARM64  
**Parity tracking links (not dependencies):** None  
**Canonical task:** [`docs/Tasks/G01-integration-gates-and-roadmap-reconciliation.md`](https://github.com/TheEndHunter/MyOSProj/blob/deedcfe96bd7508e6f178dcd3c72f38d84635527/docs/Tasks/G01-integration-gates-and-roadmap-reconciliation.md)

Read [agent contract](../AGENT-CONTRACT.md) and the matching entry of the repository `docs/task-manifest.json` first. The repository task and schema-v2 parity scope override this dispatch copy.

## Scope supplement

All checkpoint gates and both regression harnesses; no architecture-specific PASS counted as global coverage.

## Agent execution order

1. Open the canonical task at the pinned revision and read its current implementation steps and acceptance tests. Compare HEAD and the working tree; if newer, use the current manifest and evidence.
2. Verify prerequisites; if any are not accepted, report the ID and stop. `VERIFICATION_REQUIRED` means inspect/verify first, not necessarily unimplemented.
3. Inspect current implementation and run targeted checks before making changes. Reuse present code; implement only missing scoped behavior.
4. Run exact applicable architecture checks, report build/runtime results separately, and update the repository task evidence, index and roadmap consistently.

## Implementation brief (local summary)

Run clean native build and serial matrix from B02/B09, both ISA single-CPU and 2/4 SMP; isolate destructive tests; integrate real user images, invalid syscall/pointers, faults, preemption, IRQ/DMA, module lifecycle, revoke and IPC death; audit ABI and all checkpoint gates.

## Acceptance focus

Exact commit/config/commands/logs and PASS/FAIL/SKIP; independently prove external NMI or mark unverified; no critical lifecycle/security gaps; Phase 4 not closed by storage progress.

## Completion

Record changed paths, tested source/commit or diff, build configuration, exact commands, profile, log location, PASS/FAIL/SKIP and limitations. No fake success, broad refactor, unapproved scope expansion or push.
