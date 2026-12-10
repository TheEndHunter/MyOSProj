# M08 — Migrate BSP RSP0 and IST stacks

**Repository checkpoint:** `deedcfe96bd7508e6f178dcd3c72f38d84635527` (2026-12-10 18:54:48 UTC)

**Status:** VERIFICATION_REQUIRED  
**Prerequisites:** M03  
**Unverified prerequisites:** None  
**Wave:** 4  
**Architecture scope:** `paired_backend` — x64  
**Parity tracking links (not dependencies):** I05  
**Canonical task:** [`docs/Tasks/M08-migrate-bsp-rsp0-and-ist-stacks.md`](https://github.com/TheEndHunter/MyOSProj/blob/deedcfe96bd7508e6f178dcd3c72f38d84635527/docs/Tasks/M08-migrate-bsp-rsp0-and-ist-stacks.md)

Read [agent contract](../AGENT-CONTRACT.md) and the matching entry of the repository `docs/task-manifest.json` first. The repository task and schema-v2 parity scope override this dispatch copy.

## Scope supplement

x64 RSP0/IST only. ARM64 counterpart I05 verified.

## Agent execution order

1. Open the canonical task at the pinned revision and read its current implementation steps and acceptance tests. Compare HEAD and the working tree; if newer, use the current manifest and evidence.
2. Verify prerequisites; if any are not accepted, report the ID and stop. `VERIFICATION_REQUIRED` means inspect/verify first, not necessarily unimplemented.
3. Inspect current implementation and run targeted checks before making changes. Reuse present code; implement only missing scoped behavior.
4. Run exact applicable architecture checks, report build/runtime results separately, and update the repository task evidence, index and roadmap consistently.

## Implementation brief (local summary)

Inspect existing x64 BSP guarded RSP0/IST changes before editing; allocate and pin five distinct 16 KiB supervisor RW/NX stacks with two guards; retain early static fallback; publish live TSS atomically with IRQs masked and restore prior state; pin for BSP lifetime.

## Acceptance focus

Validate all five bounds and guards, injected failure leaves old TSS valid; both x64 QEMU profiles pass. No AP or user entry; ARM64 counterpart I05 already verified.

## Completion

Record changed paths, tested source/commit or diff, build configuration, exact commands, profile, log location, PASS/FAIL/SKIP and limitations. No fake success, broad refactor, unapproved scope expansion or push.
