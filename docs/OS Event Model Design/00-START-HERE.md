# MyOSProj — execution, event dispatch and loadable service work pack

## Baseline

- Repository: [https://github.com/TheEndHunter/MyOSProj](https://github.com/TheEndHunter/MyOSProj)
- Branch: `main`; verified head `91232f6cdc160c54bfc637d217c10fdc7fe4d409` on 6 December 2026.
- Commit: **Add x64 timer preemption and timed waits**, timestamp 2026-12-06 13:16:34 UTC.
- Scope: remaining Phase 4 execution, exceptions, IRQs, syscalls, multicore, loadable R0/R1/R2 handlers and the service catalogue discussed for the OS. Phase 5 storage is included only where needed for image/service loading and interrupt/DMA integration. Full desktop/network/filesystem/CLR/JVM implementation is not included; the subsystem contracts and later architecture tracks are identified rather than described as complete implementations.
- This is a planning audit, not a source change. The author read the GitHub head commit, roadmap files and selected source headers/implementations/project entries at the pinned SHA. No builds or emulator runs were performed by the author; test results below are repository-reported. No GitHub write was made. Source paths outside inspected files are proposed or must be located by the implementing agent.

## What already exists — preserve it

| Area | Baseline evidence | Remaining gap |
|---|---|---|
| x64 trap entry | `System/Interrupts/TrapFrameX64.h` (176-byte offset-asserted frame); unique stubs for 0–254; vector 255 spurious | Recoverable fault routing, guarded/per-CPU stacks, validated user return |
| IRQ registry | `InterruptDispatcher.cpp`: 256-entry registry, IRQ-saving spinlock, active references, callback outside lock | Source-specific EOI, reserved vectors, owner grants, passive safe detach, deferred delivery |
| x64 timer | `InterruptArchitecture.h`: vector 0x30, calibrated periodic local APIC timer | per-CPU clock event, other architectures |
| Scheduler | `ThreadManager.h`: 64 slots, 16 KiB stacks (roadmap), cooperative kernel threads, events, timed waits, IRQ-safe signal, x64 async switch | User-mode threads, guards, SMP, ARM64 runtime |
| Preemption | `Preemption.h`: atomic depth/nesting/pending state but `CurrentCpuState()` returns `BootstrapCpuState` | Actual per-CPU state and context rules |
| Clock | Roadmap: invariant TSC when validated, otherwise HPET on x64; ARM64 architectural counter | validate additional platforms, wall time optional |
| VMM | `VirtualMemoryManager.h`: create/destroy/map/unmap/translate/switch address spaces; allocator-owned user pages; W^X | stable user copies, shared mappings, kernel guard mapping, cross-CPU shootdown |
| Process | `ProcessManager.h`: ProcessId, RestrictedMode/UserMode, NativeMyOS/Linux/Windows ABI, thread references, trusted selection | runnable user image, user identity/return, expanded rights |
| Security | `SecurityManager.h`: policy callback, grant/revoke; seven capability types in ProcessManager.h; expiry internally checked per roadmap | module identity, broad service authorization, scoped resource checks |
| Syscalls | `SyscallDispatcher.cpp`: x64 init only, `InstallAbiHandler` always `EntryDisabled` after validation; 0x80 reserved | complete native capture, ABI registry, user entry, service operations |
| ARM64 | roadmap + CpuArchitecture.h: cooperative context, EL1 FP/SIMD, initial TTBR0 VMM | boot/runtime, vectors/GIC/timer, async scheduling, EL0/SVC, SMP |
| Storage | roadmap: VFS, FAT12/Ext2/exFAT/partition KTests passed; AHCI DMA ownership | resource/IRQ ownership, IOMMU, controlled disk signature discrepancy |

Paths beginning `System/` in this pack are generally relative to `LibKernel/`. Verify before adding files. `Kernel/Kernel.cpp` is the existing diagnostics and startup integration point. `LibKernel/LibKernel.vcxproj` explicitly lists C++ and architecture assembly files.

## Baseline validation and open risks

The pinned roadmap reports x64 Debug QEMU TCG/q35/OVMF runs with `-cpu max` and `-cpu qemu64`, each 70 KTest lines and overall PASS. Both used HPET; invariant TSC was skipped. `max` tested AVX and `qemu64` skipped unsupported XSAVE/AVX. Latest clean x64 Debug build passed; Release x64, Debug ARM64 Kernel and Win32 LibKernel attempts failed before compilation due to missing `Microsoft.Cpp.Default.props` with dotnet msbuild. Earlier successful builds are historical. External NMI injection was not observed; software INT 2 does not prove external NMI delivery. ARM64 runtime is not validated. See the exact repository [execution roadmap](https://github.com/TheEndHunter/MyOSProj/blob/91232f6cdc160c54bfc637d217c10fdc7fe4d409/docs/KERNEL_EXECUTION_ROADMAP.md) and [architecture roadmap](https://github.com/TheEndHunter/MyOSProj/blob/91232f6cdc160c54bfc637d217c10fdc7fe4d409/docs/ARCHITECTURE_ROADMAP.md).

## Fixed design constraints

1. Core alone owns GDT/TSS, vector tables, page tables, syscall entry/dispatch publication, emergency handlers and essential IPIs. Modules register via kernel APIs. R0/R1 native bitness on 64-bit architecture; R2 may use 32-bit IPC ABI with validated execution compatibility. R0/R1/R2 are OS trust categories, not universally hardware privilege levels. Same-ring code is trusted, not sandboxed; R1 must actually be isolated if enforcement is required. Signing proves origin/integrity, not runtime confinement.
2. Separate hardware exception, interrupt, IPI, software-deferred event, syscall and lifecycle notification semantics. Portable identifiers are not raw vectors. Never let an arbitrary module modify a CPU return frame or send a raw IPI.
3. Hard IRQ/emergency paths never block, allocate pageable memory or invoke the loader. Critical handlers and dependencies pinned; ordinary R2 work uses IPC/deferred workers. Allow blocking syscalls only after owned frame and safe context are established.
4. Fail closed on missing policy, capability, time, unsupported architecture, bad signature or unsafe return. No fake successes or bypasses for tests. Trust comes from kernel-selected environment and policy, not PE/ELF tags.
5. Kernel object payload is a designated-size block of memory; protected metadata may have limited type awareness for threads, tasks and explicit runtime-marshaled representations. No mandatory generation in object body, no CLR/JVM internal layout assumption. Opaque handles still need stale-reference protection.
6. Preserve single-CPU behavior until per-CPU state, AP startup, IPIs, TLB synchronization and SMP scheduler are validated. Do not reclaim memory until stale CPU/device references are ruled out.
7. Keep the x64 native ABI, Linux ABI and Windows ABI distinct. Existing native arguments RDI/RSI/RDX/R10/R8/R9 are a design anchor. Define all wire formats with fixed widths; do not cast kernel C++ objects across boundary.

## How to assign an agent

Read [01-TASK-INDEX.md](01-TASK-INDEX.md) for dependencies and [02-CATALOGUE.md](02-CATALOGUE.md) for the proposed identifiers. Assign one task file per agent, plus this document, catalogue and the merged prerequisite interface definitions. The individual files are bounded but not dependency-free. Agents can prepare tests in parallel; never merge incompatible shared header/assembly/project changes simultaneously.

Suggested prompt:

> Implement only the task in the attached Txx Markdown file against MyOSProj. First verify all prerequisites exist in your checkout. Follow the specified steps, preserve existing behavior, add required diagnostics and report the actual build/runtime results, exact changed files, and any blockers. Do not implement other tickets, change ABI values without updating the contract, or mark the task complete if tests were not run. Return a focused patch/commit and evidence.

## Completion policy

A task can be **implemented / validated / blocked / not started**. A compile-only result is not runtime validation. Integration T38 is a milestone for the required execution and module framework, not a declaration that every planned OS feature exists. Keep optional extension tasks separate. Any changes to proposed allocations, lifecycle semantics or hard gates should be agreed and recorded before multiple agents depend on them.
