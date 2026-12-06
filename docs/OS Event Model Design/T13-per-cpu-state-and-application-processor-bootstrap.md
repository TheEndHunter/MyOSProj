# T13 — Per-CPU state and application processor bootstrap

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T02, T03, T06  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
BootstrapCpuState is global; current scheduler and APIC timer single-CPU. No AP startup.

## Source anchors and likely edit scope
LibKernel/System/Architecture/; Synchronization/Preemption.h; Interrupts/InterruptArchitecture.*; System/MemoryManagement/GDT/; Kernel/Kernel.cpp

## Implementation steps
1. Enumerate enabled CPUs from validated ACPI MADT on x64; map sparse APIC IDs to dense kernel CPU IDs, reject duplicates and unsupported topology. Keep max CPU count bounded.
2. Define PerCpu record with ID, online state, kernel stack, TSS/GDT, interrupt nesting, preemption state, current thread/address-space reference and local queue. Provide CurrentCpu accessor safe before/after initialization and on interrupt entry.
3. Replace BootstrapCpuState accessor with per-CPU lookup while retaining early BSP fallback. Ensure CPU-local accesses cannot migrate mid-operation; audit spinlock preemption accounting.
4. Implement x64 AP startup using core-owned trampoline, low-memory reservation, per-AP stack and validated INIT/SIPI sequence; wait bounded time for online handshake and record failed APs. Establish GDT/TSS/IDT, local APIC and supported extended-state configuration on each AP.
5. Bring APs online into a controlled idle/diagnostic loop, not scheduler. Ensure shared page tables contain needed stacks before AP start; prohibit dynamic kernel mapping changes until T15.
6. Default to -smp 1 until explicit boot option enabled; no scheduler AP execution yet.

## Acceptance tests / definition of done
- [ ] QEMU -smp 1/2/4 boots; every online CPU has distinct stack and per-CPU state and reports unique IDs.
- [ ] AP timeout leaves unavailable CPU offline; BSP remains functional.
- [ ] Changing one CPU preemption depth does not affect another; single-CPU diagnostics unchanged.

## Out of scope / safety boundary
No application thread migration, TLB shootdown or CPU hotplug.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
