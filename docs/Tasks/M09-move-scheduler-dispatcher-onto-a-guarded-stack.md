# M09 — Move scheduler dispatcher onto a guarded stack

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** M03, S01

**Wave:** 4 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and source anchors
ThreadManager.cpp, CpuArchitecture cooperative switch, KernelStack from M03.

## Implementation steps (in order)
1. Check local checkout for Library 4E.5; reuse existing work.
2. Create a guarded scheduler stack and hold an execution reference before switching from caller to dispatcher; preserve caller context and existing voluntary/async resume target.
3. On Run exit switch back to caller first, then release stack reference and reclaim. Roll back failures without changing active context.
4. Leave ARM64 unchanged unless its guarded-range backend exists; no AP work.

## Acceptance tests
- [ ] Stack-local address lies inside usable range; both guard pages unmapped.
- [ ] Repeated Run, failed allocation, timed waits and async register diagnostics pass; no stack freed while active.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- ARCHITECTURE_ROADMAP.md §33–37 (Library; newer than remote, verify first)
- KERNEL_EXECUTION_ROADMAP.md
