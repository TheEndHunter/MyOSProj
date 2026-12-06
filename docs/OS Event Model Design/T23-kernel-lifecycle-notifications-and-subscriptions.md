# T23 — Kernel lifecycle notifications and subscriptions

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T08, T20, T22  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
Existing KernelEvent is a synchronization primitive, not publish/subscribe system.

## Source anchors and likely edit scope
proposed System/Events/SystemEventManager.*; ProcessManager.*; ThreadManager.*; SecurityManager.*; module and device interfaces

## Implementation steps
1. Define event subscription scope and access policy, bounded queues with sequence numbers and overflow/resync markers. Separate kernel-published from module-published namespaces.
2. Implement subscribe/unsubscribe/query/poll/wait and delivery to kernel workers or R2 IPC endpoint. Copy payload; never publish mutable object pointers or sensitive data without access checks.
3. Add hooks after committed process/thread lifecycle transitions, capability grant/revoke, module/driver state and device events when those providers exist. Avoid invoking subscribers under source locks.
4. Use object/resource IDs and timestamps; capture before source object destruction if needed. Handle unsubscribe while delivery in flight and subscriber death.
5. Define low-memory/emergency notification as coalesced preallocated signal; no allocation or blocking in critical paths.

## Acceptance tests / definition of done
- [ ] Subscribers receive ordered committed events; denied scope sees no private event.
- [ ] Overflow marker allows resync, unsubscribe/death drains references; callbacks do not deadlock producer.
- [ ] Process and capability diagnostics unchanged.

## Out of scope / safety boundary
No promise of global total ordering or lossless unbounded queues.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
