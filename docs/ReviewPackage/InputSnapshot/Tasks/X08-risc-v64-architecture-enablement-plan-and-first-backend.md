# X08 — RISC-V64 architecture enablement plan and first backend

**Repository checkpoint:** `deedcfe96bd7508e6f178dcd3c72f38d84635527` (2026-12-10 18:54:48 UTC)

**Status:** VERIFICATION_REQUIRED  
**Prerequisites:** X05, I02  
**Unverified prerequisites:** X05, I02  
**Wave:** 14  
**Architecture scope:** `other_architecture` — RISCV64  
**Parity tracking links (not dependencies):** None  
**Canonical task:** [`docs/Tasks/X08-risc-v64-architecture-enablement-plan-and-first-backend.md`](https://github.com/TheEndHunter/MyOSProj/blob/deedcfe96bd7508e6f178dcd3c72f38d84635527/docs/Tasks/X08-risc-v64-architecture-enablement-plan-and-first-backend.md)

Read [agent contract](../AGENT-CONTRACT.md) and the matching entry of the repository `docs/task-manifest.json` first. The repository task and schema-v2 parity scope override this dispatch copy.

## Agent execution order

1. Open the canonical task at the pinned revision and read its current implementation steps and acceptance tests. Compare HEAD and the working tree; if newer, use the current manifest and evidence.
2. Verify prerequisites; if any are not accepted, report the ID and stop. `VERIFICATION_REQUIRED` means inspect/verify first, not necessarily unimplemented.
3. Inspect current implementation and run targeted checks before making changes. Reuse present code; implement only missing scoped behavior.
4. Run exact applicable architecture checks, report build/runtime results separately, and update the repository task evidence, index and roadmap consistently.

## Implementation brief (local summary)

Establish separate RISC-V toolchain, UEFI/SBI and QEMU virt contract; implement SIE preservation, halt, validated timer, stvec frame and classification; select one supported PLIC/AIA/SBI backend; gate VM/context/U-mode/SMP follow-ons.

## Acceptance focus

Real boot serial/trap/timer/IRQ evidence or explicit blocker; other builds unchanged; unsupported paths fail closed.

## Completion

Record changed paths, tested source/commit or diff, build configuration, exact commands, profile, log location, PASS/FAIL/SKIP and limitations. No fake success, broad refactor, unapproved scope expansion or push.
