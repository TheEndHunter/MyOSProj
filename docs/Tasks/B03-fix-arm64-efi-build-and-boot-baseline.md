# B03 — Fix ARM64 EFI build and boot baseline

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** B01

**Wave:** 2 | **Status:** BLOCKED — validate 40-bit ARM64 VMM and subsequent kernel boot

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: Bootloader project, LibBoot, OVMF_BIN integration, and QemuRunner's Visual Studio `Qemu` launch profile and settings. The intended runtime path is Visual Studio launching QemuRunner with the selected target architecture/configuration and `bin\<arch>\<config>` output directory; do not substitute ImageBuilder or a separately assembled QEMU command for that workflow. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Reproduce LNK1246/LNK1295 EFI_APPLICATION/dynamic-base conflict
2. Isolate ARM64-only linker options and test a supported PE/COFF EFI toolchain if MSVC cannot emit the image
3. Inspect machine, subsystem, relocations and entry before boot
4. Build and launch ARM64 Debug through Visual Studio's `Qemu` profile, then record the actual firmware/virt machine and serial capture


## Acceptance tests and evidence

- [x] ARM64 Debug was launched through the Visual Studio/QemuRunner workflow and reached the kernel. The kernel reports virtual-memory initialization failure (status 2), retains firmware page tables, and continues displaying console/PCI diagnostics; this is a boot-to-kernel pass, not a fully successful runtime.
- [x] No x64 EFI project or source configuration was changed. The x64 EFI build/boot was not rerun.
- [x] ARM64 Release kernel and EFI bootloader build successfully with the Native-link/post-build patch. The resulting EFI image is AA64, subsystem EFI_APPLICATION, has a nonzero entry point, DynamicBase enabled, and a valid checksum field.

- [ ] Existing applicable x64 regression tests were not rerun; the recent B02 result remains the available evidence.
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

	All three builds PASS. ARM64 produced `bin\ARM64\Debug\SYS\Kernel.bin` and `bin\ARM64\Release\SYS\Kernel.bin`; x64 produced `bin\x64\Debug\SYS\Kernel.bin`. The ARM64 Release command was freshly rerun after adding the paging diagnostics. ARM64 emitted existing D9025/C4005/LNK4210 warnings; x64 emitted those warning classes as well. These are compile/link checks, not runtime verification. The updated ARM64 Debug image still needs to be launched through Visual Studio's `Qemu` profile to verify that the mode support clears status 2 and expose the next boot milestone or failure.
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
- No x64 EFI or kernel behavior was changed; x64 Debug was rebuilt to verify shared status-enum compatibility. No x64 regression run was repeated. Remaining blocker: verify the new ARM64 40-bit paging support in QemuRunner and continue resolving any subsequent boot differences.
- The status-2 paging-mode check is addressed, but the next QemuRunner run reported status 9 (`NoUserAddressRange`): at 40-bit VA the firmware occupied the candidate root entries. The ARM64 backend now falls back to an unused 1-GiB Level-1 entry with a private per-address-space table, and reserves a separate shared 1-GiB kernel-range arena. Kernel translation, mapping/unmapping, guarded range allocation/reclamation and ARM64 `KernelStack` allocation/release are implemented. ARM64 Debug boot diagnostics now exercise same-VA user mapping isolation, shared kernel mapping visibility, translation, guard pages, and stack release; these diagnostics have not yet been run in QemuRunner.
- Native MSBuild verification from Visual Studio Developer PowerShell at the solution root:

  ```powershell
  msbuild.exe '.\MyOSProj.slnx' -t:Kernel -p:Configuration=Debug -p:Platform=ARM64 -v:minimal
  msbuild.exe '.\MyOSProj.slnx' -t:Kernel -p:Configuration=Release -p:Platform=ARM64 -v:minimal
  msbuild.exe '.\MyOSProj.slnx' -t:Kernel -p:Configuration=Debug -p:Platform=x64 -v:minimal
  msbuild.exe '.\MyOSProj.slnx' -t:Kernel -p:Configuration=Release -p:Platform=x64 -v:minimal
  ```

  All four builds PASS and produce the matching `bin\<Platform>\<Configuration>\SYS\Kernel.bin`. Existing D9025, C4005 and LNK4210 warnings remain; no new VMM compiler warning was reported. Runtime parity is unverified until the updated ARM64 Debug image is launched via Visual Studio's `Qemu` profile and all three `[KTEST]` checks pass. B03 remains blocked on that runtime evidence.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#B03
