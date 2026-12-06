# T30 — Synchronization, timers and IPC syscall services

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T12, T22, T29  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
KernelEvent manual reset and timed wait are implemented; no user-visible handles for synchronization.

## Source anchors and likely edit scope
System/Processes/ThreadManager.*; System/IPC/; System/Time/; proposed System/Synchronization/WaitObjects.*

## Implementation steps
1. Wrap manual-reset events in typed refcounted handles. Implement EventCreate/Signal/Reset/Wait and WaitSingle with access checks and deadlines. Define wait object lifetime and close cancellation; never free live waiters.
2. Implement mutex ownership, nonrecursive default, abandoned-owner result and semaphore bounded count with overflow rejection. WaitMultiple and WaitAddress/WakeAddress may be separate future work; do not emulate unsafe semantics.
3. Implement timer objects with monotonic deadlines, cancellation and one-shot/periodic policy, coalescing and bounded queue. Avoid callback from hard IRQ; signal deferred worker.
4. Expose ChannelCreate/Connect/Accept/Close and MessageSend/Receive/Reply/Cancel over T22, with bounded copied payloads, rights and quota. Add completion queue if asynchronous request provider exists.
5. Integrate syscall table with blocking context and safe teardown; test both kernel and CPL3 callers.

## Acceptance tests / definition of done
- [ ] Lost-wake, timeout versus signal, close while waiting, mutex owner death and semaphore overflow tests.
- [ ] IPC wrong handle, duplicate reply and cancellation tests; no leaked refs.
- [ ] Timer cancellation race and monotonic deadlines validated on supported CPU.

## Out of scope / safety boundary
No busy-wait implementation of blocking calls or unbounded wait queues.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
