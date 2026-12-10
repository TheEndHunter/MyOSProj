# Z06 — RISC-V64 execution and SMP

**Repository checkpoint:** `deedcfe96bd7508e6f178dcd3c72f38d84635527` (2026-12-10 18:54:48 UTC)

**Status:** VERIFICATION_REQUIRED  
**Prerequisites:** X08, P05, U04  
**Unverified prerequisites:** X08, P05, U04  
**Wave:** 15  
**Architecture scope:** `other_architecture` — RISCV64  
**Parity tracking links (not dependencies):** None  
**Canonical task:** [`docs/Tasks/Z06-risc-v64-execution-and-smp.md`](https://github.com/TheEndHunter/MyOSProj/blob/deedcfe96bd7508e6f178dcd3c72f38d84635527/docs/Tasks/Z06-risc-v64-execution-and-smp.md)

Read [agent contract](../AGENT-CONTRACT.md) and the matching entry of the repository `docs/task-manifest.json` first. The repository task and schema-v2 parity scope override this dispatch copy.

## Agent execution order

1. Open the canonical task at the pinned revision and read its current implementation steps and acceptance tests. Compare HEAD and the working tree; if newer, use the current manifest and evidence.
2. Verify prerequisites; if any are not accepted, report the ID and stop. `VERIFICATION_REQUIRED` means inspect/verify first, not necessarily unimplemented.
3. Inspect current implementation and run targeted checks before making changes. Reuse present code; implement only missing scoped behavior.
4. Run exact applicable architecture checks, report build/runtime results separately, and update the repository task evidence, index and roadmap consistently.

## Implementation brief (local summary)

Planning gate for RISC-V execution and SMP after first backend; break down paging, U-mode ECALL, scheduler, IPI and remote TLB quiescence, toolchain and security tests.

## Acceptance focus

Real boot, user isolation, trap/ECALL, multicore wake and TLB evidence required for implementation claim; unsupported explicit.

## Completion

Record changed paths, tested source/commit or diff, build configuration, exact commands, profile, log location, PASS/FAIL/SKIP and limitations. No fake success, broad refactor, unapproved scope expansion or push.
