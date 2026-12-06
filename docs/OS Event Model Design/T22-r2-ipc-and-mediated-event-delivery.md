# T22 — R2 IPC and mediated event delivery

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T08, T10, T11, T20  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
KernelEvent and timed waits exist; no inspected public IPC/user-event framework.

## Source anchors and likely edit scope
proposed System/IPC/; System/Processes/; ExceptionDispatcher.*; InterruptResources.*; System/Modules/

## Implementation steps
1. Implement bounded kernel-owned channels/endpoints with opaque handles, owner and access mask. Send/receive/reply use copied fixed-width headers and bounded payload; verify handles, length/overflow and user permissions via T05.
2. Provide wait/timeout/cancel and endpoint closure; pending messages hold necessary references, release exactly once; define quota and full-queue behavior. No synchronous call into R2 from IRQ or fault emergency context.
3. Deliver sanitized IRQ event from deferred worker, fault ticket from suspended process and service invocation request from passive caller. Include one-shot correlation token bound to provider/owner/deadline; kernel validates result and completion.
4. Never expose raw trap frame, kernel address, pointer-sized callback or physical address to R2. Handle provider crash and timeout with IRQ masking, request failure and fault fallback.
5. Use message version independent of native bitness; test 32-bit wire layouts without claiming 32-bit execution support.

## Acceptance tests / definition of done
- [ ] Cross-process isolation, invalid handle, overflow, duplicate completion, timeout and endpoint death tests.
- [ ] IRQ top half remains nonblocking; R2 never receives raw frame; faulting thread resumed or terminated according to validated disposition.
- [ ] Quota exhaustion bounded and no leaked references.

## Out of scope / safety boundary
No full general-purpose shared memory or managed heap transfer in this task.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
