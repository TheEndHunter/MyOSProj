# Z06 — RISC-V64 execution and SMP

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** X08, P05, U04

**Wave:** 15 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Assignment: planning only
Produce a short architecture-specific implementation plan, with separate numbered one-patch tasks, prerequisites, exact source anchors and tests. Do not implement the whole epic in this assignment.


## Implementation direction
Implement selected Sv39/Sv48 page ownership and permissions, fence/sfence.vma and instruction coherency; context switch and async trap scheduling, U-mode ECALL/return, then SBI/PLIC/AIA SMP startup and shootdown. Support only validated extensions and ABI, separate assembly/toolchain build.

## Acceptance
- [ ] Real RISC-V64 boot and user execution, trap/ECALL, isolation, multicore wake and TLB tests; mark unsupported configurations.
- [ ] No regression; evidence and limitations documented.

These are later epics, not fully decomposed implementation tickets. Split into one architecture/backend or operation patch before assigning to a small agent.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- OS Event Model Design/F06.md
