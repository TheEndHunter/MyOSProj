# P04 — SMP TLB shootdown and address-space quiescence

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** P02, M02, P08

**Wave:** 10 | **Status:** Verification required / not assigned

**Architecture scope:** `paired_backend`; x64 TLB shootdown/quiescence backend only. P06 supplies the ARM64 TLBI backend; shared SMP acceptance remains incomplete until P05 validates both.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: VMM, CpuArchitecture, APIC/IPI, ProcessManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Track active CPUs per address space under synchronization
2. invalidate changed pages locally and send targeted IPIs, wait for acknowledgments before reuse
3. serialize CPU enter/leave and page changes
4. timeout quarantines pages, never assumes flush


## Acceptance tests and evidence

- [ ] Remote CPU cannot read old mapping after revocation.
- [ ] race with root switch, timeout and offline CPU tested.
- [ ] no free before acknowledgments.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#P04
- OS Event Model Design/T15-smp-page-table-lifetime-and-tlb-shootdown.md
