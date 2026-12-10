# MyOSProj - Kernel execution roadmap

This document records implementation status for kernel execution and stack-lifecycle work. The task manifest remains authoritative for scope, dependencies, architecture parity and checkpoint gates; detailed acceptance evidence is maintained in the linked task records.

## Guarded thread stacks (M03) - IMPLEMENTED_UNVALIDATED (2026-12-10)

- Shared behavior: `ThreadManager` uses guarded `KernelStack` ownership on x64 and ARM64. Both backends verify unmapped guards, supervisor RW/NX permissions, execution-context lifetime, non-aliasing and allocation rollback. Stack release remains deferred until the thread is quiescent. No separate x64 resume stack was recreated.
- Build: native MSBuild x64 and ARM64 Debug/Release `Kernel.vcxproj` configurations pass. Existing D9025 and LNK4210 warnings remain.
- x64 runtime: QEMU Debug `max` passed 103 KTests with 1 unsupported-feature SKIP; `qemu64` passed 100 with 4 unsupported-feature SKIPs; both had 0 FAIL and reached the suite marker. An isolated lower-guard write produced the expected vector-14 page fault and passed the expected-fatal harness.
- ARM64 runtime: QemuRunner Debug GICv3 on `virt` / `cortex-a710` / TCG, one CPU, headless, passed 37 KTests with 0 SKIP and 0 FAIL. The suite marker and guarded-thread-stack diagnostics passed.
- Remaining validation: the destructive ARM64 thread-stack guard-fault fixture is BLOCKED under I05 until guarded BSP exception/entry-stack lifetime and protections are verified. The shared thread-stack contract itself passes on ARM64. M03 does not depend on I05; follow-up task: I05.
- Scope boundaries: BSP exception/entry stacks remain M08/I05 and scheduler stacks remain M09. The wider `guarded_stacks` checkpoint stays open until M03, M08, I05 and M09 satisfy their respective scopes. Physical-hardware and SMP runtime are not claimed.
- Source and full build/runtime commands, captures and artifact hashes: [M03 task evidence](Tasks/M03-guarded-kernel-stacks.md).
