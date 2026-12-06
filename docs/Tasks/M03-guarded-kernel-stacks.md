# M03 — Guarded kernel stacks

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** M01

**Wave:** 3 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: VMM, ThreadManager, GDT/TSS setup, x64 async resume stack. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Create a kernel virtual stack allocator with unmapped guard page(s), mapped supervisor NX stack and separate resume/IST stack policy
2. use it for thread stacks first, preserve ABI alignment
3. free only from other context after quiescence
4. document boot stack exceptions


## Acceptance tests and evidence

- [ ] Normal thread/preemption KTests pass.
- [ ] guard access causes expected isolated fatal diagnostic in separate VM.
- [ ] adjacent stacks do not alias.
- [ ] failure injection releases all resources.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Consolidated requirements / baseline-specific correction
Library §35: implement KernelStack with independently owned physical pages, size/alignment validation, zeroed supervisor RW/NX backing, rollback and execution references. Migrate x64 16 KiB thread and separate one-page resume stacks only; BSP transition/IST and scheduler stacks belong to M08/M09. Verify local changes before editing.
These corrections take precedence over older overlapping steps above; do not expand scope into named sibling tasks.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#M03
- OS Event Model Design/T03-guarded-kernel-stacks-and-safe-stack-ownership.md
