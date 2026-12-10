# X05 — RISC-V64 architecture implementation planning gate

**Repository checkpoint:** `deedcfe96bd7508e6f178dcd3c72f38d84635527` (2026-12-10 18:54:48 UTC)

**Status:** VERIFICATION_REQUIRED  
**Prerequisites:** P07, U07, P06  
**Unverified prerequisites:** P07, U07, P06  
**Wave:** 13  
**Architecture scope:** `other_architecture` — RISCV64  
**Parity tracking links (not dependencies):** None  
**Canonical task:** [`docs/Tasks/X05-risc-v64-architecture-implementation-planning-gate.md`](https://github.com/TheEndHunter/MyOSProj/blob/deedcfe96bd7508e6f178dcd3c72f38d84635527/docs/Tasks/X05-risc-v64-architecture-implementation-planning-gate.md)

Read [agent contract](../AGENT-CONTRACT.md) and the matching entry of the repository `docs/task-manifest.json` first. The repository task and schema-v2 parity scope override this dispatch copy.

## Agent execution order

1. Open the canonical task at the pinned revision and read its current implementation steps and acceptance tests. Compare HEAD and the working tree; if newer, use the current manifest and evidence.
2. Verify prerequisites; if any are not accepted, report the ID and stop. `VERIFICATION_REQUIRED` means inspect/verify first, not necessarily unimplemented.
3. Inspect current implementation and run targeted checks before making changes. Reuse present code; implement only missing scoped behavior.
4. Run exact applicable architecture checks, report build/runtime results separately, and update the repository task evidence, index and roadmap consistently.

## Earlier detailed implementation notes — subordinate to canonical task

These are retained from the original work pack for continuity; use the current scope supplement and repository task if any step conflicts. Do not re-run completed work or resurrect removed x64 resume-stack designs.

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: Architecture, boot/toolchain docs. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. After x64/ARM64 stable, split actual RISC-V64 implementation into boot/toolchain, trap/interrupt/timer, VM, context switch, user entry/syscall, SMP and DMA/cache tasks
2. define SBI/firmware and supported paging modes
3. request owner approval for target board/emulator before implementing
4. do not reuse x64 assumptions


## Acceptance tests and evidence

- [ ] Detailed target-specific task breakdown and build/boot feasibility evidence.
- [ ] unsupported paths remain explicit.
- [ ] no RISC-V runtime support claim.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.


## Completion

Record changed paths, tested source/commit or diff, build configuration, exact commands, profile, log location, PASS/FAIL/SKIP and limitations. No fake success, broad refactor, unapproved scope expansion or push.
