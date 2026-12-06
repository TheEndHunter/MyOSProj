# T16 — SMP scheduler and per-CPU timers

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T13, T14, T15  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
Current scheduler shared and explicitly single CPU; per-thread x64 extended state and timed waits already validated.

## Source anchors and likely edit scope
LibKernel/System/Processes/ThreadManager.h/.cpp; Synchronization/Preemption.h; Interrupts/InterruptArchitecture.*; Kernel/Kernel.cpp

## Implementation steps
1. Move current thread, scheduler context, idle state, timer and pending preemption state to PerCpu. Begin with global locked ready queue and explicit Running owner CPU; avoid lock held across context switch.
2. Make thread state transitions, join, block/wake, timed waits, process references and reaping atomic under documented locks. One running owner per thread; enqueue once; no stack release until all CPU references gone.
3. Start AP scheduling after per-CPU timer setup; maintain monotonic global time independent of local ticks. Implement remote wake IPI and race-free idle condition. Preserve safe-boundary checks and extended-state ownership on migration.
4. Add affinity mask and simple round-robin eligible CPU selection; migration only of non-running threads at first. Ensure address-space root switching uses T15 protocol.
5. Keep single-CPU mode selectable; enable multi-CPU user threads only after both user and kernel scheduling tests pass.

## Acceptance tests / definition of done
- [ ] Two/four CPUs execute non-yielding tasks concurrently; no simultaneous ownership of same thread.
- [ ] Remote wait/wake, timed wake, join, migration, preemption disabled, lock stress and repeated teardown tests.
- [ ] Per-thread GPR/RFLAGS/x87/SSE/AVX remain intact across CPU migration; no stale address space.
- [ ] Single-CPU max/qemu64 suites continue passing.

## Out of scope / safety boundary
No NUMA, CPU hotplug or advanced scheduling policy.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
