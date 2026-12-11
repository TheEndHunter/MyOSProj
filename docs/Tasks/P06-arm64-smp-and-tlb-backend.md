# P06 — ARM64 SMP and TLB backend

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** B03, I05, S07, P03, P04, P09

**Wave:** 12 | **Status:** Verification required / not assigned

**Architecture scope:** `paired_backend`; implement and validate the ARM64 mechanism against the shared inventory, startup, IPI, quiescence and scheduler contracts. The SMP parity checkpoint remains open until P05 validates both architectures.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: ARM64 GIC/PSCI, CpuArchitecture, VMM. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

Processor inventory and topology discovery are separated into P09. P06 consumes the verified P09 inventory and does not discover CPUs or define common topology structures.

## Implementation steps (in order)

1. Consume P09's validated processor inventory; implement PSCI startup and SGIs for eligible secondary CPUs.
2. Initialize per-CPU state and local timers, implement architecture TLBI/barriers and the acknowledgment contract.
3. Reuse the common scheduler; do not introduce x64 APIC assumptions.

## Acceptance tests and evidence

- [ ] ARM64 2/4 CPU bring-up, scheduling and remote unmap tested or explicitly blocked.
- [ ] no false SMP support.
- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Execution and stop rules

- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#P06
