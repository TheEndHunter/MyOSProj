# T03 — Guarded kernel stacks and safe stack ownership

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T00  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
Fixed 16 KiB thread stacks and dedicated x64 RSP0/IST stacks are unguarded. Current VMM exposes user mapping and kernel translation, not a general kernel mapping API.

## Source anchors and likely edit scope
LibKernel/System/Memory/VirtualMemoryManager.h/.cpp; System/Processes/ThreadManager.cpp; System/MemoryManagement/GDT/; Kernel/Kernel.cpp

## Implementation steps
1. Add a kernel-owned stack virtual range allocator and internal map/unmap operations; do not unmap pages from the physical identity map as a substitute for a guarded virtual alias.
2. Allocate a 16 KiB usable stack plus an unmapped guard below it (and upper guard if practical), NX writable usable pages, aligned top, supervisor-only mapping. Preserve page ownership and rollback on allocation/mapping failures.
3. Switch kernel-thread creation and reaping to stack descriptors. Never release the currently executing stack; reclaim only on a different live stack.
4. Provide permanent boot/emergency stack descriptors, guard RSP0/IST stacks after safe handover and reload TSS only through core APIs. Ensure #DF/NMI remain independent emergency stacks.
5. Implement x64 first; ARM64 uses the same interface when its VMM backend is ready. Until T15, do not claim shared kernel mapping changes are SMP-safe.

## Acceptance tests / definition of done
- [ ] Verify usable PTE permissions and guard pages via translation, capacity and rollback tests.
- [ ] Opt-in overflow test triggers controlled guard fault/emergency diagnostics, not silent corruption or reset.
- [ ] Run existing thread reclamation and asynchronous preemption diagnostics.

## Out of scope / safety boundary
Do not enable user processes or reclaim the firmware stack without proof of ownership.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
