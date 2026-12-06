# R09 — Minimal .NET port feasibility and native host

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** R01, T06, T08, U06, C04, M06, L07, F10

**Wave:** 16 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: R2 .NET subsystem, external runtime port workspace, native SDK. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Pin a runtime source version and license
2. inventory OS platform dependencies (threads/TLS, VM, clock, files, signals/faults, JIT, unwind, async)
3. first implement native host/PAL smoke with no full CLR claim
4. choose NativeAOT or CoreCLR path by measured feasibility and record missing APIs
5. use known type factories and shared buffer wrappers


## Acceptance tests and evidence

- [ ] Native host runs on MyOS, dependencies matrix and reproducible build steps.
- [ ] managed hello-world only claimed if actually runs.
- [ ] no desktop CLR embedded in R0.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#R09
