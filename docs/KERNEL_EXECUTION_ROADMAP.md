# MyOSProj - Kernel execution roadmap

This document records implementation status for kernel execution and stack-lifecycle work. The task manifest remains authoritative for scope, dependencies, architecture parity and checkpoint gates; detailed acceptance evidence is maintained in the linked task records.

## Persistent kernel idle and worker execution (S01) - VERIFIED shared x64/ARM64 scope (2026-12-10)

- Normal boot completes diagnostics, starts a persistent timer-sleeping kernel worker and enters the scheduler. Idle waits with x64 interrupt-enable-and-HLT and ARM64 IRQ-masked WFI; event/timer wakeup and timer preemption remain enabled. The harness requires both suite and persistent-worker markers before controlled stop; fatal faults remain terminal.
- Native x64 and ARM64 Debug/Release Kernel rebuilds passed. Runtime passed x64 QEMU TCG `max` (104 PASS/1 unsupported SKIP/0 FAIL) and `qemu64` (101/4/0), plus ARM64 QemuRunner GICv2 and GICv3 baseline/no-framebuffer (42/0/0 and 41/0/0 each). Isolated terminal lower-guard captures passed on both architectures.
- ARM64 profiles positively selected GICv2/GICv3 via ACPI MADT, passed register/context preservation and timer preemption. No AHCI/ATA PIO storage test is claimed on ARM64. Runtime is QEMU-only and single-CPU; SMP, user execution, syscall services and full work queues remain outside S01.
- Failed worker-initialization and ARM64 no-storage captures are retained. S10 resolved the specific x64 KTest peer-snapshot phase-boundary failure with a bounded rendezvous and end-of-workload sample; 10 qemu64 and 5 max current-source runs passed. The distinct historical QMP `CpuHaltForever` stall remains unverified and is not closed by S10. Exact S01 evidence is in the [S01 task record](Tasks/S01-persistent-kernel-idle-and-worker-execution.md); S10 run IDs and hashes are in its [task record](Tasks/S10-repair-intermittent-x64-timer-preemption.md).

## Guarded thread stacks (M03) - VERIFIED common thread-stack scope (2026-12-10)

- Shared behavior: `ThreadManager` uses guarded `KernelStack` ownership on x64 and ARM64. Both backends verify unmapped guards, supervisor RW/NX permissions, execution-context lifetime, non-aliasing and allocation rollback. Stack release remains deferred until the thread is quiescent. No separate x64 resume stack was recreated.
- Build: native MSBuild x64 and ARM64 Debug/Release `Kernel.vcxproj` configurations pass. Existing D9025 and LNK4210 warnings remain.
- x64 runtime: QEMU Debug `max` passed 103 KTests with 1 unsupported-feature SKIP; the final isolated `qemu64` rerun passed 100 with 4 unsupported-feature SKIPs; both final captures had 0 FAIL and reached the suite marker. One preceding post-build `qemu64` attempt had a timer-preemption failure; the isolated rerun passed and the transient is recorded in I05 evidence. An isolated lower-guard write produced the expected vector-14 page fault and passed the expected-fatal harness.
- ARM64 runtime: QemuRunner Debug GICv3 on `virt` / `cortex-a710` / TCG, one CPU, headless, passed 41 KTests with 0 SKIP and 0 FAIL. GICv3 selection, exception-frame preservation/resume, timer IRQ/preemption, and guarded BSP/thread-stack diagnostics passed. The isolated lower-guard fixture also captured vector 4 with FAR equal to the trigger address under I05.
- I05 status: GICv2 and GICv3 are separately selected by ACPI MADT and each current-source QemuRunner run passes 41 KTests with 0 SKIP and 0 FAIL, including exception-frame preservation/resume, timer IRQ delivery and timer preemption. The GICv2 single-security-state path enables `GICC_CTLR.AckCtl` so Group 1 acknowledgements are visible. The isolated lower-guard fixture passes with vector 4 and FAR equal to the trigger. M03 does not depend on I05.
- Scope boundaries: BSP x64 RSP0/IST stacks are verified by M08, ARM64 BSP exception/entry stacks by I05, common thread stacks by M03, and scheduler stacks by M09. All four manifest tasks now pass, so `guarded_stacks` is closed. Physical-hardware and SMP runtime are not claimed.
- Source and full build/runtime commands, captures and artifact hashes: [M03 task evidence](Tasks/M03-guarded-kernel-stacks.md).

## BSP x64 RSP0 and IST stacks (M08) - VERIFIED paired-backend scope (2026-12-11)

- Five separate 16 KiB guarded `KernelStack` instances back BSP RSP0 and IST1-4. Debug diagnostics verify each usable bound, 16-byte-aligned top, unmapped lower/upper guards, supervisor RW/NX pages, pinned execution reference, and exact TSS stack top.
- Injected allocation failure after one guarded stack allocation rolls back resources before changing TSS fields; the original static bootstrap RSP0/IST pointers remain intact. Normal guarded-stack initialization then succeeds.
- Native x64 Debug/Release builds pass. QEMU TCG/q35 `max` passed 107 KTests/1 unsupported SKIP/0 FAIL; `qemu64` passed 104/4/0. Both logs pass the M08 rollback and stack diagnostics. Captures, commands and artifact hash are in [M08 task evidence](Tasks/M08-migrate-bsp-rsp0-and-ist-stacks.md).
- M08 is x64-specific; ARM64 guarded exception/entry stacks are I05. Single-CPU QEMU only; no ring transition, emergency-fault or physical-hardware validation is claimed. Together M03, I05, M08 and M09 satisfy and close `guarded_stacks`.

## Guarded scheduler dispatcher stacks (M09) - VERIFIED shared x64/ARM64 scope (2026-12-11)

- Both backends now enter the scheduler dispatcher on a guarded `KernelStack`. The common owner retains one execution-context reference before switching from the caller, validates stack-local execution, guard pages and supervisor RW/NX mappings while active, switches back to the caller, then releases the reference and reclaims the stack. Allocation failure is injected on both architectures and a subsequent `Run()` succeeds.
- Native x64 and ARM64 Debug/Release `Kernel.vcxproj` builds pass. x64 QEMU `max` passed 106 KTests/1 unsupported SKIP/0 FAIL and `qemu64` passed 103/4/0. ARM64 QemuRunner GICv3 baseline and no-framebuffer passed 44/0/0 and 43/0/0. Both runtime profiles pass the same M09 diagnostic identifiers; x64 timer-preemption and x87/SSE diagnostics and ARM64 timer/context diagnostics pass.
- Runtime is single-CPU QEMU TCG; physical hardware and SMP are not claimed. The x64 KTest phase-boundary failure is now resolved by S10; the distinct historical QMP `CpuHaltForever` stall remains unverified. With M03, I05, M08 and M09 verified, `guarded_stacks` is closed while preserving the x64 TSS/IST (M08) and ARM64 entry-stack (I05) scope split. Exact commands, artifacts, captures and initial failed-attempt corrections are recorded in [M09 task evidence](Tasks/M09-move-scheduler-dispatcher-onto-a-guarded-stack.md).

## x64 timer-preemption diagnostic regression (S10) - VERIFIED x64 paired-backend scope (2026-12-11)

- The retained failure sampled peer progress after the GPR loop but before the separate RFLAGS loop, with no rendezvous; register, RFLAGS and stack checks passed. The bounded two-thread rendezvous now fails explicitly if the peer is absent, and peer progress is sampled after the complete CPU-bound workload. No production timer, interrupt or scheduler code changed.
- Native x64 Debug/Release rebuilds pass. On the final Debug Kernel.bin (SHA-256 `DD52D186F57E627210259E316D33B2BD215AA36F7A03AF23ADE97725A9A036C8`), 10 qemu64 captures passed 104/4/0 each and 5 max captures passed 107/1/0 each; all passed the timer, M08, M09 and S01 diagnostics. Exact run IDs and logs are in [S10 task evidence](Tasks/S10-repair-intermittent-x64-timer-preemption.md).
- x64 Debug runtime is QEMU TCG, single CPU; physical hardware and SMP are not validated. ARM64 behavior is unchanged and remains tracked by I05. The older QMP `CpuHaltForever`/pending-vector stall is distinct and remains unverified.

## Execution-context tracking and dispatch rules (I06) - VERIFIED shared x64/ARM64 scope (2026-12-11)

- Shared context classification and dispatch admission now cover passive thread, syscall, maskable interrupt, synchronous fault and emergency/NMI contexts. Preemption-disabled scheduling, nested state restoration, fail-closed accounting, forbidden-context dispatch, IRQ lifecycle restrictions and passive-worker eligibility pass the same diagnostic on x64 and ARM64. Scheduling after an interrupt remains after EOI and outer-context exit.
- Native x64/ARM64 Debug/Release Kernel builds pass. Runtime: x64 QEMU `max` 108 PASS/1 unsupported SKIP/0 FAIL and `qemu64` 105/4/0; ARM64 QemuRunner GICv3 baseline 45/0/0 and no-framebuffer 44/0/0. Captures, commands and artifact hashes are in [I06 task evidence](Tasks/I06-execution-context-tracking-and-dispatch-rules.md).
- Runs use single-CPU QEMU TCG. Syscall services, physical-hardware validation and SMP are not claimed. I07 and I02 are now verified; all required interrupts-gate tasks I01/I05/I06/I07/I02 pass, so the `interrupts` checkpoint is closed. No concurrent SMP scheduling was started.

## Exception and interrupt dispatch separation (I07) - VERIFIED x64/ARM64 (2026-12-11)

- Native classifiers route exceptions and syscall/emergency traps separately from maskable IRQs. x64 captures CR2 immediately, protects reserved vectors and dispatches its local timer directly. ARM64 keeps vector-table exceptions separate from GIC IRQ/FIQ/SError, dispatches and reserves the local timer PPI outside the generic handler registry, keeps SPI 48 registerable, and does not acknowledge spurious IDs. The only breakpoint recovery is the explicit debug diagnostic allowlist.
- Native x64/ARM64 Debug/Release builds pass. Runtime: x64 QEMU `max` 112 PASS/1 unsupported SKIP/0 FAIL and `qemu64` 109/4/0; ARM64 QemuRunner GICv2 and GICv3 baseline each 49/0/0 and no-framebuffer each 48/0/0. See [I07 task evidence](Tasks/I07-split-exception-dispatch-from-interrupt-dispatch-on-x64.md).
- Runtime uses single-CPU TCG. Syscall services, user-fault delivery, physical hardware, alternate GIC/platform combinations and SMP are not claimed. I02 is now verified; with I01/I05/I06/I07/I02 passing, the `interrupts` checkpoint is closed.

## Source-aware IRQ acknowledgment (I02) - VERIFIED shared x64/ARM64 scope (2026-12-11)

- Shared source descriptors, source-to-vector ownership, allocation and completion rules pass equivalent diagnostics on x64 and ARM64. Required masking failures do not EOI; unknown APIC sources are fail-stopped because the x64 controller cannot identify/mask the originating device. Timer EOI precedes deferred scheduling. AHCI MSI and DMA delivery pass on x64; ARM64 QEMU provides no AHCI device.
- Native x64/ARM64 Debug/Release builds pass. Final x64 QEMU `max` x3 and `qemu64` x3 pass (113/1/0 and 110/4/0 respectively); ARM64 GICv2/v3 baseline/no-framebuffer pass (50/0/0 and 49/0/0 each). Exact run IDs, hashes, retained failed captures and limitations are in [I02 task evidence](Tasks/I02-source-aware-irq-acknowledgment.md).
- Single-CPU QEMU TCG only; external-device ARM64 level IRQs, ARM64 AHCI, physical hardware and SMP are not validated. P09 remains a proposed common processor inventory/topology task; no P09 implementation, work-queue, SMP, user-mode or syscall work began.
