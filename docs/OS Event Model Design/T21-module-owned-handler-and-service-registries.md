# T21 — Module-owned handler and service registries

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T06, T08, T20  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
Existing vector registry has active callback counts but no module ownership; syscall scaffold disabled until T12.

## Source anchors and likely edit scope
InterruptDispatcher.*; ExceptionDispatcher.*; SyscallDispatcher.*; proposed System/Modules/HandlerRegistry.*, ServiceRegistry.*

## Implementation steps
1. Keep separate typed dispatch paths; implement shared module reference/lifetime infrastructure. Registration descriptor uses version/size, module ID (derived from trusted caller), handler kind, logical ID/resource, ABI/architecture, allowed context, capabilities and native callback or IPC endpoint.
2. Use core-owned copied descriptors; reject unsupported disposition, ID collision, reserved core IDs and invalid executable callback range. Do not allow caller to supply arbitrary privilege/owner.
3. Add registered -> quiescing -> detached state; atomically obtain active reference before releasing registry lock; invoke outside lock; release reference on all paths. Critical handlers cannot be replaced or unloaded.
4. Support scoped IRQ registration via T07, exception policy/notification via T11 and native services via T12 when available. Until dependencies ready, reject unsupported categories rather than pretending installed.
5. Add passive query/enumerate and exact removal; self-removal returns WouldDeadlock or defers. Keep provider ID stable across update while instance token prevents stale completion reuse.

## Acceptance tests / definition of done
- [ ] Duplicate/reserved registration denied; callback holds module reference while active.
- [ ] Unregister races dispatch, timeout, reentrant registration, wrong owner and stale token tests.
- [ ] Existing IRQ and syscall gates continue correct.

## Out of scope / safety boundary
No dynamic loader or R2 IPC transport; do not introduce a second raw vector registry.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
