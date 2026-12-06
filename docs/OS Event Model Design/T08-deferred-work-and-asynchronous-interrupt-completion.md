# T08 — Deferred work and asynchronous interrupt completion

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T02, T07  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
ThreadManager::SignalEvent is allocation-free and safe for maskable IRQ; fixed-capacity scheduler provides event waits and timed waits.

## Source anchors and likely edit scope
LibKernel/System/Interrupts/; System/Processes/ThreadManager.*; proposed DeferredWork.*

## Implementation steps
1. Implement bounded preallocated work queue with owner reference, callback/token, source and cancellation state. Initially single-CPU implementation; define per-CPU storage interface for T13.
2. Top half may enqueue and signal a worker without allocation or blocking. Worker runs in passive thread context, releases references on every result. Queue-full policy masks affected level source or records coalesced/overflow event, never silently loses mandatory completion.
3. Add one-shot completion token tied to IRQ resource, owner and registration lifetime. Reject wrong owner, duplicate, stale and expired completion. Complete/unmask only when device policy permits.
4. Provide cancel/drain operation for teardown, not callable from its own callback. Set bounded worker budget to avoid starving scheduler.
5. Integrate one test device or synthetic IRQ and expose counters; leave existing AHCI behavior intact unless migration is necessary.

## Acceptance tests / definition of done
- [ ] IRQ enqueue cannot allocate or block; queue full and cancellation handled explicitly.
- [ ] Level source remains masked until valid completion; stale token rejected.
- [ ] Worker wake, burst processing and unload drain pass without changing timer scheduling.

## Out of scope / safety boundary
No user-mode delivery yet; do not route scheduler or emergency IPIs through worker.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
