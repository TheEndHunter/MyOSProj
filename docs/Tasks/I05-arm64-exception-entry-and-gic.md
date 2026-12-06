# I05 — ARM64 exception entry and GIC

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** B03, I01

**Wave:** 4 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: Architecture ARM64, InterruptArchitecture/Dispatcher, platform discovery. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Add vector table, aligned EL1 stacks, ESR/FAR/ELR/SPSR and register capture
2. validate GIC version/discovery and implement minimal acknowledge/EOI with spurious handling
3. begin with synchronous diagnostic and timer IRQ
4. leave unsupported controller variants explicit


## Acceptance tests and evidence

- [ ] ARM64 boot log proves exception and timer IRQ or blocked with evidence.
- [ ] register preservation tested.
- [ ] no fake success on x64 or unsupported GIC.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#I05
- Design Driver Interface/Tasks/T29-arm64-build-boot-and-interrupt-backend.md
- OS Event Model Design/T18-arm64-vector-entry-gic-and-timer.md
