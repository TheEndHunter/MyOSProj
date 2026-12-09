# P02 — x64 AP startup and per-CPU interrupt resources

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** P01, M03, M08, I06

**Wave:** 8 | **Status:** Verification required / not assigned

**Architecture scope:** `paired_backend`; x64 AP startup and local interrupt-resource backend only. P06 supplies the ARM64 counterpart; this task does not establish shared SMP readiness.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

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

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#P02
- OS Event Model Design/T13-per-cpu-state-and-application-processor-bootstrap.md
