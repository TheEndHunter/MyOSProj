# Z05 — Full native x86 execution

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** X07, U04, L05

**Wave:** 13 | **Status:** Verification required / not assigned

**Architecture scope:** `other_architecture`; x86 planning/runtime scope only. This task does not replace or gate x64/ARM64 parity work.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Assignment: planning only
Produce a short architecture-specific implementation plan, with separate numbered one-patch tasks, prerequisites, exact source anchors and tests. Do not implement the whole epic in this assignment.


## Implementation direction
Choose validated paging mode (including NX policy), implement owned user address spaces and protected kernel mappings, cooperative and async contexts, CPL3 entry/return then native INT or SYSENTER ABI with safe kernel stack. Keep 32-bit privileged drivers native; no silent truncation.

## Acceptance
- [ ] Actual x86 boot, user isolation, timer scheduling, syscall and bad return tests; compile alone insufficient.
- [ ] No regression; evidence and limitations documented.

These are later epics, not fully decomposed implementation tickets. Split into one architecture/backend or operation patch before assigning to a small agent.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- OS Event Model Design/F05.md
