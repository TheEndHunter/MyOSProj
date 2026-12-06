# X03 — 32-bit compatibility feasibility and gating

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** U05, L05, D01, U08

**Wave:** 13 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: x64 compatibility mode and future architecture backends, loader, ABI dispatcher. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Specify supported architecture pairs, 32-bit register/pointer/structure handling and address bounds
2. on x64 prototype isolated 32-bit user image only after validated compatibility entry/return
3. ARM64/RISC-V64 support conditional on hardware/toolchain or separately approved emulation
4. R0/R1 remain required native 64-bit


## Acceptance tests and evidence

- [ ] Unsupported 32-bit images rejected.
- [ ] supported fixture proves pointer and return validation.
- [ ] no 32-bit privileged module accepted.
- [ ] no foreign CPU emulation claim.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Consolidated requirements / baseline-specific correction
Separate foreign OS personality from CPU-width compatibility; R2 native architecture only by default, add 32-bit on x64 only with validated entry and marshalling. Never grant a driver foreign syscall interception based on PE/ELF metadata.
These corrections take precedence over older overlapping steps above; do not expand scope into named sibling tasks.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#X03
- Design Driver Interface/Tasks/T28-compatibility-host-abi-and-32-bit-r2.md
- OS Event Model Design/T34-compatibility-abi-providers-and-32-bit-r2-marshalling.md
