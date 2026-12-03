# Kernel Execution and Architecture Roadmap

## Current checkpoint

Phase 4 is in progress. The kernel now separates physical page allocation from small-object heap allocation. Phase 5 storage work has not started.

### Implemented foundations

- `PageAllocator` owns physical 4 KiB page ranges and serializes its free-list mutations.
- `KernelHeapAllocator` obtains page arenas, supports 16-byte-aligned small allocations, splits and coalesces blocks, and returns fully free secondary arenas to the page allocator.
- The kernel allocator facade routes object allocations through the heap while preserving explicit page allocation methods for DMA and other page-aligned clients.
- Spin locks use architecture-appropriate pause/yield hints for x86, x64, and ARM64.
- Existing x86/x64 GDT and interrupt/APIC implementations remain architecture-specific behind the current GDT and interrupt-facing interfaces.

### Explicitly unsupported or incomplete

- The bootstrap page allocator still assumes the bootloader's initial direct physical mapping. Virtual mapping, page-table ownership, TLB invalidation, and process address spaces are not implemented.
- There is no dedicated DMA allocator, cache-maintenance API, or architecture-independent physical/virtual memory manager.
- ARM64 interrupt-controller setup and interrupt entry are not implemented; its current kernel path does not initialize the x86 APIC implementation.
- Context switching, syscall entry, privilege transitions, CPU idle/halt, and multiprocessor startup are not implemented.
- RISC-V64 remains future work; no success-returning architecture placeholders are used.

### Validation at this checkpoint

- LibKernel and Kernel x64 Debug builds succeeded after the allocator split.
- `clang-cl` successfully compiled the changed spin lock and allocator translation units for an ARM64 target. This is a syntax check, not a full MSVC ARM64 project build or runtime test.
- Runtime boot and allocation stress tests have not been performed.

Phase 4 remains open until the architecture and memory-management interfaces above are designed and implemented or explicitly scoped out in the architecture roadmap. Do not begin Phase 5 before that gate is recorded as complete.
