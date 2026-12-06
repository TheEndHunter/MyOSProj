# T25 — Module lifecycle, quiescence and replacement

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T21, T22, T24  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
Existing raw IRQ unregister spins until active callbacks zero; no whole-module drain lifecycle.

## Source anchors and likely edit scope
System/Modules/ModuleRegistry.*, ModuleLoader.*, HandlerRegistry.*; InterruptResources.*; DeferredWork.*; DMA/device APIs

## Implementation steps
1. Implement load/query/configure/suspend/resume/unload state machine and versioned lifecycle callbacks. Core owns transitions; callbacks run passive outside registry lock, with module reference.
2. Quiesce rejects new dispatch, masks sources, stops new DMA, cancels/drains IPC/work/timers and waits bounded time for active callbacks and resource references. Never wait on own callback or free code on timeout.
3. Detach registrations, revoke grants, release device and DMA only after hardware ownership returned; retain quarantined resources if device fails to stop. Free executable pages after all references and CPU execution synchronization (T15 for SMP).
4. Implement update as stage verified replacement, compatibility check, quiesce old, optional bounded state transfer, activate new; atomic service publication with rollback to old if safe. Keep old resident until commit; critical modules reject live replacement.
5. Record explicit failure states and diagnostics; support retry of safe partial teardown.

## Acceptance tests / definition of done
- [ ] Active callback, IRQ storm, pending IPC, DMA timeout and update failure cannot cause use-after-free.
- [ ] Successful unload returns resource counts; timeout leaves module resident/quarantined and rejects new dispatch.
- [ ] Rollback restores old service without duplicate ID; SMP stress once T16 available.

## Out of scope / safety boundary
No hot update of scheduler, emergency paths, active boot storage or core vector/syscall entry.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
