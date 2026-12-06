# T02 — Execution-context tracking and dispatch rules

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T01  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
Preemption::CurrentCpuState returns BootstrapCpuState; interrupt scope currently wraps hardware callbacks. Existing scheduling uses DisableDepth, InterruptNesting and pending flag.

## Source anchors and likely edit scope
LibKernel/System/Synchronization/Preemption.h; IrqSpinLock.h; SpinLock.h; LibKernel/System/Interrupts/InterruptDispatcher.cpp

## Implementation steps
1. Introduce context classification for passive thread, syscall, maskable IRQ, synchronous fault and emergency/NMI. Maintain separate nesting and original interrupt state; classify before ordinary dispatch, not only around registered callbacks.
2. Preserve existing preemption accounting and ensure scheduling occurs only after top-level eligible IRQ completion/EOI. No ordinary lock or dynamic allocation in emergency paths.
3. Expose internal CanBlock, CanAllocate and CanSchedule checks; use them at dispatcher/lifecycle boundaries. Treat synchronous kernel faults as nonblocking unless a later explicitly safe recovery path allows it.
4. Ensure accounting updates use balanced scopes and fail closed on overflow/underflow. Keep BootstrapCpuState until T13 supplies per-CPU storage.
5. Document lock ordering and distinguish privilege, execution context and priority; do not pretend software priority numbers configure hardware priorities.

## Acceptance tests / definition of done
- [ ] Test nesting and preemption-disabled scheduling; invalid transitions fail closed.
- [ ] IRQ handlers cannot enter blocking service or unload path; passive worker can.
- [ ] Existing deferred preemption and register/extended-state KTests pass.

## Out of scope / safety boundary
Do not implement SMP or change assembly frame layout.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
