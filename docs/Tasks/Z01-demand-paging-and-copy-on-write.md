# Z01 — Demand paging and copy-on-write

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** M04, L05, U02, P04, F10

**Wave:** 14 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Assignment: planning only
Produce a short architecture-specific implementation plan, with separate numbered one-patch tasks, prerequisites, exact source anchors and tests. Do not implement the whole epic in this assignment.


## Implementation direction
Define per-range backing and permissions; resolve only eligible user page faults in a safe worker context, pin fault ticket and process; load pages using VFS without holding page table locks, revalidate before map. For COW maintain shared backing refs, copy on write to private page, update PTE and shootdown before releasing previous reference. Handle out-of-memory, cancellation and recursive fault.

## Acceptance
- [ ] Test first access, zero-fill, file-backed page, COW isolation, concurrent fault/unmap, allocation failure and no critical-context I/O.
- [ ] No regression; evidence and limitations documented.

These are later epics, not fully decomposed implementation tickets. Split into one architecture/backend or operation patch before assigning to a small agent.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- OS Event Model Design/F01.md
