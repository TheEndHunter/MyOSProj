# M09 — Move scheduler dispatcher onto a guarded stack

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** M03, S01

**Wave:** 4 | **Status:** Verification required / not assigned

**Architecture scope:** `shared`; preserve the common scheduler-stack ownership/lifetime contract and implement equivalent guarded dispatcher stacks on x64 and ARM64 using each native context-switch backend.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and source anchors
ThreadManager.cpp, CpuArchitecture cooperative switch, KernelStack from M03.

## Implementation steps (in order)
1. Check local checkout for Library 4E.5; reuse existing work.
2. Create a guarded scheduler stack and hold an execution reference before switching from caller to dispatcher; preserve caller context and existing voluntary/async resume target.
3. On Run exit switch back to caller first, then release stack reference and reclaim. Roll back failures without changing active context.
4. Implement the ARM64 equivalent when its guarded-range backend is available; if unavailable, record the exact blocker and follow-up rather than treating x64 completion as shared completion. No AP work is added by this task.

## Acceptance tests
- [ ] On x64 and ARM64, stack-local address lies inside usable range; both guard pages are unmapped.
- [ ] Repeated Run, failed allocation, timed waits and async register diagnostics pass; no stack freed while active.
- [ ] Preserve architecture-specific context and ABI rules; do not claim the shared guarded-stacks checkpoint complete before M03, M08, I05 and M09 criteria pass.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- ARCHITECTURE_ROADMAP.md §33–37 (Library; newer than remote, verify first)
- KERNEL_EXECUTION_ROADMAP.md
