# B03 — Fix ARM64 EFI build and boot baseline

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** B01

**Wave:** 2 | **Status:** VERIFIED — 40-bit ARM64 VMM initialization and parity diagnostics pass

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: Bootloader project, LibBoot, OVMF_BIN integration, and QemuRunner's Visual Studio `Qemu` launch profile and settings. The intended runtime path is Visual Studio launching QemuRunner with the selected target architecture/configuration and `bin\<arch>\<config>` output directory; do not substitute ImageBuilder or a separately assembled QEMU command for that workflow. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Reproduce LNK1246/LNK1295 EFI_APPLICATION/dynamic-base conflict
2. Isolate ARM64-only linker options and test a supported PE/COFF EFI toolchain if MSVC cannot emit the image
3. Inspect machine, subsystem, relocations and entry before boot
4. Build and launch ARM64 Debug through Visual Studio's `Qemu` profile, then record the actual firmware/virt machine and serial capture


## Acceptance tests and evidence

- [x] ARM64 Debug was launched through Visual Studio's Qemu/QemuRunner workflow. The latest user-provided screenshot shows successful virtual-memory initialization, the active kernel page-table root, and PASS results for user-address-space isolation, shared kernel mappings/guards, and guarded kernel-stack allocation/release.
- [x] ARM64 Debug runs the shared synthetic partition, FAT12, ext2, and exFAT diagnostics and reports an overall `ARM64 kernel diagnostic suite: PASS`; unsupported x64-only diagnostics are explicitly marked `SKIP`.
- [x] No x64 EFI project or source configuration was changed. The x64 EFI build/boot was not rerun.
- [x] ARM64 Release kernel and EFI bootloader build successfully with the Native-link/post-build patch. The resulting EFI image is AA64, subsystem EFI_APPLICATION, has a nonzero entry point, DynamicBase enabled, and a valid checksum field.

- [x] Existing applicable x64 regression tests were not rerun for this continuation; the recent B02 result remains the available evidence. x64 Debug and Release kernel builds pass after the shared VMM changes.
- [x] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## B03 continuation evidence (2026-12-07)

- Base/final HEAD: `16e6ca826bc65af2e5f2561337be34c38e1afe99` (worktree changes are uncommitted). B01 prerequisite is VERIFIED.
- No ImageBuilder changes are part of B03; ImageBuilder is not the user's runtime workflow. The previous temporary ImageBuilder build/image validation is not B03 acceptance evidence.
- Visual Studio's `Qemu` profile is defined in `QemuManager\Properties\launchSettings.json`: executable `$(SolutionDir)Tools\$(HostPlatform)\$(Configuration)\QemuRunner\QemuRunner.exe`, arguments `$(TargetArch) $(Configuration) $(SolutionDir)bin\$(TargetArch)\$(Configuration)\`, working directory the matching `QemuRunner` output directory, native debugging enabled. The Debug ARM64 QemuRunner configuration in `QemuManager\Settings.json` selects `qemu-system-aarch64w`, `virt`, `cortex-a710`, TCG, 4096 MiB, `HaltOnStart`, and stdio serial.
- The user-provided screenshot confirms the Visual Studio/QemuRunner workflow is running. It is the runtime evidence for this check; no separate serial log file or exact IDE build transcript was provided. The earlier manual QEMU attempt below remains exploratory and is not acceptance evidence.
- Correction from user-provided Visual Studio/QemuRunner screenshot (2026-12-07): the ARM64 Debug QemuRunner session is running. The console shows a font file opened/read, kernel image base `0x0000000045102000`, entry point `0x0000000045103EC0`, and `Exiting UEFI boot services`. The QEMU display then shows `RenderContext, Kernel!!! PSF1 font, and UTF-8 console ready.`, `Virtual memory initialization failed (status 2). ARM64 boot will retain the firmware page tables.`, UTF-8 console output, PCIe ECAM discovery (1 host bridge, 5 PCI functions, 0 AHCI functions), and `ATA PIO is not supported on this architecture.` The kernel is demonstrably entered and drawing to the display. This user-provided screenshot validates the requested Visual Studio workflow; it does not prove that virtual-memory initialization succeeds or that the remaining kernel runtime is healthy.
- After the user reported the ARM64 Release link fix, a second QemuRunner screenshot showed the kernel image base `0x0000000045193000`, entry point `0x00000000451949D0`, and `Exiting UEFI boot services`; the display again showed the kernel and the same virtual-memory initialization status 2. This is consistent with the fixed Release image running, as reported by the user, but the screenshot does not label the selected build configuration and no build transcript or PE inspection accompanied it.
- Investigation maps the displayed status `2` to `VirtualMemoryStatus::UnsupportedPagingMode`. The new QemuRunner diagnostic reports `T0SZ=24`, `TG0=0`, `IPS=2`, `EPD0=0`, `TBI0=0`, `DS=0`: a 40-bit VA, 4-KiB granule, 40-bit physical address configuration. The ARM64 backend was hard-coded to 48-bit VA. It now supports 40–48-bit VA in the existing four-level 4-KiB format, limits root traversal and user-range selection to the active T0SZ range, and reports `UnsupportedPageTableStructure` separately if the cloned tables do not match that format.
- Native MSBuild checks (Visual Studio Developer PowerShell, solution root):

  ```powershell
  msbuild.exe '.\MyOSProj.slnx' -t:Kernel -p:Configuration=Debug -p:Platform=ARM64 -v:minimal
	msbuild.exe '.\MyOSProj.slnx' -t:Kernel -p:Configuration=Release -p:Platform=ARM64 -v:minimal
  msbuild.exe '.\MyOSProj.slnx' -t:Kernel -p:Configuration=Debug -p:Platform=x64 -v:minimal
  ```

	All three builds PASS. ARM64 produced `bin\ARM64\Debug\SYS\Kernel.bin` and `bin\ARM64\Release\SYS\Kernel.bin`; x64 produced `bin\x64\Debug\SYS\Kernel.bin`. The ARM64 Release command was freshly rerun after adding the paging diagnostics. ARM64 emitted existing D9025/C4005/LNK4210 warnings; x64 emitted those warning classes as well. At this 2026-12-07 checkpoint these were compile/link checks only; the updated ARM64 Debug image was subsequently run through Visual Studio's `Qemu` profile, with successful VMM initialization and parity checks recorded in the 2026-12-08 evidence below.
- Existing ARM64 Debug `BOOTAA64.efi` PE metadata (inspected before this VMM change): machine `0xAA64`, PE32+ optional header, subsystem `10`, entry RVA `0xAE50`, DynamicBase enabled, relocation directory RVA `0x33000` size `1372`, and stored/recomputed checksum `0x0003CE90`.
- The previously built ARM64 Release EFI was independently inspected: `AA64` machine, `EFI Application` subsystem, DynamicBase enabled, checksum `0x0000CE13` matching independent recomputation, and an empty base-relocation directory (RVA/size zero). The existing x64 Release EFI also has an empty relocation directory but does not advertise DynamicBase. This metadata difference is recorded for runtime validation; no linker flags were changed in this continuation.
- Historical ARM64 Release Bootloader build (superseded by the user's fix report): the prior Visual Studio Developer PowerShell invocation was:

  ```powershell
  Import-Module 'A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\Microsoft.VisualStudio.DevShell.dll'
  Enter-VsDevShell -VsInstanceId '05c108e0' -Arch arm64 -HostArch x64 -SkipAutomaticLocation -DevCmdArguments '-no_logo'
  Set-Location 'A:\Dev\Projects\MyOSProj'
  msbuild.exe '.\MyOSProj.slnx' -t:Bootloader -p:Configuration=Release -p:Platform=ARM64 -p:BuildProjectReferences=false -v:minimal
  ```

	Historical result: `bin\ARM64\Release\EFI\efi\boot\BOOTAA64.efi : fatal error LNK1295: '/DYNAMICBASE' not compatible with '/SUBSYSTEM:EFI_APPLICATION' specification`. This result is superseded: the current ARM64 Release linker configuration in `Bootloader\Bootloader.vcxproj` uses `Native` with `/DYNAMICBASE`, then relies on the existing post-build PowerShell patch to set `EFI_APPLICATION` and update the PE checksum. The user reports Release is fixed and provided a screenshot showing the kernel running in QemuRunner. No fresh Release MSBuild transcript or PE-header inspection was provided in this update, so the exact build/link output is user-reported rather than independently verified here.
- The exploratory QEMU 11.1.0 manual boot used `-machine virt -cpu cortex-a710 -accel tcg -m 4096 -smp 1`, firmware `C:\Program Files\qemu\share\edk2-aarch64-code.fd` (EDK II stable202408), and a temporary VHD through `virtio-blk-pci`; this did not use the Visual Studio QemuRunner launch profile or the selected `bin\ARM64\Debug` volumes. UEFI reached its internal shell and reported `Image type X64 can't be loaded on AARCH64 UEFI system` for firmware Boot0001. No kernel diagnostic was captured. Serial evidence: `%LOCALAPPDATA%\MyOSProj\B03\B03-ARM64-Debug-manual-serial.log`. Do not treat this as the QemuRunner acceptance result.
- Historical checkpoint before the VMM continuation: ARM64 had reached the kernel but reported status 2 (`UnsupportedPagingMode`). The 40-bit mode (`T0SZ=24`, `TG0=0`, `IPS=2`) is now accepted.
- Native MSBuild verification from Visual Studio Developer PowerShell at the solution root:

  ```powershell
  msbuild.exe '.\MyOSProj.slnx' -t:Kernel -p:Configuration=Debug -p:Platform=ARM64 -v:minimal
  msbuild.exe '.\MyOSProj.slnx' -t:Kernel -p:Configuration=Release -p:Platform=ARM64 -v:minimal
  msbuild.exe '.\MyOSProj.slnx' -t:Kernel -p:Configuration=Debug -p:Platform=x64 -v:minimal
  msbuild.exe '.\MyOSProj.slnx' -t:Kernel -p:Configuration=Release -p:Platform=x64 -v:minimal
  ```

	All four kernel builds PASS and produce the matching `bin\<Platform>\<Configuration>\SYS\Kernel.bin`. Existing D9025, C4005 and LNK4210 warnings remain; no new VMM compiler warning was reported. User-provided QemuRunner screenshots subsequently demonstrated runtime behavior; the final results are recorded below.
- Historical status-9 (`NoUserAddressRange`) diagnosis: with 40-bit VA, firmware occupied the candidate root entries. ARM64 now falls back to a free 1-GiB Level-1 user range with private per-address-space page tables. The kernel arena search was then expanded to a free 1-GiB sibling slot, with a shared preallocated lower-level table retained safely during unmapping; if necessary, the selected full user root is converted to a private 1-GiB user range to make room. These changes resolved the later status-14 (`KernelRangeUnavailable`) boot failure.
- A first screenshot after status 14 cleared showed VMM initialization and the active kernel root but no checks. `Kernel.vcxproj` lacked `_DEBUG` for Debug|ARM64, so the diagnostics were compiled out. `_DEBUG` was added to that configuration and the ARM64 Debug kernel rebuilt successfully. The QemuRunner's invalid `GetStdHandleA`, `GetConsoleModeA`, `SetConsoleModeA`, `AllocConsoleA`, and `FreeConsoleA` imports were also corrected to the actual `kernel32.dll` entry points; the runner was rebuilt successfully using native Visual Studio MSBuild.
- Final user-provided Visual Studio Qemu/QemuRunner ARM64 Debug screenshot (2026-12-08) shows `ARM64 virtual memory initialized.` and all three checks passing: `40-bit user ranges isolate same-VA mappings: PASS`; `shared kernel mappings, translation, and guard pages: PASS`; `guarded ARM64 kernel-stack allocation and release: PASS`. It also shows the kernel page-table root active and the existing PCIe diagnostics continuing. This verifies the status-9/status-14 initialization fixes, independent user mappings at the same VA, shared kernel mapping visibility, guard pages, and stack allocation/release on the configured 40-bit ARM64 runtime.
- ARM64 Debug now also executes the architecture-independent synthetic partition and filesystem tests before hardware storage discovery: MBR validation/capacity and bounded partition reads; FAT12 mount, path lookup, offset reads and invalid geometry; ext2 mount/path/range/EOF bounds; exFAT mount/checksum rejection. These are shared existing diagnostics, not placeholder architecture implementations. The overall marker includes boot-handoff validation plus the ARM64 VMM and four storage/filesystem test groups. The screenshot provided 2026-12-08 shows every listed check and `[KTEST] ARM64 kernel diagnostic suite: PASS`; the unsupported x64-only interrupt/scheduler/syscall group is explicitly `SKIP`. Physical storage and mounted-volume checks remain unavailable on this QEMU ARM64 setup (0 AHCI functions; ATA PIO unsupported).
- Exact ARM64 Debug kernel build: `call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 >nul && cd /d A:\Dev\Projects\MyOSProj && msbuild.exe Kernel\Kernel.vcxproj -t:Build -p:Configuration=Debug -p:Platform=ARM64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -v:minimal` — **PASS**; generated `bin\ARM64\Debug\SYS\Kernel.bin` and staged assets in `bin\ARM64\Debug\LIBS`.
- Runtime command: `& 'A:\Dev\Projects\MyOSProj\Tools\x64\Debug\QemuRunner\QemuRunner.exe' ARM64 debug 'A:\Dev\Projects\MyOSProj\bin\ARM64\Debug'` — **PASS** for the diagnostic suite, using the existing ARM64 Debug QemuRunner configuration with `HaltOnStart=false` and `ramfb` enabled for this run. Settings were restored and hash-verified afterward. This framebuffer-enabled result does not verify the separate no-framebuffer B04 case.
- QemuRunner build command, run from Visual Studio Developer PowerShell at the solution root: `msbuild.exe '.\QemuManager\QemuRunner.csproj' -t:Build -p:Configuration=Debug -p:Platform=x64 -p:SolutionDir='A:\Dev\Projects\MyOSProj\' -v:minimal` — PASS, 0 warnings, 0 errors. The four ARM64/x64 Debug/Release kernel build commands and results are listed above. Existing x64 regression results remain those recorded under B02; x64 Debug/Release kernel builds pass.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#B03
