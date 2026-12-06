# I01 — Exception and interrupt source catalogue

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** B02

**Wave:** 3 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: InterruptArchitecture, InterruptDispatcher, TrapFrameX64, docs. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Define source classes for CPU faults/traps/aborts, NMI/machine check, local timers, IPIs, external IRQ/MSI, software events and syscalls
2. record per-architecture vector/cause, frame fields, acknowledgment, context constraints and default disposition
3. reserve architecture-owned vectors
4. distinguish loadable deferred policy from core entry


## Acceptance tests and evidence

- [ ] Every supported x64 vector has disposition.
- [ ] unknown/reserved source fails safely.
- [ ] document ARM64/RISC-V equivalents as design not enabled.
- [ ] no new user gates.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Consolidated requirements / baseline-specific correction
Distinguish architecture trap vector, portable exception kind, IRQ source, kernel notification and syscall service ID. No shared numeric namespace; document x64/ARM64/x86/RV64 supported or reserved entries.
These corrections take precedence over older overlapping steps above; do not expand scope into named sibling tasks.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#I01
- OS Event Model Design/T01-portable-event-identifiers-and-abi-contracts.md
