# KR25 - Production Kernel Reorganisation Plan

**Status:** Planning only. This document proposes follow-up work; it does not authorize or implement production-code changes.

## Scope and invariants

The current production entry point remains `kernel::KrnlMain` in `Kernel/Kernel.cpp`, declared by `Kernel/Kernel.h`. Keep it as the boot-order and result-aggregation orchestrator. Each future extraction must move a narrowly bounded implementation, redirect its existing call in place, build and test, and only then remove the old body. Do not move `KrnlMain`, change startup order, combine production logging with KTest reporting, or modify diagnostic acceptance criteria as part of these tasks.

The order below is the recommended migration sequence, not a new runtime order. The x64 and ARM64 call sites must remain in their current relative positions, including architecture-conditioned stages that occur on opposite sides of virtual-memory initialization. Preserve direct kernel boot, the EFI/SYS/LIBS volumes, the post-`ExitBootServices` boundary, and existing failure semantics. No new scheduler or process infrastructure is proposed.

For every task, first re-check the working tree, manifest prerequisites and parity notes, existing owners and both primary-architecture implementations. Keep public interfaces private to the kernel startup layer where possible. Do not expose mutable page tables, descriptors, allocator injection controls, device-controller state, or boot-protocol internals to unrelated callers.

## Ordered task sequence

| Order | Proposed task | Prerequisites | Primary destination |
|---|---|---|---|
| KR26 | Early boot services and handoff | None | `Kernel/Startup/EarlyBootServices.cpp/.h` |
| KR27 | Staged memory initialization | KR26 | `Kernel/Startup/MemoryInitialization.cpp/.h` |
| KR28 | Processor and descriptor initialization | KR26; preserve KR27 call-site dependencies | `Kernel/Startup/ProcessorInitialization.cpp/.h` |
| KR29 | Guarded entry-stack production ownership | KR27 and KR28 | `Kernel/Startup/X64GuardedEntryStacks.cpp/.h` |
| KR30 | Interrupt, clock, timer and core-service startup | KR27-KR29 | `Kernel/Startup/InterruptTimeInitialization.cpp/.h` |
| KR31 | Graphics and console startup | KR26 and the existing interrupt/graphics ordering | `Kernel/Startup/ConsoleInitialization.cpp/.h` |
| KR32 | Storage discovery and volume mounting | KR26-KR31 | `Kernel/Startup/StorageInitialization.cpp/.h` |
| KR33 | Persistent kernel execution | KR30 and KR32; diagnostics remain before worker start | `Kernel/Startup/PersistentExecution.cpp/.h` |

These IDs are proposed KR tracking labels, not new `task-manifest.json` entries. Confirm the manifest before assigning or starting implementation work.

## KR26 - Early boot services and handoff

- **Current code:** file-local `WriteEarlyText`, `WriteEarlyDiagnosticResult`, and `WriteEarlyDecimal` at approximately lines 355-382; the opening of `KrnlMain` validates the boot handoff, initializes ARM64 early serial, initializes x64 bootstrap CPU-local state, and reports allocator/CRT failures (approximately lines 412-507). x64 serial initialization occurs later, after x64 interrupt-architecture setup (approximately lines 532-545); keep that later call at its existing point. Debug-only synthetic boot-information validation and its KTEST result remain diagnostic coverage, not production handoff policy.
- **Current ownership/state:** helpers are private to `Kernel.cpp`; the boot record is supplied by the bootloader; `KernelSerial` owns the serial backends. `KrnlMain` currently controls validation, early output, and return-on-failure behavior.
- **Dependencies/order:** validate the untrusted handoff before consuming its contents. ARM64 early serial is attempted after validation and before allocator setup. x64 bootstrap CPU-local setup precedes allocator initialization; x64 serial becomes available only later. Preserve each distinction and avoid UEFI Boot Services.
- **Proposed interface:** small internal early-output functions plus a typed boot-handoff validation result; keep the architecture-specific serial initialization calls staged at their current call sites. Do not turn a missing serial device into a successful boot-validation result.
- **Security/failure requirements:** maintain bounds and checked arithmetic in `BootInformation`; keep all boot-protocol pointers untrusted; keep failure output best-effort without hiding the actual failure status or changing the existing stop/return behavior.
- **Tests:** existing boot-handoff validation diagnostics; x64 Debug `max`/`qemu64`; ARM64 GICv2/GICv3 baseline and no-framebuffer profiles; verify the earliest serial markers and no post-exit firmware-service calls.
- **Migration risks:** early output is used before the console exists; x64 and ARM64 serial readiness differs; extracting too much of `KrnlMain` could reorder CPU-local setup or make invalid boot data reachable.

## KR27 - Staged memory initialization

- **Current code:** `Allocator::SetKernelAllocator(bootInformation)` and its early status reporting (approximately lines 481-490); `VirtualMemoryManager::Initialize(bootInformation)` and architecture-specific failure details (approximately lines 627-682). ARM64 reports TCR fields through `VmmArm64ReadTcr` on unsupported paging mode and currently retains firmware mappings for some VMM failures; x64 returns on VMM failure. Those behaviors are not interchangeable.
- **Current ownership/state:** allocator and VMM implementations own their respective memory state in LibKernel. `KrnlMain` owns only startup sequencing and user-visible failure reporting. `VmmArm64ReadTcr` is declared in the ARM64 VMM-owned interface.
- **Dependencies/order:** allocator setup follows x64 bootstrap CPU-local initialization and precedes CRT initialization. VMM initialization occurs after the existing console/graphics setup and before x64 guarded entry-stack allocation, CPU inventory, and later services. Preserve those call sites and architecture-specific outcomes.
- **Proposed interface:** separate typed startup-stage operations for physical allocator setup and VMM setup; return the original subsystem status and any narrowly needed diagnostic detail. Keep VMM internals, page-table roots and allocator state private.
- **Security/failure requirements:** never continue as though memory initialization succeeded. Preserve x64 fail-stop/return behavior and ARM64 firmware-mapping retention only where currently specified. Maintain W^X, guard mappings, checked ranges and existing permission checks.
- **Tests:** Debug/Release builds for x64 and ARM64; existing x64 address-space and ARM64 VMM diagnostics; x64 `max`/`qemu64`; ARM64 GICv2/GICv3 baseline and no-framebuffer. Validate the existing supported/unsupported paging-mode cases where fixtures are available.
- **Migration risks:** VMM runs at a different point relative to architecture interrupt setup on x64 and ARM64. A shared convenience initializer must not impose one architecture's order or erase a meaningful status.

## KR28 - Processor and descriptor initialization

- **Current code:** x64 `CpuArchitecture::InitializeBootstrapCpuLocal` before allocator setup (approximately lines 477-482); x64 GDT initialization, bootstrap RSP0/IST assignment, and GDT load (approximately lines 508-529); after VMM and guarded-entry-stack setup, `CpuManager::Initialize`, topology query, and per-CPU GDT initialization based on firmware flags (approximately lines 729-766). `RunX64CpuDiagnostics` consumes the resulting statuses but remains diagnostic orchestration.
- **Current ownership/state:** CpuArchitecture, CpuManager, and GDT own CPU-local, topology, and descriptor state. The boot orchestrator currently sequences their APIs. Bootstrap x64 emergency stacks are presently owned by the guarded-entry-stack block and should transfer with that owner under KR29, not be duplicated here.
- **Dependencies/order:** preserve bootstrap CPU-local setup before allocation; preserve initial x64 GDT setup before interrupt dispatcher initialization; preserve CPU inventory and per-CPU descriptor setup after VMM and successful guarded-entry-stack initialization. Do not start APs or enable concurrent scheduling as a side effect.
- **Proposed interface:** staged, architecture-private startup entry points that return the existing typed subsystem statuses; retain common CPU inventory policy in CpuManager and architecture-specific descriptor operations behind current interfaces.
- **Security/failure requirements:** do not load or report per-CPU descriptor state as ready unless the existing GDT and topology checks succeed. Preserve the current AP-startup gate on incomplete descriptor state. No unrestricted descriptor-table or stack-pointer API should be exposed.
- **Tests:** x64 CPU topology/descriptor diagnostics and x64 `max`/`qemu64`; ARM64 CPU inventory/build coverage and runtime diagnostics if the relevant path is enabled. Record that x64 GDT/TSS is architecture-exclusive; do not claim ARM64 parity from an x64 build.
- **Migration risks:** boot CPU versus later per-CPU initialization occurs at separate points; descriptor setup depends on guarded stacks; firmware CPU flags govern which AP descriptors are initialized. Avoid consolidating stages into a one-shot call.

## KR29 - Guarded entry-stack production ownership

- **Current code/state:** x64-only bootstrap stack arrays, five `KernelStack` objects, configuration flag, stack count/size, `GuardedEntryStackStatus`, and `GetGuardedEntryStacks`, `ReleaseGuardedEntryStacks`, `RestoreBootstrapEntryStacks`, and `InitializeGuardedEntryStacks` (approximately lines 60-211). Production initialization and its startup-failure output are called after VMM succeeds and before CpuManager initialization (approximately lines 688-728). KR21 moved only geometry/permission and allocation-rollback verification into `X64GuardedEntryStackDiagnostics`; production ownership intentionally remains here.
- **Dependencies/order:** VMM and x64 GDT must already be ready. Bootstrap TSS stacks remain installed until all guarded replacements have been allocated and referenced. Preserve interrupt masking/restoration, descriptor rollback, execution-context references, cleanup order, and the final startup failure path.
- **Proposed interface:** an x64-owned initializer returning a typed status; keep stack objects and bootstrap storage private to the owner. Expose only status and read-only testing information needed by the diagnostic module. Keep failure injection in Debug diagnostics, never in the production initializer.
- **Security/failure requirements:** preserve guard pages, supervisor RW/NX permissions, stack geometry/alignment, references, GDT/TSS consistency, and rollback. Any partial allocation, descriptor failure, or interrupt-state failure must retain the existing failure behavior; never report final PASS if rollback or real initialization failed.
- **Architecture scope:** x64 RSP0/IST and TSS setup is exclusive to x64. ARM64 guarded BSP exception-stack ownership remains in the ARM64 interrupt architecture; it is not an x64 TSS emulation task. Keep equivalent high-level protected-stack guarantees where supported, but do not conflate ownership.
- **Tests:** x64 Debug allocation rollback, exact RSP0/IST stack geometry and permissions, `max`/`qemu64`, and applicable deliberate guard-fault probes; x64 Debug/Release builds. Verify ARM64 interrupt-owned BSP exception-stack diagnostics remain unchanged and pass GICv2/GICv3.
- **Migration risks:** this code touches the trusted exception-entry path. Do not expose GDT or page-table mutation, run allocation-failure injection twice, or move stack release ahead of quiescence.

## KR30 - Interrupt, clock, timer and core-service startup

- **Current code:** common `InterruptDispatcher::Initialize` (approximately lines 532-540); x64 `InterruptArchitecture::Initialize` before graphics/VMM (approximately lines 543-565); `KernelClock::Initialize` after successful VMM (approximately lines 780-784); x64 local timer start and interrupt enabling at that stage (approximately lines 785-792); ARM64 interrupt-backend initialization and BSP exception diagnostics after VMM/clock (approximately lines 793-813), ARM64 timer start and enablement after ThreadManager initialization (approximately lines 846-876); ProcessManager and ThreadManager initialization (approximately lines 830-844); x64 SyscallDispatcher initialization after ThreadManager (approximately lines 880-889). Debug diagnostics and aggregate reporting remain in `KrnlMain`.
- **Current ownership/state:** interrupt dispatch, architecture backends, clocks, process/thread managers, and syscall dispatch own their runtime state. `KrnlMain` owns the staged initialization order and status aggregation.
- **Dependencies/order:** preserve the common dispatcher before architecture interrupt setup; preserve x64 backend setup before VMM and ARM64 backend setup after VMM/clock. Preserve timer-start and interrupt-enable points, process/thread-manager order, ARM64 timer diagnostics, and x64 syscall-dispatch ordering. Never enable interrupts before the existing backend/timer readiness checks.
- **Proposed interface:** separate staged operations for common dispatcher, architecture backend, monotonic clock, local timer, and core process/thread/syscall services. Use existing architecture-neutral service contracts and native x64/ARM64 backends; do not add a combined initializer that hides which stage failed.
- **Security/failure requirements:** retain source-aware IRQ ownership/acknowledgment, exception-stack guarantees, interrupt-state restoration, syscall ABI binding and explicit unsupported/error statuses. Do not claim timer readiness or dispatch success when the backend reports unsupported.
- **Tests:** source-aware IRQ and exception-dispatch diagnostics; x64 local-timer, wait, context and syscall diagnostics; ARM64 GICv2/GICv3 exception-frame, timer-IRQ and preemption diagnostics; all four native build configurations and applicable runtime profiles.
- **Migration risks:** architecture call sites intentionally straddle VMM and thread-manager initialization. Moving tests with production setup could change marker order or success aggregation. Native callbacks and interrupt-entry assembly contracts must not change.

## KR31 - Graphics and console startup

- **Current code:** `RenderContext::Initialize`, screen clear/draw setup, local `Console` construction and initialization, and console-ready output (approximately lines 567-584). Later production and diagnostic paths share that `Console` instance; early output uses serial instead.
- **Current ownership/state:** RenderContext owns graphics state; Console owns its initialized text/colour context. The local objects and initialization decision are currently scoped to `KrnlMain`.
- **Dependencies/order:** x64 interrupt architecture is initialized first; display setup currently precedes VMM initialization. Preserve that order and the serial-only behavior before a console exists. Do not change framebuffer mode discovery or assume a display is available.
- **Proposed interface:** a small startup result containing the initialized render/console handles or explicit unavailable status; avoid global ownership or making every subsystem depend on a new broad startup header. Keep output/reporting decisions in the orchestrator unless ownership is clearly Console-specific.
- **Security/failure requirements:** validate boot-provided display information through existing code; graphics/console failure must not be converted into a successful graphics status or prevent independent serial diagnostics unless current behavior does so.
- **Tests:** x64 baseline profiles and ARM64 GICv2/GICv3 baseline/no-framebuffer; compare serial output and KTEST ordering; validate console-unavailable behavior without inventing a framebuffer.
- **Migration risks:** the Console object is used throughout startup and diagnostics; changing lifetime, colour setup, or initialization guards can invalidate references or alter output ordering.

## KR32 - Storage discovery and volume mounting

- **Current code/state:** anonymous-namespace ECAM regions, PCI device array, partition-adapter array/count, sector-zero buffer, mount index, mounted-volume list/count, `BuildVolumeMountPath`, and `MountVolume` (approximately lines 219-313). `KrnlMain` then discovers/enumerates PCI, initializes AHCI or ATA PIO, reads the boot device, queries partition maps, creates partition adapters, mounts raw/partition volumes, and reports bounded-capacity or status failures (approximately lines 995-1199). Debug storage, partition, filesystem and VFS diagnostics consume some of that state.
- **Current ownership:** PCI and block drivers own controller state; partition adapters and mount bookkeeping are currently static in `Kernel.cpp`; VFS owns mounted filesystem mappings. Storage diagnostics are already in focused diagnostic modules.
- **Dependencies/order:** storage startup follows core memory, interrupt and console setup and the existing architecture diagnostic calls. Preserve AHCI preference, ATA fallback, the unsupported-architecture path, no-device continuation, raw-volume fallback only for the existing query outcomes, and mount indices/order.
- **Proposed interface:** one storage-startup owner with a typed result and a bounded read-only mounted-volume view for `RunVfsDiagnostics`. Keep PCI enumeration buffers, block-controller objects and partition adapters private. Report initialization failures explicitly; do not make a failed read or partition map look like a successful mount.
- **Security/failure requirements:** maintain checked partition ranges and block counts, bounded device/adapter/volume capacities, lifetime of partition adapters backing mounted handles, and validated volume ownership. Do not mount after a failed partition-map validation.
- **Tests:** existing partition/FAT/ext/exFAT/VFS and storage diagnostics; x64 and ARM64 QEMU profiles where applicable; device-present tests only where supported. Current QEMU profiles have no AHCI disk, so report the no-storage path and do not claim block-device runtime validation.
- **Migration risks:** static adapter lifetime backs mounted volumes; the VFS diagnostic needs the exact mounted-volume list; device ordering and mount-path allocation are externally visible. Do not move `StorageDiagnostics` into production code.

## KR33 - Core execution services and persistent kernel execution

- **Current code:** `PersistentKernelWorkerEntry`, including timed waits, bounded wakeup count and failure reporting (approximately lines 383-410); `CRT_Terminate`, kernel worker creation, scheduler entry, unexpected scheduler-return reporting and halt loops (approximately lines 1258-1285). ProcessManager, ThreadManager and x64 SyscallDispatcher initialization are prerequisite call sites covered by KR30.
- **Current ownership/state:** ThreadManager owns thread registration, waits and scheduler execution. The worker entry and its diagnostic reporting are private to `Kernel.cpp`; no independent scheduler exists or is proposed.
- **Dependencies/order:** diagnostics and suite aggregation complete before CRT termination and worker creation. The worker must be registered before `ThreadManager::Run`; the scheduler is expected not to return. Preserve the persistent worker's two-timer-wakeup success condition and every failure/halt path.
- **Proposed interface:** keep the worker entry private to a persistent-execution owner; provide an explicit startup status for worker creation and invoke the existing common ThreadManager scheduler only after successful creation. If the scheduler unexpectedly returns, preserve the current failure report and halt behavior.
- **Security/failure requirements:** retain kernel-owned worker identity and privilege; do not create an alternate scheduler, silently ignore a timed-wait error, or report PASS before both wakeups. No hosted runtime or Windows API dependency.
- **Tests:** persistent-worker regression marker on x64 `max`/`qemu64` and ARM64 GICv2/GICv3; existing worker-creation failure coverage if still available; verify all diagnostic aggregates precede worker startup and normal scheduler execution remains persistent.
- **Migration risks:** the worker calls ThreadManager services after CRT termination; early serial reporting must still work. Moving the worker too early or changing its wait cadence invalidates the persistent-execution evidence.

## Cross-task acceptance and stop conditions

1. Keep all existing markers, diagnostic order, counts, PASS/FAIL/SKIP semantics and failure details. Diagnostics stay in their focused modules; `KrnlMain` retains invocation order and aggregate ownership.
2. For shared kernel behavior, build x64 Debug/Release and ARM64 Debug/Release with native Visual Studio MSBuild. Runtime-test x64 `max` and `qemu64`, plus ARM64 GICv2/GICv3 and applicable no-framebuffer profiles. Keep architecture-specific evidence separate.
3. Run only deliberate-fault probes that directly exercise the relocated code and whose opt-in build flags are documented. Restore a fault-disabled image before baseline runtime validation.
4. Stop the affected migration if boot order, a production failure path, a security check, an assembly ABI, a required marker, or a previous passing profile changes unexpectedly. Preserve unrelated work and document any unaddressed architecture gap with a follow-up identifier and acceptance criteria.
5. A QEMU TCG one-CPU result is not SMP or physical-hardware validation. Compilation alone does not close a runtime acceptance gate.
