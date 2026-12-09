# U07 — ARM64 user mode and syscall entry

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** B03, I05, S07, U03, I06, U08

**Wave:** 11 | **Status:** Verification required / not assigned

**Architecture scope:** `paired_backend`; ARM64 only. Consume U08's common trusted context/decoder and authorization contract. This backend does not authorize unrestricted service registration before U05.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: ARM64 CPU/exception backend, ProcessManager, SyscallDispatcher. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Implement EL0 entry/return, SP_EL0 and guarded transition-stack selection, validated SPSR/ELR, SVC decoding and ARM64-specific register capture
2. consume the common U08 syscall context/decoder and reuse generic service authorization
3. test EL0 isolation before enabling SVC


## Acceptance tests and evidence

- [ ] ARM64 user fixture and denied kernel access, SVC smoke and invalid return test.
- [ ] Guarded transition-stack, user-fault recovery and isolated user fixture meet the shared security contract; preserve the common caller identity and authorization from U08.
- [ ] unsupported firmware configuration stays disabled.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Consolidated requirements / baseline-specific correction
ARM64 runtime boot and GIC/timer validation before EL0 transition and SVC entry. Preserve bounded context, no SVE/SME claim; keep unsupported architecture gated.
These corrections take precedence over older overlapping steps above; do not expand scope into named sibling tasks.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#U07
- Design Driver Interface/Tasks/T31-non-x64-native-syscall-and-user-entry.md
- OS Event Model Design/T19-arm64-async-scheduling-and-el0-native-syscalls.md
