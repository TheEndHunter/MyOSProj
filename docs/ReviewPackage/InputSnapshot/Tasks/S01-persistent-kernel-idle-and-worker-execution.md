# S01 — Persistent kernel idle and worker execution

**Repository checkpoint:** `deedcfe96bd7508e6f178dcd3c72f38d84635527` (2026-12-10 18:54:48 UTC)

**Status:** VERIFICATION_REQUIRED  
**Prerequisites:** B02  
**Unverified prerequisites:** None  
**Wave:** 3  
**Architecture scope:** `shared` — x64, ARM64  
**Parity tracking links (not dependencies):** None  
**Canonical task:** [`docs/Tasks/S01-persistent-kernel-idle-and-worker-execution.md`](https://github.com/TheEndHunter/MyOSProj/blob/deedcfe96bd7508e6f178dcd3c72f38d84635527/docs/Tasks/S01-persistent-kernel-idle-and-worker-execution.md)

Read [agent contract](../AGENT-CONTRACT.md) and the matching entry of the repository `docs/task-manifest.json` first. The repository task and schema-v2 parity scope override this dispatch copy.

## Agent execution order

1. Open the canonical task at the pinned revision and read its current implementation steps and acceptance tests. Compare HEAD and the working tree; if newer, use the current manifest and evidence.
2. Verify prerequisites; if any are not accepted, report the ID and stop. `VERIFICATION_REQUIRED` means inspect/verify first, not necessarily unimplemented.
3. Inspect current implementation and run targeted checks before making changes. Reuse present code; implement only missing scoped behavior.
4. Run exact applicable architecture checks, report build/runtime results separately, and update the repository task evidence, index and roadmap consistently.

## Earlier detailed implementation notes — subordinate to canonical task

These are retained from the original work pack for continuity; use the current scope supplement and repository task if any step conflicts. Do not re-run completed work or resurrect removed x64 resume-stack designs.

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: Kernel/Kernel.cpp, ThreadManager, InterruptArchitecture. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Replace terminal halt on successful normal boot with deliberate scheduler/service loop once worker support is initialized
2. retain fatal halt
3. ensure timer remains active while workers wait
4. keep boot diagnostics isolated from long-lived services


## Acceptance tests and evidence

- [x] Idle wakes on event/timer, worker runs after initial diagnostics, no busy spin.
- [x] Fatal path remains terminal.
- [x] Controlled QEMU stop after persistent-execution evidence is accepted.

- [x] Existing applicable regression tests pass; exact commands and unavailable configurations are recorded below.
- [x] Relevant roadmaps and task tracking record implementation, evidence and limitations.

## Implementation and verification evidence (2026-12-10)

- Shared scheduler policy is unchanged. When blocked threads exist and none are runnable, `ThreadManager::Run()` waits instead of spinning: x64 uses atomic interrupt-enable-and-HLT; ARM64 keeps IRQs masked through native WFI and restores the saved interrupt state after wake. Normal boot now terminates CRT diagnostics, starts a persistent kernel worker, and enters the scheduler. The worker sleeps for one second repeatedly and emits the Debug KTest PASS marker only after two successful timer wakeups; it then continues sleeping. Worker/scheduler errors are logged and terminal. Existing event wakeup and timer-preemption tests remain part of the boot diagnostics.
- Missing storage is optional for continued execution: the kernel reports unsupported ATA/no block devices and skips only storage-specific filesystem setup, then completes diagnostics and enters persistent services. ARM64 QEMU exposes no AHCI and does not support ATA PIO; no physical-storage test is claimed. Fatal exception handlers were not changed; isolated x64 and ARM64 lower-guard captures below confirm terminal fatal reporting.
- Base/final HEAD: `deedcfe96bd7508e6f178dcd3c72f38d84635527` (unchanged; no commit). Current source-diff SHA-256 recorded by ARM64 captures: `92B83C55A1C8229055B40DDC37FD26A3592DCD0A8315BD30775FDF2DF65FA567`. Changed source paths: `Kernel/Kernel.cpp`, `LibKernel/System/Processes/ThreadManager.cpp`, `LibKernel/System/Processes/ThreadManager.h`, and `Tests/run-kernel-regression.ps1`.

### Native build matrix

Native Visual Studio MSBuild 18.14.0, Developer Command Prompt initialized by `VsDevCmd.bat`, with `CL` cleared; all four `Kernel.vcxproj` rebuilds passed after the S01 source changes. ARM64 compiler: 19.53.37019 Preview. Existing D9025 (`/sdl` overridden by `/GS-`) and LNK4210 (`.CRT` section) warnings remain.

```powershell
& $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 >nul && cd /d A:\Dev\Projects\MyOSProj && set "CL=" && msbuild.exe Kernel\Kernel.vcxproj -t:Rebuild -p:Configuration=Debug -p:Platform=x64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -v:minimal'
& $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 >nul && cd /d A:\Dev\Projects\MyOSProj && set "CL=" && msbuild.exe Kernel\Kernel.vcxproj -t:Rebuild -p:Configuration=Release -p:Platform=x64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -v:minimal'
& $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=arm64 -host_arch=amd64 >nul && cd /d A:\Dev\Projects\MyOSProj && set "CL=" && msbuild.exe Kernel\Kernel.vcxproj -t:Rebuild -p:Configuration=Debug -p:Platform=ARM64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -v:minimal'
& $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=arm64 -host_arch=amd64 >nul && cd /d A:\Dev\Projects\MyOSProj && set "CL=" && msbuild.exe Kernel\Kernel.vcxproj -t:Rebuild -p:Configuration=Release -p:Platform=ARM64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -v:minimal'
```

### Automated runtime acceptance

Harness self-test: `& .\Tests\run-kernel-regression.ps1 -SelfTest` — PASS (PASS/FAIL/missing marker/timeout/SKIP classification and expected-fatal mode). Normal x64 command: `$models = @('max','qemu64'); & .\Tests\run-kernel-regression.ps1 -Architecture x64 -CpuModels $models -TimeoutSeconds 180`. ARM64 command, for each GIC version, used `$profiles = @('baseline','no-framebuffer')` and `& .\Tests\run-kernel-regression.ps1 -Architecture ARM64 -GicVersion <2|3> -Arm64Profiles $profiles -BuildCommand $buildCommand -TimeoutSeconds 180`, where `buildCommand` is the ARM64 Debug rebuild above. ARM64 uses the Visual Studio QemuRunner with isolated EFI/LIBS/SYS image copies and writable OVMF variables. All normal captures observed the suite marker followed by the persistent-worker marker and were stopped by the harness only after `PersistentExecutionComplete`.

| Architecture/profile | Runtime result | Capture ID |
|---|---:|---|
| x64 QEMU q35 / TCG / `max` | 104 PASS / 1 unsupported SKIP / 0 FAIL | `20261210-191114-758-max-a76986ce` |
| x64 QEMU q35 / TCG / `qemu64` | 101 PASS / 4 unsupported SKIPs / 0 FAIL | `20261210-191129-194-qemu64-34af8342` |
| ARM64 QemuRunner `virt,gic-version=3`, baseline with `ramfb` | 42 PASS / 0 SKIP / 0 FAIL | `arm64-baseline-gicv3-20261210-191149-278-0bd93cc6` |
| ARM64 QemuRunner GICv3, no-framebuffer | 41 PASS / 0 SKIP / 0 FAIL | `arm64-no-framebuffer-gicv3-20261210-191153-412-16d91518` |
| ARM64 QemuRunner `virt,gic-version=2`, baseline with `ramfb` | 42 PASS / 0 SKIP / 0 FAIL | `arm64-baseline-gicv2-20261210-191200-076-85b23e34` |
| ARM64 QemuRunner GICv2, no-framebuffer | 41 PASS / 0 SKIP / 0 FAIL | `arm64-no-framebuffer-gicv2-20261210-191203-797-90487311` |

ARM64 profiles used `cortex-a710`, TCG, one CPU, 4096 MiB and headless serial. Both GIC backends were positively selected through ACPI MADT. Each run passed ARM64 context suspend/resume and timer preemption; full register/context and stack-preservation diagnostics remained enabled. x64 `max` and `qemu64` both passed timer-preemption diagnostics. QEMU version: 11.1.0 (`v11.1.0-12130-ge470268ff4`).

### Fatal-path checks and artifact identity

- Isolated x64 lower-guard fault: build with `CL=/DMYOS_TEST_GUARDED_KERNEL_STACK_FAULT`, then run `& .\Tests\run-kernel-regression.ps1 -CpuModels @('max') -ExpectedFatalPattern 'MYOS KERNEL EXCEPTION: Page fault' -TimeoutSeconds 180`. Expected fatal observed; 87 PASS / 1 unsupported SKIP / 0 FAIL. Capture `20261210-190956-447-max-fa3f7931`; serial reports guarded RSP0/IST stack PASS and terminal page-fault diagnostic. Test kernel SHA-256: `F19635132A4265F104703C064F55C61FB24B918F8ACE4546DDD45C2B31019040`.
- Isolated ARM64 lower-guard fault: build with `CL=/DMYOS_TEST_ARM64_GUARDED_KERNEL_STACK_FAULT`, then run the ARM64 GICv3 baseline profile with `-ExpectedFatalPattern 'MYOS ARM64 EXCEPTION vector=0x0000000000000004'`. Expected fatal and guard capture passed; 32 PASS / 0 SKIP / 0 FAIL. Capture `arm64-baseline-gicv3-20261210-191018-500-46ac0230`; vector 4 FAR equals the printed guard trigger. Test kernel SHA-256: `009CCE0CF73B644434E4BADE922A7AEB83FF395FAF5EB4E0C9C609E0723C1DB9`.
- Normal-image SHA-256 (the exact images used by the final normal captures): x64 `SYS\Kernel.bin` `003A33C811E3414BF861C3916AD3289148E931484BDB2208B202100D763C0387`, `EFI\efi\boot\BOOTX64.efi` `4679944D268083FFC28B05E7B75A55DD36C2F179FBE2E72A73F8856665BCBFF2`; ARM64 `SYS\Kernel.bin` `C62AF1EE7FC743D2C85F60E1EB87D1D2F1C6F5B209DA47D8EBD8ABCEB027F0A1`, `EFI\efi\boot\BOOTAA64.efi` `868503095352BFD303FA03E23AA349F2583A3E1B745BAA79FA7A536B746DE5B2`. Host `QemuRunner.exe` SHA-256: `EE59BB93792AA807A4874C0012B189B39E3AFE64B02C1CDA3760487384195E45`.
- Run directories, `serial.log`, resolved `qemu_command_*.txt`/`command.txt`, and JSON results are retained outside the repository under `%LOCALAPPDATA%\MyOSProj\KernelRegression`.

### Failed attempts, investigation and limitations

- Retained x64 failures `20261210-190133-188-max-3347a21a` and `20261210-190145-828-qemu64-b28a003c`: each had one KTest failure because the new worker initially passed a null thread-ID output pointer (`CreateKernelThread` status 4). Both logs show timer-preemption PASS. The caller was corrected to provide an ID, and the final runs above pass.
- Retained ARM64 pre-fix GICv3 timeouts `arm64-baseline-gicv3-20261210-190302-635-751e8d9c` and `arm64-no-framebuffer-gicv3-20261210-190433-231-4b89935d`: the suite reached 41/40 PASS with zero KTest failures but lacked the persistent marker because the no-storage ATA path returned before services. The kernel now reports unsupported/no storage, skips storage-only setup, and continues. The timeout evidence remains intact.
- Investigated the intermittent x64 `qemu64` timer-preemption failure: neither initial worker-init failure was a timer-preemption recurrence, and the final `qemu64` run passes the timer-preemption KTest. This does not claim that a single successful retry permanently resolves the previously recorded intermittent QEMU stall; its historical evidence remains in B01/I05 and the failed S01 captures remain retained.
- Runtime evidence is QEMU TCG only; physical hardware and SMP are not claimed. ARM64 QEMU has no AHCI functions and ATA PIO is unsupported. No SMP, protected user execution, syscall services or full work queues were implemented. No S01-specific follow-up is required; S02/S04 remain separate tasks.
- The current local `docs/task-manifest.json` identifies itself as a read-only dispatch projection and omits schema-v2 `architectureStatus` and `parityGaps`. Accordingly, the canonical S01 status remains `VERIFICATION_REQUIRED` pending an authoritative manifest update; this evidence record does not promote the projection.


## Completion

Record changed paths, tested source/commit or diff, build configuration, exact commands, profile, log location, PASS/FAIL/SKIP and limitations. No fake success, broad refactor, unapproved scope expansion or push.
