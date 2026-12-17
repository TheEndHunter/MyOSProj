# S05 — User thread and scheduler context model

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** M03, S02

**Wave:** 5 | **Status:** VERIFIED (2026-12-17)

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: ThreadManager, CpuArchitecture, ProcessManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Separate kernel callbacks from runnable user threads, add owned kernel stack/user stack metadata and architecture return context
2. retain trusted process identity
3. define thread start/stop/join and multiwait lifecycle
4. keep user entry disabled until U03


## Acceptance tests and evidence

- [x] Kernel thread tests still pass.
- [x] Invalid user-context inputs are rejected.
- [x] Prepared-context ownership and process/stack-reference rollback after injected stack-allocation and native-context-initialization failures are runtime-verified on x64 and ARM64.

- [x] Existing applicable regression tests pass; exact commands and remaining unavailable checks are recorded below.
- [x] Relevant roadmaps are updated with implemented scope, actual evidence and remaining limitations.

## Current-source verification checkpoint — VERIFIED (2026-12-17)

- Base/final commit `b1d14ec5fdac146864cd42d8254aeac56301cf73`; changes are in the worktree and are identified by tested source-diff SHA-256 `93DB150E394994CF8E4D2C9EE06DA56DC8B95009FDEE35BFF2A799373D1CDC41`. M03 and S02 prerequisites are VERIFIED. Shared behavior retains process identity for kernel callbacks, validates executable and writable user mappings, keeps a guarded execution stack and process reference for prepared metadata, sanitizes native return state and supports multiple joiners without premature reclamation.
- `ProcessManager::CommitUserRange`/`DecommitUserRange` extend the existing process-memory API. Commit verifies a live scoped grant for every page with rights matching the requested permissions; a missing page grant denies the whole range before any mapping. Debug-only context probes confirm successful prepared metadata, stack resources and process reference retention/release; injected kernel-stack allocation failure and post-retention native-context initialization failure both roll back. User entry remains disabled until U03.
- Native Visual Studio MSBuild used `call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=<x64|arm64> -host_arch=x64 >nul && "A:\Programs\Microsoft Visual Studio\18\Insiders\MSBuild\Current\Bin\MSBuild.exe" "D:\Dev\Projects\MyOSProj\Kernel\Kernel.vcxproj" /t:Build /p:Configuration=<Debug|Release> /p:Platform=<x64|ARM64> /p:SolutionDir=D:\Dev\Projects\MyOSProj\ /m /nologo`; x64 Debug, x64 Release, ARM64 Debug and ARM64 Release all PASS. `Tests\run-kernel-regression.ps1 -SelfTest` PASS.
- x64 command: `Tests\run-kernel-regression.ps1 -Architecture x64 -CpuModels @('max','qemu64') -TimeoutSeconds 180`. `max`: 178 PASS / 2 SKIP / 0 FAIL (one unsupported TSC capability; one unattached optional F01 fixture), run `20261217-195749-499-max-9ca50d2e`. `qemu64`: 174 PASS / 6 SKIP / 0 FAIL (five unsupported XSAVE/AVX/TSC capabilities; one unattached optional F01 fixture), run `20261217-195803-507-qemu64-d77cf2db`.
- ARM64 QemuRunner command per GIC version: `Tests\run-kernel-regression.ps1 -Architecture ARM64 -GicVersion <2|3|4> -Arm64Profiles @('baseline','no-framebuffer') -TimeoutSeconds 180 -BuildCommand $buildCommand`; `$buildCommand` records the native ARM64 Debug MSBuild command above. GICv2: baseline 142/1/0, `arm64-baseline-gicv2-20261217-195832-042-2ce6ee8a`; no-framebuffer 141/1/0, `arm64-no-framebuffer-gicv2-20261217-195836-720-986a79f6`. GICv3: baseline 142/1/0, `arm64-baseline-gicv3-20261217-195832-034-0b4251ad`; no-framebuffer 141/1/0, `arm64-no-framebuffer-gicv3-20261217-195836-720-b6cc68d9`. GICv4: baseline 143/1/0, `arm64-baseline-gicv4-20261217-195832-034-441d2eb6`; no-framebuffer 142/1/0, `arm64-no-framebuffer-gicv4-20261217-195836-708-7d9d3203`. Counts are PASS/SKIP/FAIL; the single skip per capture is the unattached optional F01 fixture, with zero unsupported skips and failures. All eight captures include the new user-range authorization, prepared ownership and rollback diagnostics as PASS.
- Runtime artifact SHA-256: x64 Debug `Kernel.bin` `B8EB8CEF464A6E1545163132E80E14A37DE594CF8E5664947A34451DC0244FCF`, `BOOTX64.efi` `F198437FB6A5969338504649F506A8689263A31D83CF01CAB69D61197E30B4C5`; ARM64 Debug `Kernel.bin` `49311204F8DC4632F14FE631A0B04D8E8870ABC0A30AE8302474CA7A5A5C3952`, `BOOTAA64.efi` `544257B0EEA411287BAA527B4EEA4475A3ADF705EF678671D3AD447B51506492`. Harness SHA-256 `C4D06439320693B6F586BC9829B971C26E249D253EC55ACF6FD460D0B333A210`. ARM64 result JSON records the same source-diff hash and artifacts. Results and logs are under `%LOCALAPPDATA%\MyOSProj\KernelRegression\<run-id>`.
- The modified `Kernel\Kernel.vcxproj` was included in all four builds (SHA-256 `8CD648E59E74129A48310A37CAA8CED91D8ECF843863B43555E1776C0850E4B1`). The pre-existing untracked `GraphicsDiagnostics.cpp/.h` files were preserved and are empty (both SHA-256 `E3B0C44298FC1C149AFBF4C8996FB92427AE41E4649B934CA495991B7852B855`). No architecture-exclusive behavior or S05 parity gap remains. Runtime was one-core QEMU/QemuRunner TCG; physical-hardware, SMP and user-mode execution are not claimed. U03 remains a separate gate.

## Execution and stop rules

- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)

- Managed Runtime Interfaces/ALL-TASKS.md#S05
