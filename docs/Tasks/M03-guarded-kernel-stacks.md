# M03 — Guarded kernel stacks

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** M01

**Wave:** 3 | **Status:** IMPLEMENTED_UNVALIDATED (thread-stack contract passes on x64 and ARM64; ARM64 destructive guard-fault fixture is blocked by I05)

**Architecture scope:** `shared`; verify guarded thread-stack implementation and permissions on both x64 and ARM64. Do not make M03 depend on I05; I05 consumes this contract for ARM64 BSP exception/entry stacks. See the manifest gap entry for current ARM64 validation status.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: VMM, ThreadManager, x64 GDT/TSS setup and both architecture stack backends. Paths marked proposed may not exist. Do not implement dependent work packages or unrelated refactors. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Create/reuse a kernel virtual stack allocator with unmapped guard page(s), mapped supervisor NX stack and architecture-appropriate ownership policy; BSP entry/exception stacks and scheduler stacks remain in M08/I05 and M09
2. use it for thread stacks on both x64 and ARM64, preserve each ABI's alignment and ownership rules
3. free only from other context after quiescence
4. document boot stack exceptions


## Acceptance tests and evidence

- [x] Normal thread/preemption KTests pass on x64 and ARM64.
- [x] An x64 lower-guard access causes the expected isolated fatal diagnostic in a separate VM.
- [x] Both architectures demonstrate unmapped guards, supervisor permissions and correct stack lifetime. ARM64 destructive fault injection is separately recorded as BLOCKED under I05; the common checks are not weakened.
- [x] Adjacent thread stacks do not alias.
- [x] Failure injection releases all resources.
- [ ] ARM64 destructive guard-fault fixture — BLOCKED by I05 guarded exception/entry-stack validation; follow-up: I05.

- [x] Existing applicable x64 and ARM64 regression tests pass; exact profiles and captures are recorded above.
- [x] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Consolidated requirements / baseline-specific correction
Library §35: implement KernelStack with independently owned physical pages, size/alignment validation, zeroed supervisor RW/NX backing, rollback and execution references. Preserve the current x64 continuation-based preemption (do not recreate a removed separate resume stack); implement the equivalent guarded thread-stack contract on ARM64. BSP x64 RSP0/IST stacks belong to M08, ARM64 BSP exception/entry stacks to I05, and scheduler stacks on both architectures to M09. Verify local changes before editing.
These corrections take precedence over older overlapping steps above; do not expand scope into named sibling tasks.

## Implementation and verification evidence (2026-12-10)

- Integrated the existing `KernelStack` owner into `ThreadManager` on x64 and ARM64. Both architectures now use guarded supervisor RW/NX thread stacks and retain their execution-context references until the thread is quiescent and reaped. The removed separate x64 resume stack was not recreated. BSP exception/entry stacks and scheduler stacks remain in M08/I05 and M09.
- Added kernel-page permission queries to both VMM backends and Debug page-allocation failure injection. Diagnostics cover unmapped guards, supervisor-only RW/NX mappings, stack lifetime, disjoint thread-stack reservations, context-initialization rollback, and partial physical-page allocation rollback/recovery. The ARM64 partial-allocation diagnostic is included in the aggregate VMM result, so its failure prevents the ARM64 suite PASS marker.
- Source HEAD: `8506c1d4b5a7aeeb0d452d2c93bbfe29c45320c4`; no commit was created. Runtime evidence used this HEAD plus the uncommitted M01, M02, M03 and B05 worktree changes. Native MSBuild 18.14.0, toolset `v145`, used `A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat -arch=amd64 -host_arch=amd64`. x64 and ARM64 Debug/Release `Kernel.vcxproj` builds passed; ARM64 Debug was rebuilt after the aggregate-result fix. Existing D9025 `/sdl`/`/GS-` and LNK4210 CRT-section warnings remain.

  Exact MSBuild invocations (run from `A:\Dev\Projects\MyOSProj` after the stated `VsDevCmd.bat` setup; `CL` was cleared):

  ```powershell
  msbuild.exe Kernel\Kernel.vcxproj -t:Rebuild -p:Configuration=Debug -p:Platform=x64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -v:minimal
  msbuild.exe Kernel\Kernel.vcxproj -t:Build -p:Configuration=Debug -p:Platform=ARM64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -v:minimal
  msbuild.exe Kernel\Kernel.vcxproj -t:Build -p:Configuration=Release -p:Platform=x64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -v:minimal
  msbuild.exe Kernel\Kernel.vcxproj -t:Build -p:Configuration=Release -p:Platform=ARM64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -v:minimal
  ```

- x64 Debug QEMU baseline command:

  ```powershell
  & '.\Tests\run-kernel-regression.ps1' -QemuPath 'C:\Program Files\qemu\qemu-system-x86_64.exe' -ImageDirectory '.\bin\x64\Debug' -OvmfDirectory '.\Tools\x64\Debug\QemuRunner\OVMF_BIN\Latest\x64\Debug' -ResultsDirectory (Join-Path $env:LOCALAPPDATA 'MyOSProj\M03\x64-debug-clean') -CpuModels @('max','qemu64') -TimeoutSeconds 180
  ```

  Result: `max` 103 PASS/1 unsupported SKIP/0 FAIL; `qemu64` 100 PASS/4 unsupported SKIPs/0 FAIL. Both reached the suite PASS marker and passed the guarded-stack mapping, permissions, lifetime, non-aliasing and allocation-rollback diagnostics. Captures: `%LOCALAPPDATA%\MyOSProj\M03\x64-debug-clean\20261210-100204-681-max-80df17e5` and `%LOCALAPPDATA%\MyOSProj\M03\x64-debug-clean\20261210-100217-013-qemu64-255480d9`. Both captured x64 `SYS\Kernel.bin` artifacts have SHA-256 `7FB78C60CD4BFE256B270BDBA922815BA22634692F1073242713D201DAA00F0B`. The normal x64 Debug rebuild confirmed the opt-in fault-probe trigger string is absent.
- The isolated x64 lower-guard probe was built by setting `CL=/DMYOS_TEST_GUARDED_KERNEL_STACK_FAULT` and invoking `msbuild.exe Kernel\Kernel.vcxproj -t:Build -p:Configuration=Debug -p:Platform=x64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -v:minimal` under the same `VsDevCmd.bat` setup. It was run with `& '.\Tests\run-kernel-regression.ps1' -QemuPath 'C:\Program Files\qemu\qemu-system-x86_64.exe' -ImageDirectory '.\bin\x64\Debug' -OvmfDirectory '.\Tools\x64\Debug\QemuRunner\OVMF_BIN\Latest\x64\Debug' -ResultsDirectory (Join-Path $env:LOCALAPPDATA 'MyOSProj\M03\x64-guard-fault') -CpuModels @('max') -TimeoutSeconds 180 -ExpectedFatalPattern 'MYOS KERNEL EXCEPTION: Page fault'`. It passed: 87 PASS/1 unsupported SKIP/0 FAIL, expected fatal observed. The serial log records vector 14, error `0x2`, and CR2 `0xFFFF800001400000`. Capture: `%LOCALAPPDATA%\MyOSProj\M03\x64-guard-fault\20261210-095350-222-max-53af4afd\serial.log`; the test image's `Kernel.bin` SHA-256 is `65F45A7CC7AE3B3A33F89A74D9704C406ED2AFE9F6DDB0E662F02FECD182764A`.
- ARM64 Debug used `Start-Process -FilePath (Join-Path $stage 'QemuRunner.exe') -ArgumentList @('ARM64','debug','A:\Dev\Projects\MyOSProj\bin\ARM64\Debug') -WorkingDirectory $stage`, with `$stage = Join-Path $env:LOCALAPPDATA 'MyOSProj\M03\arm64-debug'`, isolated staging and writable OVMF variables. The QEMU profile was `virt,gic-version=3`, `cortex-a710`, TCG, one CPU, 4096 MiB, headless (`-display none`) with no `ramfb` and `HaltOnStart=false`. Result: 37 PASS/0 SKIP/0 FAIL, aggregate suite PASS; the stack mapping, allocation rollback, thread-context rollback, disjointness and quiescent-release diagnostics all passed. Capture: `%LOCALAPPDATA%\MyOSProj\M03\arm64-debug\qemu_20261210-095103.log`; resolved command: `%LOCALAPPDATA%\MyOSProj\M03\arm64-debug\qemu_command_20261210_095103.txt`; Debug `Kernel.bin` SHA-256: `3C61AD54A3508DEAED33B4EE0062EE633926D7746D78B91CC7589D5A640AC61F`. QemuRunner exited `0xC000013A` after the suite marker was captured, and the QEMU child was stopped by its recorded PID; this is runner teardown, not a KTest failure.
- The ARM64 destructive guard-fault fixture was not run. I05 still has an unchecked acceptance criterion for guarded BSP exception/entry-stack lifetime and protections; track this specific fixture as BLOCKED under I05. ARM64 non-destructive guard, permission, lifetime, allocation-failure and non-aliasing checks passed. This does not make M03 depend on I05 or close the wider `guarded_stacks` gate, which also includes M08 and M09.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#M03
- OS Event Model Design/T03-guarded-kernel-stacks-and-safe-stack-ownership.md
