# B04 — Audit boot handoff and optional resources

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** B01

**Wave:** 2 | **Status:** IMPLEMENTED_UNVALIDATED — missing-font and injected retry scenarios pass; no-framebuffer post-handoff evidence pending

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: Bootloader/Entry.cpp, LibCommon/BootProtocol/BootInformation.h, boot and kernel startup. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Keep MYOSBOOT v1 contract
2. validate ranges/counts/alignment and overlapping reservations before allocator access
3. obtain stable boot device/partition identity when available and use append-only protocol evolution if necessary
4. test no framebuffer, missing optional assets and no LIBS
5. preserve EFI/SYS/LIBS separation and no firmware calls after ExitBootServices


## Acceptance tests and evidence

- [x] Malformed handoff rejected before allocation (ARM64 Debug runtime KTest reports PASS; `KernelMain` validates before allocator initialization).
- [x] no-LIBS boot reaches recovery diagnostics (Visual Studio Qemu profile; QemuRunner attached SYS+EFI only; x64 kernel diagnostic suite PASS).
- [x] Missing optional font is nonfatal (x64 Debug boot with LIBS present but without `Fonts`; handoff and complete kernel diagnostic suite PASS).
- [ ] Missing optional framebuffer is nonfatal end-to-end. ARM64 Debug without `ramfb` logs the no-GOP warning and reaches the `ExitBootServices` call, but no post-handoff serial/display evidence was observable.
- [x] Injected stale map key causes a successful retry without allocation between the refreshed map and `ExitBootServices` (x64 Debug test build; handoff and complete kernel diagnostic suite PASS).

- [x] Existing applicable x64 regression suite passes; report exact commands and remaining unrun configurations.
- [x] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Implementation and validation record

- Base/final commit: `286b3c5dfaf6ba76f5303c79a2e44b03bc4b158c` (same commit; B04 changes are uncommitted). The B01 prerequisite commit `16e6ca826bc65af2e5f2561337be34c38e1afe99` is an ancestor of this checkout. The pinned task baseline is `91232f6cdc160c54bfc637d217c10fdc7fe4d409`.
- MYOSBOOT remains version 1 and 272 bytes. The existing `BootDevice` fields now carry validity flags and EFI Hard Drive Device Path partition identity when available; no structure layout or version changed.
- Added allocation-free full handoff validation for pointer/count/alignment/range bounds, usable memory ranges, overlapping memory descriptors, module metadata and optional framebuffer bounds. Overlapping reserved ranges remain valid and are treated as a union by the page allocator; the debug regression checks that case.
- `KernelMain` validates the complete handoff before allocator initialization. The bootloader validates the constructed handoff before `ExitBootServices`. A failed `ExitBootServices` call no longer triggers pool cleanup or other Boot Services calls; retries use only `GetMemoryMap` and `ExitBootServices`.
- QemuRunner now requires only the SYS and EFI volume folders; it attaches LIBS when present and reports when the optional LIBS folder is absent. This makes the no-LIBS boot case runnable through the existing Visual Studio Qemu profile.
- Boot-device identity is read from the SYS volume's EFI Device Path. LIBS is probed only as an optional volume and is not required for kernel startup. A missing PSF font is optional; malformed or unreadable font data still reports an error. Missing GOP framebuffer was already logged as a warning and continued without graphics.
- Moved the shared PSF assets from `LibBoot\Assets\Fonts` to `Assets\Common\Fonts`. `scripts\stage-assets.ps1` copies `Assets\Common` first, then `Assets\<Platform>\<Configuration>`, preserving relative paths under `bin\<Platform>\<Configuration>\LIBS`; platform/configuration files intentionally override a same-path common file. `Kernel.vcxproj` invokes this script after each Kernel build. The bootloader now looks up the optional font on LIBS, and `GetFileInfo` no longer waits for a key when an ordinary file lookup returns `NotFound`.

### Build/test evidence

- Native solution builds were run from the solution root in Visual Studio Developer Command Prompt environment (MSBuild 18.13.1-1.26561.2+ed0dd0e9b):
  - `call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 && cd /d A:\Dev\Projects\MyOSProj && msbuild.exe MyOSProj.slnx -t:Build -p:Configuration=Debug -p:Platform=x64 -m -v:minimal` — **PASS**; produced x64 Debug Kernel, Bootloader and QemuRunner outputs.
  - `call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 && cd /d A:\Dev\Projects\MyOSProj && msbuild.exe MyOSProj.slnx -t:Build -p:Configuration=Release -p:Platform=x64 -m -v:minimal` — **PASS**; warnings D9025, C4005, C4715, LNK4210, and QemuRunner CS8602/CS8604.
  - `call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=arm64 -host_arch=amd64 && cd /d A:\Dev\Projects\MyOSProj && msbuild.exe MyOSProj.slnx -t:Build -p:Configuration=Debug -p:Platform=ARM64 -m -v:minimal` — **PASS**; QemuRunner CS8602/CS8604 warnings.
  - `call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=arm64 -host_arch=amd64 && cd /d A:\Dev\Projects\MyOSProj && msbuild.exe MyOSProj.slnx -t:Build -p:Configuration=Release -p:Platform=ARM64 -m -v:minimal` — **PASS**; warnings D9025, C4005, C4715, LNK4210, and QemuRunner CS8602/CS8604.
- Targeted Visual Studio builds: `run_build(projectPath="A:\Dev\Projects\MyOSProj\Bootloader\Bootloader.vcxproj")` and `run_build(projectPath="A:\Dev\Projects\MyOSProj\Kernel\Kernel.vcxproj")` passed in the active **ARM64 Debug** configuration. `run_build(projectPath="A:\Dev\Projects\MyOSProj\QemuManager\QemuRunner.csproj")` passed; the build tool did not report the active managed configuration.
- Test Explorer: `run_tests(filterTypes=["Project"], filterValues=["ExtFilesystemTests"])` — **0 tests run; no registered tests found**. The kernel handoff KTest compiles; its ARM64 PASS result is now visible in the user-provided runtime screenshot below.
- Test discovery: `get_tests(filterTypes=["Project"], filterValues=["QemuRunner"], maxResults=30)` — **no tests found** for QemuRunner.
- The earlier Developer PowerShell attempt under `C:\Program Files\Microsoft Visual Studio\18\Community` was blocked because this installation is under `A:\Programs\Microsoft Visual Studio\18\Insiders`. The four native solution builds above now pass using the actual installation. No `dotnet msbuild` fallback was used.
- User-provided QemuRunner screenshots (2026-12-08) show normal kernel runtime on both ARM64 and x64. The ARM64 display explicitly reports `[KTEST] boot handoff validation: PASS`, shows ARM64 virtual-memory initialization and the VMM parity checks passing, and continues through PCIe discovery. The x64 screenshot shows the QEMU kernel display and visible diagnostic `PASS` output. This supersedes the earlier observation that no QemuRunner process or OVMF image was available in the command environment. The screenshots do not include an exact launch/build transcript or separate serial logs; the x64 handoff-test line is not legible enough to claim that specific assertion passed there.
- The ARM64 handoff KTest exercises accepted overlapping reservations and unsorted non-overlapping memory regions, and rejects overlapping memory descriptors and reservation arithmetic overflow. The displayed PASS, together with the startup validation-before-allocator ordering, satisfies the malformed-handoff acceptance check for the observed ARM64 Debug runtime.
- The existing x64 regression suite was rerun on the current x64 Debug output: `& '.\Tests\run-kernel-regression.ps1' -QemuPath 'C:\Program Files\qemu\qemu-system-x86_64.exe' -ImageDirectory '.\bin\x64\Debug' -OvmfDirectory '.\Tools\x64\Debug\QemuRunner\OVMF_BIN\Latest\x64\debug' -TimeoutSeconds 90` — **PASS**. QEMU `max`: 86 PASS, 1 unsupported-feature SKIP, 0 FAIL. `qemu64`: 83 PASS, 4 unsupported-feature SKIPs, 0 FAIL. Logs and command records: `%LOCALAPPDATA%\MyOSProj\KernelRegression\20261208-174748-730-max-60bd000f` and `%LOCALAPPDATA%\MyOSProj\KernelRegression\20261208-174801-344-qemu64-bea81431`.
- Initial Visual Studio `Qemu` profile no-LIBS attempt was **NOT ACCEPTANCE EVIDENCE**: `qemu_20261208-174744.log` shows QEMU refused the extra staged backup directory `bin\x64\Debug\LIBS.__B04_preserved` because its vvfat label exceeded 11 characters. The resolved command is in `Tools\x64\Debug\QemuRunner\qemu_command_20261208_174744.txt`. A second attempt used QemuRunner arguments `x64 Debug C:\Users\spros\AppData\Local\Temp\MyOSProj-B04-NoLibs-x64` with only EFI/SYS volumes and did start QEMU, but x64 Debug `HaltOnStart=true` added `-S`; no guest diagnostics were observed. The corrected Visual Studio Qemu profile run used the same staged SYS+EFI-only directory and a temporary generated-settings override `HaltOnStart=false`; `qemu_20261208-175602.log` reports `Optional LIBS volume not present; continuing with SYS-only boot`, then `[KTEST] boot handoff validation: PASS` and `[KTEST] x64 kernel diagnostic suite: PASS`. Resolved command: `Tools\x64\Debug\QemuRunner\qemu_command_20261208_175602.txt`. QemuRunner exited `-1073741510` after the completed diagnostic suite; the acceptance condition was observed before exit. The temporary launch-argument and HaltOnStart overrides have been restored, and generated artifacts are preserved outside the image directory.
- User-provided screenshots demonstrate ordinary x64/ARM64 boots; the no-LIBS scenario is separately verified by the Visual Studio Qemu profile log above. Missing-font and injected map-key retry now pass; the no-framebuffer run lacks observable post-handoff evidence. All four x64/ARM64 Debug/Release solution builds pass.

### Asset staging and targeted B04 validation (2026-12-08)

- Rebuilt the full solution in all four configurations after moving assets and changing font lookup. Each command passed; MSBuild version was 18.13.1-1.26561.2+ed0dd0e9b:
  - `call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 && cd /d A:\Dev\Projects\MyOSProj && msbuild.exe MyOSProj.slnx -t:Build -p:Configuration=Debug -p:Platform=x64 -m -v:minimal` — **PASS**, rerun normally after removing the temporary retry hook.
  - `call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 && cd /d A:\Dev\Projects\MyOSProj && msbuild.exe MyOSProj.slnx -t:Build -p:Configuration=Debug -p:Platform=ARM64 -m -v:minimal` — **PASS**.
  - `call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 && cd /d A:\Dev\Projects\MyOSProj && msbuild.exe MyOSProj.slnx -t:Build -p:Configuration=Release -p:Platform=x64 -m -v:minimal` — **PASS**.
  - `call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 && cd /d A:\Dev\Projects\MyOSProj && msbuild.exe MyOSProj.slnx -t:Build -p:Configuration=Release -p:Platform=ARM64 -m -v:minimal` — **PASS**.
- `Kernel.vcxproj` no longer copies fonts into SYS. Each build runs `scripts\stage-assets.ps1`, which merges `Assets\Common` with the selected `Assets\<Platform>\<Configuration>` into `bin\<Platform>\<Configuration>\LIBS`; platform/configuration files override same-path common files. All four LIBS outputs contain the expected PSF, and an isolated script smoke test passed common merge, platform-only copy and override precedence. Existing generated SYS folders may retain stale files until separately cleaned.
- Missing-font QemuRunner command: `& 'A:\Dev\Projects\MyOSProj\Tools\x64\Debug\QemuRunner\QemuRunner.exe' x64 debug 'C:\Users\spros\AppData\Local\Temp\MyOSProj-B04-MissingFont-Current-20261208-190926'` — **PASS** with LIBS present but no Fonts directory. The log shows `File not found: \Fonts\ZapV24\ZapVGA09.psf : NOT_FOUND`, the optional-font warning, `[KTEST] boot handoff validation: PASS`, and `[KTEST] x64 kernel diagnostic suite: PASS`.
- Stale-key retry test build: `call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 && set "CL=/DB04_TEST_FORCE_EBS_RETRY" && cd /d A:\Dev\Projects\MyOSProj && msbuild.exe Bootloader\Bootloader.vcxproj -t:Build -p:Configuration=Debug -p:Platform=x64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -v:minimal` — **PASS**. The temporary test-only define supplied a stale map key on the first `ExitBootServices`; QemuRunner then reached the handoff KTest and full x64 diagnostic suite PASS. The test branch was removed, followed by a normal x64 Debug solution build PASS. After the failed call the loop refreshes the map; no pool allocation occurs between that successful `GetMemoryMap` and the retry `ExitBootServices`. If the refreshed map exceeds existing capacity, the code returns rather than growing buffers.
- No-framebuffer QemuRunner command: `& 'A:\Dev\Projects\MyOSProj\Tools\x64\Debug\QemuRunner\QemuRunner.exe' ARM64 debug 'C:\Users\spros\AppData\Local\Temp\MyOSProj-B04-NoFramebuffer-ARM64-20261208-191303'` — **PARTIAL**. The temporary ARM64 Debug configuration omitted `ramfb`; output reports `No usable GOP framebuffer; continuing without graphics: NOT_FOUND` and reaches `Exiting UEFI boot services`. There is no post-handoff serial or display evidence, so end-to-end kernel liveness remains unverified.
- Follow-up no-framebuffer GDB run used `& 'A:\Dev\Projects\MyOSProj\Tools\x64\Debug\QemuRunner\QemuRunner.exe' ARM64 debug 'C:\Users\spros\AppData\Local\Temp\MyOSProj-B04-NoFramebuffer-Gdb-20261208-193044'`, with ARM64 Debug `Devices=[]` and GDB enabled. `qSupported:multiprocess+;xmlRegisters=aarch64` succeeded; the target XML identified AArch64 `pc` as register 32. The stop query returned `T05core:01;`; `p20` returned `f0a74a4500000000` (little-endian PC `0x454AA7F0`). A `HaltOnStart=true` (`-S`) retry returned `OK` for both software breakpoint `Z0,45408eb0,4` and hardware breakpoint `Z1,45408eb0,4`, but neither triggered. Ctrl-C returned `T02thread:p01.01;`, `p20=f0a74a4500000000`, and `p21=c5030060` (EL1). Guest memory at the PC begins `00000014` (AArch64 `b .`). The kernel PE has `SizeOfImage=0x97000`, base `0x45406000`, and end `0x4549D000`, placing this PC outside the kernel image. This is **PARTIAL**, not kernel-success evidence: the guest produces no post-handoff serial/display diagnostics, and neither breakpoint established kernel execution. Runner settings were restored and hash-verified from the pre-test backup.
- QemuRunner logs and resolved command captures are preserved at `%LOCALAPPDATA%\MyOSProj\B04\20261208-asset-font-mapretry`: `qemu_20261208-190958.log` (missing font), `qemu_20261208-191317.log` (no framebuffer), `qemu_20261208-191820.log` (stale-key retry), and `qemu_20261208-192316.log` (repeat no-framebuffer observation), with matching `qemu_command_*.txt` captures. The QemuRunner settings and Visual Studio launch arguments were restored; task-created staging images were removed.

### Remaining acceptance work

- Capture observable successful kernel execution for the ARM64 no-framebuffer case; current GDB evidence returns an EL1 PC outside the kernel PE image and is inconclusive.
- The missing-font and injected stale-key retry checks now pass as recorded above.
- Native solution build matrix x64/ARM64 Debug/Release is complete; retain the exact commands/results above.
- B04 source changes: `Assets\Common\Fonts`, `scripts\stage-assets.ps1`, `Kernel\Kernel.vcxproj`, `Bootloader/BootServicesHandoff.h`, `Bootloader/Entry.cpp`, `Kernel/Kernel.cpp`, `LibBoot/BootInformation.h`, `LibBoot/FileSystem/ESP/ESP_FS_Context.cpp`, `LibBoot/FileSystem/ESP/ESP_FS_Context.h`, `LibCommon/BootProtocol/BootInformation.h`, `LibKernel/Graphics/Font/FontManager.cpp`, `LibKernel/System/Memory/PageAllocator.cpp`, `LibKernel/System/Memory/VirtualMemoryManagerARM64.cpp`, `QemuManager/QEMU.cs`, and `UEFI/Protocols/IO/DevicePathProtocol.h`.
- No public ABI layout change. Added the internal `ESP_FS_Context::GetDeviceHandle` accessor and an `ExitBootServices` state output used to prevent unsafe post-failure firmware calls.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#B04
