# P08 — IPI transport and core cross-CPU operations

**Repository checkpoint:** `deedcfe96bd7508e6f178dcd3c72f38d84635527` (2026-12-10 18:54:48 UTC)

**Status:** VERIFICATION_REQUIRED  
**Prerequisites:** P02, I02  
**Unverified prerequisites:** P02, I02  
**Wave:** 9  
**Architecture scope:** `paired_backend` — x64  
**Parity tracking links (not dependencies):** P06  
**Canonical task:** [`docs/Tasks/P08-ipi-transport-and-core-cross-cpu-operations.md`](https://github.com/TheEndHunter/MyOSProj/blob/deedcfe96bd7508e6f178dcd3c72f38d84635527/docs/Tasks/P08-ipi-transport-and-core-cross-cpu-operations.md)

Read [agent contract](../AGENT-CONTRACT.md) and the matching entry of the repository `docs/task-manifest.json` first. The repository task and schema-v2 parity scope override this dispatch copy.

## Scope supplement

Shared IPI transport with initial x64 APIC; ARM64 SGI in P06.

## Agent execution order

1. Open the canonical task at the pinned revision and read its current implementation steps and acceptance tests. Compare HEAD and the working tree; if newer, use the current manifest and evidence.
2. Verify prerequisites; if any are not accepted, report the ID and stop. `VERIFICATION_REQUIRED` means inspect/verify first, not necessarily unimplemented.
3. Inspect current implementation and run targeted checks before making changes. Reuse present code; implement only missing scoped behavior.
4. Run exact applicable architecture checks, report build/runtime results separately, and update the repository task evidence, index and roadmap consistently.

## Implementation brief (local summary)

Reserve IPI vectors and validated xAPIC destination delivery; bounded timeout, per-CPU pending bits and sequenced slots; release/acquire payload publication; core reschedule/work/rendezvous/stop/TLB transport; no arbitrary switch or R2 raw IPI.

## Acceptance focus

2/4 CPU ping/ack, ordering, coalescing and offline/timeout; reserved vectors denied; isolated stop safe with preemption disabled; ARM64 SGI in P06.

## Completion

Record changed paths, tested source/commit or diff, build configuration, exact commands, profile, log location, PASS/FAIL/SKIP and limitations. No fake success, broad refactor, unapproved scope expansion or push.
