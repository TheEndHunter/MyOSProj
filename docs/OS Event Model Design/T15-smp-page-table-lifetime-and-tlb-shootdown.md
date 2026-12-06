# T15 — SMP page-table lifetime and TLB shootdown

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T13, T14, T05  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
Current INVLPG/TLBI affects active local CPU only; address space assumes local active root.

## Source anchors and likely edit scope
LibKernel/System/Memory/VirtualMemoryManager.cpp; VirtualMemoryManagerARM64.cpp; ProcessManager.*; proposed TlbShootdown.*

## Implementation steps
1. Track active CPU set and generation/sequence of mapping changes per address space; synchronize activation with invalidation so CPU cannot enter stale root during shootdown.
2. Serialize mapping updates and page-table ownership; publish changed PTE with architecture barriers. Determine target CPUs from active set; send bounded IPI invalidation request, perform local invalidation and wait for acknowledged completion without holding locks needed by IPI handler.
3. Quarantine unmapped frames and page-table pages until every possible stale translation is invalidated; on timeout fail closed, never recycle memory. Handle inactive roots and switching race; preserve existing retry-safe teardown.
4. Apply same protocol to shared kernel mappings and guarded stack changes. x64 first (no PCID); ARM64 backend stays explicit unsupported for SMP until its barriers/TLBI protocol validated.
5. Prevent address-space destruction while any CPU or thread retains active/reference state. Document lock ordering against scheduler and capability locks.

## Acceptance tests / definition of done
- [ ] Two CPUs touch same mapping, unmap/protect on one and verify other cannot access stale mapping.
- [ ] Concurrent activate/unmap and destroy-active-root tests; timeout retains ownership and prevents reuse.
- [ ] Allocator counts restored only after acknowledgement; existing single-CPU VMM tests pass.

## Out of scope / safety boundary
No PCID/ASID optimization or IOMMU invalidation in this task.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
