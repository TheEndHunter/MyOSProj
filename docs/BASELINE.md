# Repository checkpoint and evidence

Reviewed commit [91232f6](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409), dated 6 December 2026 13:16 GMT. Latest commit found when preparing this pack. Source references pinned to that commit:

- [Architecture roadmap](https://github.com/TheEndHunter/MyOSProj/blob/91232f6cdc160c54bfc637d217c10fdc7fe4d409/docs/ARCHITECTURE_ROADMAP.md) — §§1–16 requirements; §§17–32 historical checkpoints; §32 supersedes older scheduling and syscall statements.
- [Kernel execution roadmap](https://github.com/TheEndHunter/MyOSProj/blob/91232f6cdc160c54bfc637d217c10fdc7fe4d409/docs/KERNEL_EXECUTION_ROADMAP.md) — current Phase 4D and incomplete items.
- [ProcessManager.h](https://github.com/TheEndHunter/MyOSProj/blob/91232f6cdc160c54bfc637d217c10fdc7fe4d409/LibKernel/System/Processes/ProcessManager.h), [SecurityManager.h](https://github.com/TheEndHunter/MyOSProj/blob/91232f6cdc160c54bfc637d217c10fdc7fe4d409/LibKernel/System/Processes/SecurityManager.h), [VirtualMemoryManager.h](https://github.com/TheEndHunter/MyOSProj/blob/91232f6cdc160c54bfc637d217c10fdc7fe4d409/LibKernel/System/Memory/VirtualMemoryManager.h) — existing interfaces.
- [Latest commit diff](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409) — timed waits and x64 async preemption, deliberately disabled syscall scaffold.

## Already available; preserve rather than reimplement

- Phase 3 shared dependency/format refactor recorded complete; `LibCommon` canonical BootInformation, bounded BinaryReader and PE/ELF definitions exist. Phase 1/2 follow-up validation remains. Boot uses direct UEFI handoff and individual preloaded modules. Device/partition identity and config fields unknown/absent at recorded checkpoint.
- Physical 4 KiB page allocator, small kernel heap, contiguous owned DMA buffers and cache operations. x64 owned cloned paging, user mappings with move-only UserPage ownership, W^X and retry-safe teardown; initial ARM64 48-bit/4 KiB TTBR0 backend compile-oriented; local invalidation only. Identity/direct mapping remains.
- Fixed-capacity process registry (non-runnable records), kernel-issued UINT64 ProcessId, trusted ProcessEnvironment/SyscallAbi, capability requests separate from scoped grants. Policy default deny; grant expiry uses internal monotonic clock. Only child creation and user-page mapping currently gated by common security manager.
- x64 IDT normalized exception frame, GDT/TSS and dedicated RSP0/IST stacks, allocation-free fatal diagnostics. ARM64 exception/GIC missing; x86 legacy stubs. No source-aware full IRQ acknowledgment, external NMI unverified.
- ThreadManager fixed 64 kernel threads; cooperative scheduling, events, join (single joiner), deadlock detection, x64 idle wakeup, timed event waits and sleep, timer-driven x64 kernel preemption at safe boundary. Per-thread enabled x87/SSE/AVX preserved. x64 additional resume stack in latest diff; stacks unguarded. `Preemption::CurrentCpuState()` still returns bootstrap state, NOT true SMP. Successful boot still terminal halt after current diagnostic work.
- `KernelClock` validated HPET fallback on both QEMU models; invariant TSC not exercised in those runs. APIC timer is a clock-event, not elapsed-time source. ARM64 counter runtime unvalidated.
- `SyscallDispatcher::InstallAbiHandler` currently returns `EntryDisabled`. Earlier DPL3 INT 0x80 prototype removed; reserved vector blocked from ordinary registration. No runnable user mode, complete syscall frame, ABI handler or service. Do not re-enable accidentally.
- Phase 5: GPT CRC and bounded MBR, partition devices, bounded block cache, FAT12/16/32 and exFAT range reads, VFS registry/mount/read-only, Ext2/clean Ext3 and limited Ext4 extents. Synthetic FAT12/Ext2/exFAT/partition tests reported passing in latest overall suite, superseding older notes; real-image coverage still limited. Indexed ext4 directories/checksums and journal recovery unsupported. No production filesystem writes. AHCI sector-zero discrepancy remains unexplained. Phase 6 common loader and Phase 7 modules not completed.

## Evidence not independently reproduced

Roadmaps report clean x64 Debug build and QEMU TCG/q35/OVMF `max` / `qemu64`: 70 KTest lines each, zero reported failures, overall PASS. `max` exercises AVX; `qemu64` FXSAVE with unsupported AVX skipped; both HPET with invariant-TSC skip. Latest Release x64, Debug ARM64 and Debug Win32 rebuild attempts blocked before compilation by missing Microsoft.Cpp.Default.props under dotnet msbuild. Earlier successful builds do not establish latest build status. ARM64 EFI linker LNK1246/LNK1295 unresolved. No independent build, serial-log verification, full source audit or repository writes performed when generating these files.

## Scope boundaries

The repository's existing phases retain their original numbering (1–7). Work packages are planning IDs and include proposed higher-level features from project discussions: driver trust/lifecycle, typed IPC, shared memory, managed runtime coordination and future compatibility. These are not confirmed existing code. Full desktop Windows/Linux compatibility, full CLR/JVM ports, writable filesystems, IOMMU, RISC-V and privileged managed execution are explicitly staged or feasibility-gated rather than represented as one small patch. Network stack, GUI, audio, installation/update and other general OS features not specified in the current roadmap are outside this pack; define them as separate plans when requirements exist.

## Reconciliation performed on 6 December 2026

GitHub `main` branch metadata explicitly returned `91232f6cdc160c54bfc637d217c10fdc7fe4d409`, dated 13:16:34 UTC, and the changed-file diff plus remote architecture roadmap §32 confirm the Phase 4D checkpoint. Library roadmaps contain later Phase 4E.1–4E.5 notes including 84/88/89/90-line KTest captures; these are not confirmed by the pinned remote source. Verify the local checkout before editing P01/M01/M03/M08/M09. Their detailed target behavior is retained in the corresponding task files; do not overwrite working local code. No source tree was cloned and no builds were run as part of this consolidation.

New optional scope: QEMU + VirtualBox runner/tooling (B06–B08), first mock subsystem providers (V-prefixed tasks), and subsequent planning-only epics (Z-prefixed). The earlier baseline's “outside pack” statement applies to full implementations, not these new staged design tickets.
