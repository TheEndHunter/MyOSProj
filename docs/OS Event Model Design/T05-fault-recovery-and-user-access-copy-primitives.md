# T05 — Fault recovery and user-access copy primitives

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T03, T04  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
VMM translates user addresses but lacks public range/permission validation and fault-safe copy. All x64 faults currently panic at baseline.

## Source anchors and likely edit scope
LibKernel/System/Memory/VirtualMemoryManager.*; System/Processes/ProcessManager.*; ExceptionDispatcher.*; proposed UserAccess.*

## Implementation steps
1. Add internal range walk with overflow-safe end calculation, process user-range and canonical checks, PTE permission validation, and explicit read/write/execute access. Zero length must have a documented rule.
2. Provide bounded CopyFromUser and CopyToUser using pinned/stable mapping references (or serialized mapping lifetime plus nonfaulting physical alias); never hold a spinlock across pageable accesses or dereference raw untrusted pointers. Copy request into kernel storage once to avoid TOCTOU.
3. If using exception fixups, restrict them to registered instruction ranges and verified fault conditions; unknown kernel faults still panic. If using stable alias copies, demonstrate mapping lifetime and permissions and keep exception fixups out of scope.
4. Expose fault resolver interface with explicit unresolved/retry/terminate outcomes. Retry only after verified translation/protection correction; keep demand paging and COW separate future tasks.
5. Ensure no writable executable user mappings, no user access to supervisor ranges, and mapping release cannot race copy.

## Acceptance tests / definition of done
- [ ] Cross-page valid copy; null, overflow, noncanonical, read-only output, unmapped and kernel range rejection.
- [ ] Unmap versus copy lifetime test; failure must not leak or panic.
- [ ] Unknown kernel fault still fatal; recoverable test fault does not alter unrelated context.

## Out of scope / safety boundary
No user syscall entry; no user-supplied physical address or permission override.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
