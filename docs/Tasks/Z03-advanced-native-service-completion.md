# Z03 — Advanced native service completion

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** U06, U09, U10, U11, D19

**Wave:** 17 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Assignment: planning only
Produce a short architecture-specific implementation plan, with separate numbered one-patch tasks, prerequisites, exact source anchors and tests. Do not implement the whole epic in this assignment.


## Implementation direction
Use catalogue reserved operations as backlog: advanced memory reserve/commit, file mapping, multi-wait/futex-like address waits, process/thread context and scheduling policy, wall time, configuration and advanced security identity. Assign one operation family per patch with explicit wire layouts, access, resource lifecycle and negative tests; do not change reserved IDs.

## Acceptance
- [ ] Each advertised operation has real user caller, invalid argument, authorization, cancellation/lifetime tests; unimplemented operations remain unavailable.
- [ ] No regression; evidence and limitations documented.

These are later epics, not fully decomposed implementation tickets. Split into one architecture/backend or operation patch before assigning to a small agent.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- OS Event Model Design/F03.md
