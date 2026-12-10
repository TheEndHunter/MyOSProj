# P01 — x64 CPU discovery and per-CPU state

**Repository checkpoint:** `deedcfe96bd7508e6f178dcd3c72f38d84635527` (2026-12-10 18:54:48 UTC)

**Status:** VERIFICATION_REQUIRED  
**Prerequisites:** I02, S05  
**Unverified prerequisites:** I02, S05  
**Wave:** 7  
**Architecture scope:** `paired_backend` — x64  
**Parity tracking links (not dependencies):** P06  
**Canonical task:** [`docs/Tasks/P01-x64-cpu-discovery-and-per-cpu-state.md`](https://github.com/TheEndHunter/MyOSProj/blob/deedcfe96bd7508e6f178dcd3c72f38d84635527/docs/Tasks/P01-x64-cpu-discovery-and-per-cpu-state.md)

Read [agent contract](../AGENT-CONTRACT.md) and the matching entry of the repository `docs/task-manifest.json` first. The repository task and schema-v2 parity scope override this dispatch copy.

## Scope supplement

x64 discovery and per-CPU state; shared CPU inventory contract; P06 ARM64.

## Recorded evidence

Existing CPU inventory and BSP-local preparation; verify full scoped criteria; not SMP startup.

## Agent execution order

1. Open the canonical task at the pinned revision and read its current implementation steps and acceptance tests. Compare HEAD and the working tree; if newer, use the current manifest and evidence.
2. Verify prerequisites; if any are not accepted, report the ID and stop. `VERIFICATION_REQUIRED` means inspect/verify first, not necessarily unimplemented.
3. Inspect current implementation and run targeted checks before making changes. Reuse present code; implement only missing scoped behavior.
4. Run exact applicable architecture checks, report build/runtime results separately, and update the repository task evidence, index and roadmap consistently.

## Earlier detailed implementation notes — subordinate to canonical task

These are retained from the original work pack for continuity; use the current scope supplement and repository task if any step conflicts. Do not re-run completed work or resurrect removed x64 resume-stack designs.

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: ACPI MADT, CpuArchitecture, Preemption.h, ThreadManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Enumerate enabled CPUs with stable logical indices and APIC IDs
2. define per-CPU stack, TSS, scheduler/current thread, IRQ state and timer metadata
3. replace BootstrapCpuState accessor only when local CPU identity validated
4. keep APs offline initially


## Acceptance tests and evidence

- [ ] Duplicate/invalid MADT entries rejected.
- [ ] single-CPU baseline passes.
- [ ] two simulated CPU records do not share state.
- [ ] unsupported CPU stays offline.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.


## Completion

Record changed paths, tested source/commit or diff, build configuration, exact commands, profile, log location, PASS/FAIL/SKIP and limitations. No fake success, broad refactor, unapproved scope expansion or push.
