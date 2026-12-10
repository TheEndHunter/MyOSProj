# S07 — ARM64 scheduler runtime validation

**Repository checkpoint:** `deedcfe96bd7508e6f178dcd3c72f38d84635527` (2026-12-10 18:54:48 UTC)

**Status:** VERIFICATION_REQUIRED  
**Prerequisites:** S02, I05  
**Unverified prerequisites:** S02  
**Wave:** 5  
**Architecture scope:** `paired_backend` — ARM64  
**Parity tracking links (not dependencies):** S01, S02, S05, S08  
**Canonical task:** [`docs/Tasks/S07-arm64-scheduler-runtime-validation.md`](https://github.com/TheEndHunter/MyOSProj/blob/deedcfe96bd7508e6f178dcd3c72f38d84635527/docs/Tasks/S07-arm64-scheduler-runtime-validation.md)

Read [agent contract](../AGENT-CONTRACT.md) and the matching entry of the repository `docs/task-manifest.json` first. The repository task and schema-v2 parity scope override this dispatch copy.

## Scope supplement

ARM64 full cooperative/preemptive/timed-wait/join/capacity/state coverage still required.

## Recorded evidence

ARM64 initial cooperative and non-yielding preemptive runtime passes; full scheduler criteria not yet met.

## Agent execution order

1. Open the canonical task at the pinned revision and read its current implementation steps and acceptance tests. Compare HEAD and the working tree; if newer, use the current manifest and evidence.
2. Verify prerequisites; if any are not accepted, report the ID and stop. `VERIFICATION_REQUIRED` means inspect/verify first, not necessarily unimplemented.
3. Inspect current implementation and run targeted checks before making changes. Reuse present code; implement only missing scoped behavior.
4. Run exact applicable architecture checks, report build/runtime results separately, and update the repository task evidence, index and roadmap consistently.

## Earlier detailed implementation notes — subordinate to canonical task

These are retained from the original work pack for continuity; use the current scope supplement and repository task if any step conflicts. Do not re-run completed work or resurrect removed x64 resume-stack designs.

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: ARM64 CpuArchitecture and ThreadManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. After B03/I05, run cooperative context test before enabling timer preemption
2. verify Q0-Q31, FPCR/FPSR, DAIF and stack alignment
3. implement validated idle/wakeup and timer integration, then asynchronous frame switching as distinct step within this task
4. keep SVE/SME disabled


## Acceptance tests and evidence

- [ ] ARM64 cooperative and preemptive tests each recorded separately.
- [ ] no enabled async path until preservation/deferral tests pass.
- [ ] unsupported features rejected.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.


## Completion

Record changed paths, tested source/commit or diff, build configuration, exact commands, profile, log location, PASS/FAIL/SKIP and limitations. No fake success, broad refactor, unapproved scope expansion or push.
