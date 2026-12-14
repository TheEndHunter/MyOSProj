# F02 — Partition parser and block-cache adversarial tests

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** F01

**Wave:** 4 | **Status:** VERIFIED — shared x64/ARM64 scope (2026-12-14)

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: LibKernel/FileSystem, partition and block-cache implementations. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Extend existing synthetic KTests for bad GPT CRC, oversized entry array, overlapping/out-of-range partitions, extended MBR loop, insufficient capacity and parent bounds
2. exercise cache hit, eviction, bypass and write invalidation via mock


## Acceptance tests and evidence

- [x] No out-of-bounds device access.
- [x] Correct byte counts and cache invalidation.
- [x] Kernel test evidence on x64 and ARM64; host-test availability assessed and limitation recorded.

- [x] Existing applicable regression tests pass; exact commands and unavailable configurations are recorded.
- [x] Relevant roadmap and task records contain implemented scope, evidence and remaining limitations.

## Current implementation and validation (2026-12-14)

F02 is VERIFIED for its shared x64/ARM64 scope. The worktree is based on HEAD `88960d38b7c7071af40221f2ed17c4ad5a49b833`; no commit was created. `Partitioning.cpp` rejects overlapping MBR/GPT extents and checks output capacity before writing during the result pass, returning zero reported entries when a changing second scan fails. The existing GPT bounds/CRC limits and bounded EBR-cycle detection are exercised by synthetic fixtures. `BlockCacheDevice` production behavior was not changed; `StorageDiagnostics.cpp` now tests cache hit, FIFO eviction, bypass I/O size/counts and write invalidation against a writable 32-sector mock.

Host-side unit tests were unavailable: the repository has no configured host test harness for these kernel/LibKernel APIs (the `Tests/ExtFilesystemTests` placeholders are empty and outside the solution). The equivalent focused KTests ran in the x64 and ARM64 kernel regression profiles.

### Native builds and harness

- Native Visual Studio 2026 MSBuild 18.14.0 built the solution successfully for x64 Debug, x64 Release, ARM64 Debug and ARM64 Release. Each build used `VsDevCmd.bat` with `-host_arch=amd64` and the target `-arch` (`amd64` or `arm64`), followed by `MSBuild.exe MyOSProj.slnx /m /t:Build /p:Configuration=<Debug|Release> /p:Platform=<x64|ARM64> /nologo /v:minimal`. No build errors; existing unrelated CRT/LTCG, LibBoot return-path, and QemuRunner nullable warnings remain.
- Harness self-test: PASS with F02 complete/missing-marker checks.

Native build commands (run from PowerShell; all four succeeded):

```powershell
& $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 >nul && cd /d "D:\Dev\Projects\MyOSProj" && "A:\Programs\Microsoft Visual Studio\18\Insiders\MSBuild\Current\Bin\MSBuild.exe" "MyOSProj.slnx" /m /t:Build /p:Configuration=Debug /p:Platform=x64 /nologo /v:minimal'
& $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 >nul && cd /d "D:\Dev\Projects\MyOSProj" && "A:\Programs\Microsoft Visual Studio\18\Insiders\MSBuild\Current\Bin\MSBuild.exe" "MyOSProj.slnx" /m /t:Build /p:Configuration=Release /p:Platform=x64 /nologo /v:minimal'
& $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=arm64 -host_arch=amd64 >nul && cd /d "D:\Dev\Projects\MyOSProj" && "A:\Programs\Microsoft Visual Studio\18\Insiders\MSBuild\Current\Bin\MSBuild.exe" "MyOSProj.slnx" /m /t:Build /p:Configuration=Debug /p:Platform=ARM64 /nologo /v:minimal'
& $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=arm64 -host_arch=amd64 >nul && cd /d "D:\Dev\Projects\MyOSProj" && "A:\Programs\Microsoft Visual Studio\18\Insiders\MSBuild\Current\Bin\MSBuild.exe" "MyOSProj.slnx" /m /t:Build /p:Configuration=Release /p:Platform=ARM64 /nologo /v:minimal'
```

Regression commands run from PowerShell:

```powershell
$pwsh = (Get-Command pwsh.exe).Source
$script = (Resolve-Path .\Tests\run-kernel-regression.ps1).Path
$x64Image = (Resolve-Path .\bin\x64\Debug).Path
$arm64Image = (Resolve-Path .\bin\ARM64\Debug).Path
$runner = (Resolve-Path .\Tools\x64\Debug\QemuRunner).Path
$x64Results = Join-Path $env:LOCALAPPDATA 'MyOSProj\KernelRegression\F02-x64'
$arm64Results = Join-Path $env:LOCALAPPDATA 'MyOSProj\KernelRegression\F02-ARM64'
& $pwsh -NoProfile -File $script -SelfTest
& $pwsh -NoProfile -Command "& '$script' -Architecture x64 -CpuModels @('max','qemu64') -ImageDirectory '$x64Image' -ResultsDirectory '$x64Results'"
& $pwsh -NoProfile -Command "& '$script' -Architecture ARM64 -GicVersion 3 -Arm64Profiles @('baseline','no-framebuffer') -ImageDirectory '$arm64Image' -RunnerDirectory '$runner' -BuildCommand 'MSBuild MyOSProj.slnx /p:Configuration=Debug /p:Platform=ARM64' -ResultsDirectory '$arm64Results'"
& $pwsh -NoProfile -Command "& '$script' -Architecture ARM64 -GicVersion 2 -Arm64Profiles @('baseline','no-framebuffer') -ImageDirectory '$arm64Image' -RunnerDirectory '$runner' -BuildCommand 'MSBuild MyOSProj.slnx /p:Configuration=Debug /p:Platform=ARM64' -ResultsDirectory '$arm64Results'"
```

### Runtime evidence

- Final post-build x64 QEMU TCG `max`, run `20261214-191803-407-max-8c3415e7`: 144 PASS / 1 expected unsupported SKIP / 0 FAIL; zero unexpected skips. `qemu64`, run `20261214-191818-535-qemu64-52214db7`: 140 PASS / 5 expected unsupported SKIPs / 0 FAIL; zero unexpected skips. Both explicitly pass `x64 HPET fallback counter advances with validated frequency`; the invariant-TSC SKIP is expected because the validated HPET source is available.
- Final post-build ARM64 QemuRunner GICv3 baseline/no-framebuffer, runs `arm64-baseline-gicv3-20261214-191846-640-cb66321c` and `arm64-no-framebuffer-gicv3-20261214-191851-405-45709fce`: 72/0/0 and 71/0/0 PASS/SKIP/FAIL.
- Final post-build ARM64 QemuRunner GICv2 baseline/no-framebuffer, runs `arm64-baseline-gicv2-20261214-191855-863-879249db` and `arm64-no-framebuffer-gicv2-20261214-191900-071-423f53cc`: 72/0/0 and 71/0/0 PASS/SKIP/FAIL.
- Every final capture reports suite PASS, persistent-worker PASS, controlled stop after persistent execution, all required storage markers present, zero FAIL and zero unexpected SKIP. ARM64 results record source revision `88960d38b7c7071af40221f2ed17c4ad5a49b833` and source-diff SHA-256 `4C98DF15CECD65204DC6C2439BB496636BE21D07A9A9FFD07D190CCF52AD142D`.
- Final Debug kernel image SHA-256, confirmed identical in the booted runtime images: x64 `A480149C5EEBC8F576EC5D9A33650B4E6439254FDB3A4B2B441049B70D65D9CE`; ARM64 `2E741CC4ECBEF86654328CBC6D43356180A4CAA419E625509F7E4D6147F0D81E`.
- The prerequisite F01 fixture regressions also pass on the current parser: x64 AHCI `max`/`qemu64` runs `20261214-191433-511-max-daa2b3a5` and `20261214-191448-856-qemu64-d2bef101` (148/1/0 and 144/5/0), with the fixture SHA-256 unchanged. ARM64 VirtIO GICv3 baseline run `arm64-baseline-gicv3-20261214-191507-401-2d38bc81` passes 75/0/0. The first no-framebuffer fixture run `arm64-no-framebuffer-gicv3-20261214-191512-264-4592ac87` is preserved; two ARM64 thread-stack/cooperative-thread diagnostics failed before F01 storage checks. A same-profile retry `arm64-no-framebuffer-gicv3-20261214-191527-377-f0a23c2a` passes 74/0/0. This intermittent thread-test failure is recorded, not counted as a passing capture or attributed to F02.
- The first ARM64 GICv3 attempts used the pre-change Debug image and failed harness marker validation (no F02 markers); they are preserved under `F02-ARM64` as runs `arm64-baseline-gicv3-20261214-190942-916-334a7ba9` and `arm64-no-framebuffer-gicv3-20261214-190947-525-45924816`. After the current-source ARM64 Debug build, all four GICv2/v3 profiles passed.
- Runtime evidence is QEMU/QemuRunner TCG with a single virtual CPU. Physical storage hardware, SMP, and a host-side unit-test harness were not exercised. x64 and ARM64 share the same parser/cache contract and diagnostics; no parity gap remains for F02.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#F02
