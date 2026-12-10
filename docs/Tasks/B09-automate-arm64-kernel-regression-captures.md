# B09 — Automate ARM64 kernel regression captures

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` (historical plan baseline).

**Reviewed source reference:** `ee34755be56a2b364c2748ba5c59b6f18eef4022` (9 December 2026); inspect actual HEAD before work.

**Prerequisites:** B02, B03, B04

**Wave:** 3 | **Status:** VERIFIED

**Architecture scope:** `paired_backend`; ARM64 regression backend only, paired with the x64 scope of B02. The overall integration parity checkpoint remains open until B02, B09 and G01 criteria pass. Read the assigned manifest entry and [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Provide repeatable, machine-readable ARM64 Debug runtime evidence equivalent to B02, using the existing Visual Studio Qemu/QemuRunner workflow and serial output. Reuse the existing capture, timeout, parser and result-format infrastructure rather than building a second independent harness. Do not alter kernel execution semantics, implement GICv2, SMP, or unrelated features in this task.

## Implementation steps (in order)

1. Check HEAD, working-tree status, prerequisite status and recorded evidence. Inspect `Tests/run-kernel-regression.ps1`, `QemuManager/Properties/launchSettings.json`, `QemuManager/Settings.json`, QemuRunner source, and ARM64 serial/KTest output. Determine the exact generated QemuRunner executable, matching target image directory and firmware path; do not guess their locations.
2. Add an explicit ARM64 capture mode or adapter to the existing regression infrastructure. Invoke the existing QemuRunner target architecture/configuration/image-directory workflow with the appropriate ARM64 firmware and platform settings; preserve the Visual Studio launch workflow. Do not replace it with an unrelated manually assembled boot path or ImageBuilder workflow.
3. Require current-source ARM64 Debug output, recording the build command, commit/worktree provenance and artifact identity. Use native Visual Studio MSBuild in the initialized Developer environment. Do not accept a stale image as current-source evidence.
4. Run in isolated staging directories with independent writable firmware variable storage where applicable. Capture the resolved machine, CPU model, accelerator, controller version, CPU count, exact runner arguments, resolved QEMU command, serial output and result. Make normal test runs start without a debugger halt. Keep existing settings intact: use isolated copies or restore temporary settings even after failure.
5. Reuse B02 result classification and completion rules; require the actual ARM64 suite completion marker and reject a timeout, missing marker or reported FAIL. Preserve supported-feature SKIPs separately from passes. A missing required diagnostic or unexpected SKIP must not silently count as success. Use actual KTest names from the source, not invented marker text.
6. Capture the supported ARM64 GICv3 baseline and a headless no-framebuffer run, with both boot handoff and VMM checks and all currently applicable CRT, context, scheduler, timer, memory and filesystem diagnostics. Use the firmware-discovered UART through the existing serial path. Physical storage/controller tests remain conditional on exposed hardware, with documented reasons for skips.
7. Provide a GICv2 profile/configuration option for future validation if the runner supports it, but do not require an unavailable GICv2 backend to pass B09. Mark it blocked by I05 until implemented, then use the same harness to capture GICv2 evidence under I05. Similarly, prepare explicit CPU-count arguments only if supported; do not claim secondary CPU/SMP functionality before P06/P05 validation.
8. Run the parser/harness self-tests for ARM64 synthetic PASS, FAIL, timeout, missing completion marker and unsupported-feature SKIP. Run the existing x64 harness self-tests and relevant x64 regression checks to ensure no regression. Retain real expected-fatal fixture support separately; a synthetic self-test is not proof that a real fatal path was exercised.
9. Store logs, commands, artifacts and result records outside tracked build outputs, as in B02. Record exact commands, source/artifact provenance and actual results in this task. Update `TASK_INDEX.md`, `task-manifest.json`, and `ARCHITECTURE_ROADMAP.md` consistently. Keep B02's historical x64 acceptance scope intact.

## Acceptance tests and evidence

- [x] Existing Visual Studio/QemuRunner ARM64 Debug workflow remains usable; automated capture uses that same runner and target output.
- [x] ARM64 GICv3 normal and no-framebuffer runs show post-handoff liveness, applicable diagnostics and complete suite PASS on a current-source image.
- [x] Synthetic FAIL, missing suite marker and timeout are rejected; unsupported SKIPs are classified separately from PASS.
- [x] Each run records exact architecture, machine, CPU model, controller profile, CPU count, build/artifact provenance, command and serial log.
- [x] GICv2 and SMP remain explicitly conditional on I05 and P06/P05; no false support or untested claims.
- [x] Existing x64 regression capture behavior remains correct, including its max/qemu64 profiles; report actual applicable tests and limitations.
- [x] Update task, manifest architectureStatus and parity gaps, task index and roadmap; no generated binaries or private local logs committed.

## Revalidation evidence (2026-12-10)

- Base and tested source revision: `e301765383a459409339907ffa9c26aa344f987b`. Kernel and bootloader source trees were unchanged. ARM64 Debug Kernel, ARM64 Debug Bootloader (including LibBoot/UEFI references), x64 Debug Kernel and Bootloader, and host x64 Debug QemuRunner were rebuilt with native Visual Studio MSBuild 18.14.0; builds succeeded. Existing compiler/linker warnings remain, including ARM64 LibBoot C4715 and the kernel/bootloader D9025/LNK4210 warnings.
- Exact ARM64 Kernel build command:

  ```powershell
  & $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=arm64 -host_arch=amd64 >nul && cd /d A:\Dev\Projects\MyOSProj && set "CL=" && msbuild.exe Kernel\Kernel.vcxproj -t:Rebuild -p:Configuration=Debug -p:Platform=ARM64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -v:minimal'
  ```

- Exact ARM64 Bootloader and QemuRunner build commands:

  ```powershell
  & $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=arm64 -host_arch=amd64 >nul && cd /d A:\Dev\Projects\MyOSProj && set "CL=" && msbuild.exe Bootloader\Bootloader.vcxproj -t:Rebuild -p:Configuration=Debug -p:Platform=ARM64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -v:minimal'
  & $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 >nul && cd /d A:\Dev\Projects\MyOSProj && set "CL=" && msbuild.exe QemuManager\QemuRunner.csproj -t:Rebuild -p:Configuration=Debug -p:Platform=x64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -v:minimal'
  ```

- Exact x64 compatibility-check build commands:

  ```powershell
  & $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 >nul && cd /d A:\Dev\Projects\MyOSProj && set "CL=" && msbuild.exe Kernel\Kernel.vcxproj -t:Rebuild -p:Configuration=Debug -p:Platform=x64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -v:minimal'
  & $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 >nul && cd /d A:\Dev\Projects\MyOSProj && set "CL=" && msbuild.exe Bootloader\Bootloader.vcxproj -t:Rebuild -p:Configuration=Debug -p:Platform=x64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -v:minimal'
  ```

- The ARM64 captures used `Tools\x64\Debug\QemuRunner\QemuRunner.exe` with runner arguments `ARM64 debug <isolated image directory>`, QEMU 11.1.0, firmware revision `885fac39b5da199ffa1af661e1917b50d1d8dc7f`, `virt,gic-version=3`, CPU `cortex-a710`, TCG, 4096 MiB, one CPU, `-display none`, and serial-to-file. The baseline retained `-device ramfb`; the no-framebuffer profile omitted it. Each run staged separate EFI/LIBS/SYS directories and writable OVMF variables. The resolved command, isolated settings, serial log and JSON result are retained in each run directory below.

  ```powershell
  & '.\Tests\run-kernel-regression.ps1' -Architecture ARM64 -BuildCommand $buildCommand -TimeoutSeconds 90
  ```

  | Profile | Runtime result | Serial evidence | Capture directory |
  |---|---|---|---|
  | GICv3 baseline | 38 PASS / 0 SKIP / 0 FAIL; suite marker observed | `[EARLY] Kernel entry after ExitBootServices.`; boot handoff, physical memory and ARM64 VMM PASS; `[ARM64 GIC] using ACPI MADT GICD/GICR`; `[KTEST] ARM64 kernel diagnostic suite: PASS` | `%LOCALAPPDATA%\MyOSProj\KernelRegression\arm64-baseline-gicv3-20261210-165346-578-22ef707b` |
  | GICv3 no-framebuffer | 37 PASS / 0 SKIP / 0 FAIL; suite marker observed | `No usable GOP framebuffer; continuing without graphics: NOT_FOUND`; post-EBS entry, boot handoff, physical memory and ARM64 VMM PASS; ACPI MADT GICD/GICR; suite PASS | `%LOCALAPPDATA%\MyOSProj\KernelRegression\arm64-no-framebuffer-gicv3-20261210-165348-858-fe6aa84d` |

- Both serial logs report timer-preemption diagnostics and cooperative/timer-preemptive thread coverage PASS. The platform exposed no AHCI functions (five PCI functions total); ATA PIO is unsupported on ARM64. No physical-storage test is claimed. The harness self-test passed for both architectures, covering PASS/FAIL, missing marker, timeout, supported-feature/conditional SKIP classification, unexpected SKIP rejection, required-diagnostic enforcement and expected-fatal mode.
- Current-source x64 compatibility checks also passed after rebuilding the x64 Debug Kernel and Bootloader: QEMU `max` 103 PASS/1 unsupported SKIP/0 FAIL and `qemu64` 100 PASS/4 unsupported SKIPs/0 FAIL. Captures are `%LOCALAPPDATA%\MyOSProj\KernelRegression\20261210-165346-467-max-7e810c7e` and `%LOCALAPPDATA%\MyOSProj\KernelRegression\20261210-165359-040-qemu64-c346871a`.
- SHA-256: ARM64 `SYS\Kernel.bin` `4DA5784FC1D5A802A7E6F37A5045394B2B67C3B8FFB54C433B9A7B8F8D658FA1`; `EFI\efi\boot\BOOTAA64.efi` `7D818EBE76F71A73E69BAC4D1A00646ECA5EA2550060BD2EBA1554CA5CE43B74`; host `QemuRunner.exe` `EE59BB93792AA807A4874C0012B189B39E3AFE64B02C1CDA3760487384195E45`. The same ARM64 kernel and EFI hashes are recorded in both result JSON files.
- GICv2 remains unimplemented and unvalidated under I05; the GIC-version parameter prepares a future capture only. SMP remains out of scope and gated by P06/P05. Native user execution is not claimed. B09 does not close the integration gate (G01 remains) or the shared `guarded_stacks` gate (M08/I05/M09 remain).

## Execution and stop rules

If prerequisites or the environment are unavailable, record the exact blocker and stop rather than fabricate success. Inspect existing implementation before editing; reuse B02, B03 and B04 functionality. Do not perform dependent work or unrelated refactoring. Report changed paths, commands, builds, PASS/FAIL/SKIP/BLOCKED results, remaining gaps, and base/final commit. Do not commit or push without approval.
