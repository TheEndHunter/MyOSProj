# M03 — Guarded kernel stacks

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** M01

**Wave:** 3 | **Status:** Verification required / not assigned

**Architecture scope:** `shared`; verify guarded thread-stack implementation and permissions on both x64 and ARM64. Do not make M03 depend on I05; I05 consumes this contract for ARM64 BSP exception/entry stacks. See the manifest gap entry for current ARM64 validation status.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: VMM, ThreadManager, x64 GDT/TSS setup and both architecture stack backends. Paths marked proposed may not exist. Do not implement dependent work packages or unrelated refactors. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Create/reuse a kernel virtual stack allocator with unmapped guard page(s), mapped supervisor NX stack and architecture-appropriate ownership policy; BSP entry/exception stacks and scheduler stacks remain in M08/I05 and M09
2. use it for thread stacks on both x64 and ARM64, preserve each ABI's alignment and ownership rules
3. free only from other context after quiescence
4. document boot stack exceptions


## Acceptance tests and evidence

- [ ] Normal thread/preemption KTests pass on x64 and ARM64.
- [ ] guard access causes expected isolated fatal diagnostic in separate VM.
- [ ] Both architectures demonstrate unmapped guards, supervisor permissions and correct stack lifetime; if ARM64 destructive fault injection depends on I05, record that fixture as blocked without weakening the common stack requirements.
- [ ] adjacent stacks do not alias.
- [ ] failure injection releases all resources.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Consolidated requirements / baseline-specific correction
Library §35: implement KernelStack with independently owned physical pages, size/alignment validation, zeroed supervisor RW/NX backing, rollback and execution references. Preserve the current x64 continuation-based preemption (do not recreate a removed separate resume stack); implement the equivalent guarded thread-stack contract on ARM64. BSP x64 RSP0/IST stacks belong to M08, ARM64 BSP exception/entry stacks to I05, and scheduler stacks on both architectures to M09. Verify local changes before editing.
These corrections take precedence over older overlapping steps above; do not expand scope into named sibling tasks.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#M03
- OS Event Model Design/T03-guarded-kernel-stacks-and-safe-stack-ownership.md
