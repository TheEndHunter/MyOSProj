# T29 — Native memory, handles and shared-memory services

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T05, T12, T20  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
UserPage move ownership and mapping checks exist; no general user-visible memory or handle table.

## Source anchors and likely edit scope
System/Memory/VirtualMemoryManager.*; System/Processes/ProcessManager.*, SecurityManager.*; proposed System/Objects/HandleTable.*

## Implementation steps
1. Implement per-process opaque handle table with nonreused ID or generation for stale-handle detection (not an object-body generation field); track type, access and reference. Close/duplicate/transfer authorized explicitly.
2. Implement MemoryAllocate/Free/Query and Map/Unmap/Protect as supported, validate ranges/alignment/overflow and W^X, roll back partial allocations, integrate capability policy and quotas. Return virtual ranges, never physical addresses.
3. Add shared memory backing object with explicit ownership/references and mappings per process; permissions restricted on duplication and mapping. Seal or transfer only when writers/maps satisfy defined rules; do not double-free UserPage-owned frames; extend VMM ownership explicitly for shared backing.
4. Add safe copy-based buffer transfer alternative; integrate T15 for SMP before reuse. Keep reserve/commit/file mapping/advanced operations reserved until implemented.
5. Publish native syscall descriptors with versioned ABI and status mapping.

## Acceptance tests / definition of done
- [ ] Stale and wrong-type handles rejected; rights cannot expand during duplicate/transfer.
- [ ] Two processes share intended range only; unmap one retains other, last release frees exactly once; failure injection rolls back.
- [ ] W+X, kernel-range and unauthorized mapping denied; SMP shootdown tests when enabled.

## Out of scope / safety boundary
No direct kernel object layout, physical memory or device mappings in ordinary user API.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
