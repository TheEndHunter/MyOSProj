# P02 — x64 AP startup and per-CPU interrupt resources

**Repository checkpoint:** `deedcfe96bd7508e6f178dcd3c72f38d84635527` (2026-12-10 18:54:48 UTC)

**Status:** VERIFICATION_REQUIRED  
**Prerequisites:** P01, M03, M08, I06  
**Unverified prerequisites:** P01, M08, I06  
**Wave:** 8  
**Architecture scope:** `paired_backend` — x64  
**Parity tracking links (not dependencies):** P06  
**Canonical task:** [`docs/Tasks/P02-x64-ap-startup-and-per-cpu-interrupt-resources.md`](https://github.com/TheEndHunter/MyOSProj/blob/deedcfe96bd7508e6f178dcd3c72f38d84635527/docs/Tasks/P02-x64-ap-startup-and-per-cpu-interrupt-resources.md)

Read [agent contract](../AGENT-CONTRACT.md) and the matching entry of the repository `docs/task-manifest.json` first. The repository task and schema-v2 parity scope override this dispatch copy.

## Scope supplement

x64 AP startup, private interrupt resources; P06 ARM64.

## Agent execution order

1. Open the canonical task at the pinned revision and read its current implementation steps and acceptance tests. Compare HEAD and the working tree; if newer, use the current manifest and evidence.
2. Verify prerequisites; if any are not accepted, report the ID and stop. `VERIFICATION_REQUIRED` means inspect/verify first, not necessarily unimplemented.
3. Inspect current implementation and run targeted checks before making changes. Reuse present code; implement only missing scoped behavior.
4. Run exact applicable architecture checks, report build/runtime results separately, and update the repository task evidence, index and roadmap consistently.

## Earlier detailed implementation notes — subordinate to canonical task

These are retained from the original work pack for continuity; use the current scope supplement and repository task if any step conflicts. Do not re-run completed work or resurrect removed x64 resume-stack designs.

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: CPU startup assembly, APIC, GDT/TSS/IDT, boot reservations. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Reserve startup resources and implement bounded AP bring-up with per-CPU stacks/TSS/IST and feature checks
2. use handshake and timeout
3. keep APs in controlled idle until scheduler ready
4. no AP joins mutable shared structures before publication


## Acceptance tests and evidence

- [ ] QEMU -smp 2 and 4 reports unique online CPUs or explicit offline reason.
- [ ] AP stack and CPU-local state distinct.
- [ ] single-CPU boot unchanged.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.


## Completion

Record changed paths, tested source/commit or diff, build configuration, exact commands, profile, log location, PASS/FAIL/SKIP and limitations. No fake success, broad refactor, unapproved scope expansion or push.
