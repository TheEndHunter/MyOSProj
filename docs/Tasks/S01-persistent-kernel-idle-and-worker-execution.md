# S01 — Persistent kernel idle and worker execution

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** B02

**Wave:** 3 | **Status:** VERIFIED (2026-12-10; scoped to shared x64/ARM64 acceptance)

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: Kernel/Kernel.cpp, ThreadManager, InterruptArchitecture. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Replace terminal halt on successful normal boot with deliberate scheduler/service execution after worker support is initialized.
2. Retain terminal fatal-exception behavior.
3. Ensure idle waits without busy-spinning and timer-driven wakeup/preemption remain active.
4. Keep boot diagnostics separate from persistent kernel services.

## Acceptance tests and evidence

- [x] Idle wakes on events/timers; a worker runs after diagnostics; idle does not busy-spin.
- [x] Fatal exception path remains terminal.
- [x] Regression capture requires suite and persistent-worker markers before controlled QEMU stop.
- [x] Applicable x64 and ARM64 regression tests pass; unsupported configurations and limitations are explicit.
- [x] Roadmaps and task tracking record implementation, evidence and limitations.

## Verification record (2026-12-10)

S01 is VERIFIED for its shared x64/ARM64 scope. Shared scheduling policy was unchanged. With blocked threads and no runnable work, `ThreadManager::Run()` now waits: x64 atomically enables interrupts and halts; ARM64 masks IRQs through native WFI and restores the saved interrupt state after wake. Normal boot finishes CRT diagnostics, starts a persistent timer-sleeping worker, and enters the scheduler. The worker emits the regression completion marker after two successful one-second wakeups, then continues sleeping. Worker/scheduler failures remain explicit and terminal. Boot without storage reports the unsupported path and continues to services. Fatal exception handlers were not altered.

The regression harness requires the suite marker and `PersistentExecutionComplete` before intentionally stopping QEMU; timeout/hang remains a failure. The harness self-test passed.

- Tested source was the uncommitted working tree based on HEAD `deedcfe96bd7508e6f178dcd3c72f38d84635527` (no commit made). Source-diff SHA-256: `92B83C55A1C8229055B40DDC37FD26A3592DCD0A8315BD30775FDF2DF65FA567`.
- Native Visual Studio MSBuild 18.14.0; ARM64 compiler 19.53.37019 Preview. All four native `Kernel.vcxproj` rebuilds passed. Existing D9025 (`/sdl` overridden by `/GS-`) and LNK4210 (`.CRT` section) warnings remain.

```powershell
& $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 >nul && cd /d A:\Dev\Projects\MyOSProj && set "CL=" && msbuild.exe Kernel\Kernel.vcxproj -t:Rebuild -p:Configuration=Debug -p:Platform=x64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -v:minimal'
& $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 >nul && cd /d A:\Dev\Projects\MyOSProj && set "CL=" && msbuild.exe Kernel\Kernel.vcxproj -t:Rebuild -p:Configuration=Release -p:Platform=x64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -v:minimal'
& $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=arm64 -host_arch=amd64 >nul && cd /d A:\Dev\Projects\MyOSProj && set "CL=" && msbuild.exe Kernel\Kernel.vcxproj -t:Rebuild -p:Configuration=Debug -p:Platform=ARM64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -v:minimal'
& $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=arm64 -host_arch=amd64 >nul && cd /d A:\Dev\Projects\MyOSProj && set "CL=" && msbuild.exe Kernel\Kernel.vcxproj -t:Rebuild -p:Configuration=Release -p:Platform=ARM64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -v:minimal'
```

### Runtime regressions

Harness self-test: `& .\Tests\run-kernel-regression.ps1 -SelfTest` — PASS. x64 command: `$models = @('max','qemu64'); & .\Tests\run-kernel-regression.ps1 -Architecture x64 -CpuModels $models -TimeoutSeconds 180`.

For each ARM64 GIC version, `$profiles = @('baseline','no-framebuffer')`; run `& .\Tests\run-kernel-regression.ps1 -Architecture ARM64 -GicVersion <2|3> -Arm64Profiles $profiles -BuildCommand $buildCommand -TimeoutSeconds 180`, where `$buildCommand` is the ARM64 Debug rebuild above. ARM64 uses the Visual Studio QemuRunner with isolated EFI/LIBS/SYS image copies and writable OVMF variables.

| Architecture/profile | Result | Capture ID |
|---|---:|---|
| x64 QEMU q35 / TCG / `max` | 104 PASS / 1 unsupported SKIP / 0 FAIL | `20261210-191114-758-max-a76986ce` |
| x64 QEMU q35 / TCG / `qemu64` | 101 PASS / 4 unsupported SKIPs / 0 FAIL | `20261210-191129-194-qemu64-34af8342` |
| ARM64 QemuRunner `virt,gic-version=3`, baseline with `ramfb` | 42 PASS / 0 SKIP / 0 FAIL | `arm64-baseline-gicv3-20261210-191149-278-0bd93cc6` |
| ARM64 QemuRunner GICv3, no-framebuffer | 41 PASS / 0 SKIP / 0 FAIL | `arm64-no-framebuffer-gicv3-20261210-191153-412-16d91518` |
| ARM64 QemuRunner `virt,gic-version=2`, baseline with `ramfb` | 42 PASS / 0 SKIP / 0 FAIL | `arm64-baseline-gicv2-20261210-191200-076-85b23e34` |
| ARM64 QemuRunner GICv2, no-framebuffer | 41 PASS / 0 SKIP / 0 FAIL | `arm64-no-framebuffer-gicv2-20261210-191203-797-90487311` |

ARM64 used `cortex-a710`, TCG, one CPU, 4096 MiB and headless serial. ACPI MADT positively selected each GIC backend. Both passed context suspend/resume, timer IRQ/preemption and preserved register/stack diagnostics. QEMU version: 11.1.0 (`v11.1.0-12130-ge470268ff4`).

### Fatal-path checks and artifact identity

- x64 lower-guard fatal capture: build with `CL=/DMYOS_TEST_GUARDED_KERNEL_STACK_FAULT`, then run `& .\Tests\run-kernel-regression.ps1 -CpuModels @('max') -ExpectedFatalPattern 'MYOS KERNEL EXCEPTION: Page fault' -TimeoutSeconds 180`. Expected fatal observed; 87 PASS / 1 unsupported SKIP / 0 FAIL. Capture `20261210-190956-447-max-fa3f7931`; test Kernel SHA-256 `F19635132A4265F104703C064F55C61FB24B918F8ACE4546DDD45C2B31019040`.
- ARM64 lower-guard fatal capture: build with `CL=/DMYOS_TEST_ARM64_GUARDED_KERNEL_STACK_FAULT`, then run the ARM64 GICv3 baseline profile with `-ExpectedFatalPattern 'MYOS ARM64 EXCEPTION vector=0x0000000000000004'`. Expected fatal and guard capture passed; 32 PASS / 0 SKIP / 0 FAIL. Capture `arm64-baseline-gicv3-20261210-191018-500-46ac0230`; vector 4 FAR equals the printed guard trigger. Test Kernel SHA-256 `009CCE0CF73B644434E4BADE922A7AEB83FF395FAF5EB4E0C9C609E0723C1DB9`.
- Normal-image SHA-256: x64 `SYS\Kernel.bin` `003A33C811E3414BF861C3916AD3289148E931484BDB2208B202100D763C0387`, `BOOTX64.efi` `4679944D268083FFC28B05E7B75A55DD36C2F179FBE2E72A73F8856665BCBFF2`; ARM64 `SYS\Kernel.bin` `C62AF1EE7FC743D2C85F60E1EB87D1D2F1C6F5B209DA47D8EBD8ABCEB027F0A1`, `BOOTAA64.efi` `868503095352BFD303FA03E23AA349F2583A3E1B745BAA79FA7A536B746DE5B2`. Host `QemuRunner.exe` SHA-256 `EE59BB93792AA807A4874C0012B189B39E3AFE64B02C1CDA3760487384195E45`.
- Run directories, `serial.log`, resolved QEMU commands and JSON results remain under `%LOCALAPPDATA%\MyOSProj\KernelRegression`.

### Failed attempts and limitations

- Retained x64 worker-init failures `20261210-190133-188-max-3347a21a` and `20261210-190145-828-qemu64-b28a003c`: one KTest failure each because `CreateKernelThread` received a null thread-ID output pointer (status 4). Both logs show timer-preemption PASS; the caller was corrected to provide an ID, and the final runs above pass.
- Retained ARM64 pre-fix GICv3 timeouts `arm64-baseline-gicv3-20261210-190302-635-751e8d9c` and `arm64-no-framebuffer-gicv3-20261210-190433-231-4b89935d`: the suite reached 41/40 PASS with zero KTest failures but lacked the persistent marker because the no-storage ATA path returned before services. The no-storage path now continues; the failures remain retained.
- The S10 follow-up traced the I05 `qemu64` KTest failure (`20261210-182847-837-qemu64-d91134e7`, 94 PASS / 3 unsupported SKIP / 1 FAIL) to a peer-progress snapshot taken before the separate flags workload and without a two-thread rendezvous. The isolated retry (`20261210-182915-569-qemu64-749608ce`, 100/4/0) remains historical evidence, not proof by itself. S10's bounded diagnostic repair passed 10 current-source `qemu64` and 5 `max` captures; details and run IDs are in the [S10 task record](S10-repair-intermittent-x64-timer-preemption.md). The separate historical QMP `CpuHaltForever` stall described in the architecture roadmap remains unverified and is not closed by S10.
- Runtime is QEMU TCG, single CPU only; physical hardware and SMP are not claimed. ARM64 QEMU exposes no AHCI and does not support ATA PIO. S01-specific parity gaps/follow-ups: none. S02/S04 remain separate tasks; SMP, protected user execution, syscall services and full work queues are outside scope.

## Completion

S01 acceptance is complete for x64 and ARM64. The canonical manifest carries architecture-specific build/runtime evidence and `parityGaps: []`. No commit or push was made.
