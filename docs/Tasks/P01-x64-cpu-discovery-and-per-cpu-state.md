# P01 — x64 CPU discovery and per-CPU state

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** I02, S05

**Wave:** 7 | **Status:** Verification required / not assigned

**Architecture scope:** `paired_backend`; x64 CPU inventory/per-CPU backend only. P06 is the ARM64 backend; preserve the common inventory contract and leave dual-architecture SMP acceptance to P05.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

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

## Consolidated requirements / baseline-specific correction
Library §33: verify bounded firmware CPU inventory, BSP-local GS preemption state and per-slot GDT/TSS preparation. Only BSP online; test malformed ACPI tables, duplicate APIC IDs, disabled entries and inventory with 1/4 vCPUs. No AP startup in this task.
These corrections take precedence over older overlapping steps above; do not expand scope into named sibling tasks.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#P01
