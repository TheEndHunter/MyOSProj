# MyOSProj - Kernel execution roadmap

This document records implementation status for kernel execution and stack-lifecycle work. The task manifest remains authoritative for scope, dependencies, architecture parity and checkpoint gates; detailed acceptance evidence is maintained in the linked task records.

## Guarded thread stacks (M03) - VERIFIED common thread-stack scope (2026-12-10)

- Shared behavior: `ThreadManager` uses guarded `KernelStack` ownership on x64 and ARM64. Both backends verify unmapped guards, supervisor RW/NX permissions, execution-context lifetime, non-aliasing and allocation rollback. Stack release remains deferred until the thread is quiescent. No separate x64 resume stack was recreated.
- Build: native MSBuild x64 and ARM64 Debug/Release `Kernel.vcxproj` configurations pass. Existing D9025 and LNK4210 warnings remain.
- x64 runtime: QEMU Debug `max` passed 103 KTests with 1 unsupported-feature SKIP; the final isolated `qemu64` rerun passed 100 with 4 unsupported-feature SKIPs; both final captures had 0 FAIL and reached the suite marker. One preceding post-build `qemu64` attempt had a timer-preemption failure; the isolated rerun passed and the transient is recorded in I05 evidence. An isolated lower-guard write produced the expected vector-14 page fault and passed the expected-fatal harness.
- ARM64 runtime: QemuRunner Debug GICv3 on `virt` / `cortex-a710` / TCG, one CPU, headless, passed 41 KTests with 0 SKIP and 0 FAIL. GICv3 selection, exception-frame preservation/resume, timer IRQ/preemption, and guarded BSP/thread-stack diagnostics passed. The isolated lower-guard fixture also captured vector 4 with FAR equal to the trigger address under I05.
- I05 status: GICv2 and GICv3 are separately selected by ACPI MADT and each current-source QemuRunner run passes 41 KTests with 0 SKIP and 0 FAIL, including exception-frame preservation/resume, timer IRQ delivery and timer preemption. The GICv2 single-security-state path enables `GICC_CTLR.AckCtl` so Group 1 acknowledgements are visible. The isolated lower-guard fixture passes with vector 4 and FAR equal to the trigger. M03 does not depend on I05.
- Scope boundaries: BSP exception/entry stacks remain M08/I05 and scheduler stacks remain M09. I05 acceptance is complete; the wider `guarded_stacks` checkpoint stays open until M08 and M09 satisfy their respective scopes. Physical-hardware and SMP runtime are not claimed.
- Source and full build/runtime commands, captures and artifact hashes: [M03 task evidence](Tasks/M03-guarded-kernel-stacks.md).
