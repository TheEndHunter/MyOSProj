# B05 — Freestanding CRT and dependency audit

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** B01

**Wave:** 2 | **Status:** VERIFIED — fresh current-source x64 `max`/`qemu64` and ARM64 Debug diagnostics passed

**Architecture scope:** `shared`; acceptance requires x64 and ARM64. Per-architecture evidence and any remaining gaps are tracked separately in `task-manifest.json`.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: LibCPP, LibCommon, LibBoot, LibKernel, project files. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Audit compiler helper declarations, calling conventions, CRT initializer boundaries and stack probes
2. test x86 arithmetic edge cases, memory routines and initializer order
3. verify bootloader does not pull kernel or hosted symbols and kernel does not pull LibBoot
4. measure linker map size before/after targeted property-sheet consolidation


## Acceptance tests and evidence

- [x] No new unresolved CRT or duplicate macro warnings.
- [x] Initialized static objects run exactly once in the x64 and ARM64 Debug runtime checks.
- [x] Fresh linker-map size comparison before/after property-sheet consolidation.
- [x] x64/ARM64 Kernel Debug and Release compile matrix recorded.

- [x] Existing applicable regression tests pass; current-source x64 `max` and `qemu64` captures both completed with no KTest failures, and ARM64 Debug completed its applicable suite through QemuRunner.
- [x] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

### Historical verification report (2026-12-09)

- **Task/status:** At that checkpoint, B05 remained IMPLEMENTED_UNVALIDATED pending current-source x64 `max` and `qemu64` captures. Those gaps were closed by the 2026-12-10 verification below.
- **Base/final source commit:** `127dcf8b4889d4a7834634ad15c2e22dd7fee87c` (unchanged; all work remains uncommitted). The checkout already contained unrelated B04 and user changes; they were preserved.
- **B05 source changes:** `Kernel/Kernel.cpp`, `Kernel/TypeDefs.h`, `Kernel/Kernel.vcxproj`, and new `Kernel/Kernel.Common.props`. The CRT probe is now placed in `.CRT$XIB`, between the CRT C-initializer boundary anchors; kernel startup checks and stops on a failed `CRT_Initialize()`; duplicate placeholder `DllImport`/`DllExport`/`API_DLL` definitions were removed. The new property sheet consolidates compiler settings shared by all four supported Kernel configurations and enables linker-map output.
- **Audit:** CRT public entry points and callbacks use `CDECL`; the CRT owns a per-image lifecycle state and rejects reinitialization from invalid states. Existing x64 and ARM64 stack probes are present and compile. Kernel references LibKernel and LibCPP; Bootloader references LibBoot, UEFI and LibCPP; LibBoot references UEFI. No Kernel-to-LibBoot or Bootloader-to-LibKernel dependency was found.
- **Build and size evidence:** Native VS 2026 MSBuild `Kernel.vcxproj` Debug and Release builds passed for x64 and ARM64 after consolidation. Fresh linker-map sizes before -> after were x64 Debug 440237 -> 440237 bytes, ARM64 Debug 226219 -> 226219 bytes, x64 Release 149711 -> 149711 bytes, and ARM64 Release 111545 -> 111545 bytes (0-byte delta for each). Final kernel image sizes remain x64 Debug 496640, ARM64 Debug 442880, x64 Release 305152 and ARM64 Release 113152 bytes. Existing D9025 (`/sdl` overridden by `/GS-`) and LNK4210 custom-CRT-section warnings remain; no unresolved CRT or C4005 macro-redefinition diagnostics were emitted.
- **x64 runtime:** The earlier `max` regression passed (89 PASS, 1 unsupported-feature SKIP, 0 FAIL), but it is historical evidence. The pre-fix qemu64 regression timed out after 180 seconds with 28 PASS, 8 SKIP (1 unsupported), 0 reported KTest failures and no suite marker; its final serial line was `[KTEST detail] capacity scheduler starting`. Run record: `%LOCALAPPDATA%\MyOSProj\KernelRegression\20261209-193049-605-qemu64-f11f924a\result.json`. The user-provided pre-fix x64 `max` QemuRunner transcript stopped at the same marker. A prior QEMU monitor capture observed null saved-frame and extended-state pointers in the asynchronous-resume path. The current change removes that pointer-based trampoline: timer preemption saves the interrupt-dispatch continuation into the owning thread's context, which resumes through the original interrupt stub; the separate resume stack is no longer allocated. The user-provided post-fix x64 transcript reports the capacity test, timer-preemption GPR/RFLAGS/stack checks, x87/SSE switching, AVX switching, deferred-preemption check and full x64 diagnostic suite all PASS. The CPU model and exact runner configuration were not included; record qemu64 and `max` separately before treating the x64 regression requirement as complete.
- **ARM64 runtime:** The latest user-provided ARM64 Debug QemuRunner transcript reports ACPI GICD/GICR discovery, exception-frame capture/resume PASS, virtual timer IRQ delivery PASS, CPU-bound timer preemption PASS, cooperative and timer-preemptive context/thread coverage PASS, and the full ARM64 diagnostic suite PASS. PCIe exposed no AHCI functions, and ATA PIO is unsupported on this architecture.
- **x86 limitation:** `Kernel.vcxproj` and `LibKernel.vcxproj` define x64 and ARM64 configurations only; no x86 kernel runtime/build was claimed. The tests exercise 32-bit arithmetic boundaries when compiled and run on both supported kernel architectures.
- **Remaining verification at the 2026-12-09 checkpoint (closed 2026-12-10):** The model-specific x64 captures described above were outstanding at the time. The later headless captures with stale images also remain historical and are superseded by the current-source runs below.

## Current-source verification (2026-12-10)

- **Tested source revision:** `8506c1d4b5a7aeeb0d452d2c93bbfe29c45320c4`; B01 prerequisite remains VERIFIED. No production source changes were made during this verification.
- **Builds:** Native Visual Studio 2026 MSBuild 18.14.0, Developer Command Prompt environment. Fresh x64 Debug and ARM64 Debug builds both PASS; x64 emitted existing D9025 and LNK4210 warnings, with no build errors. The x64/ARM64 Debug and Release matrix remains recorded above.

  ```powershell
  & $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 >nul && cd /d A:\Dev\Projects\MyOSProj && msbuild.exe Kernel\Kernel.vcxproj -t:Build -p:Configuration=Debug -p:Platform=x64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -v:minimal'
  & $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 >nul && cd /d A:\Dev\Projects\MyOSProj && msbuild.exe Kernel\Kernel.vcxproj -t:Build -p:Configuration=Debug -p:Platform=ARM64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -v:minimal'
  ```

- **x64 runtime:** `Tests\run-kernel-regression.ps1` completed both profiles on the freshly built x64 Debug image, QEMU 11.1.0, q35/TCG, OVMF, 4096 MiB, 180-second timeout. `max`: PASS, 90 KTests PASS, 1 unsupported-feature SKIP, 0 FAIL. `qemu64`: PASS, 87 PASS, 4 unsupported-feature SKIPs, 0 FAIL. Both recorded `SuiteComplete`; captures and serial logs are under `%LOCALAPPDATA%\MyOSProj\KernelRegression\20261210-084448-935-max-ea9e53e7` and `%LOCALAPPDATA%\MyOSProj\KernelRegression\20261210-084504-163-qemu64-4a298532`.

  ```powershell
  & '.\Tests\run-kernel-regression.ps1' -QemuPath 'C:\Program Files\qemu\qemu-system-x86_64.exe' -ImageDirectory '.\bin\x64\Debug' -OvmfDirectory '.\Tools\x64\Debug\QemuRunner\OVMF_BIN\Latest\x64\Debug' -TimeoutSeconds 180
  ```

- **ARM64 runtime:** The freshly built ARM64 Debug image completed 25 KTest PASS, 0 SKIP, 0 FAIL, including CRT initializer order/exactly-once, arithmetic boundaries, freestanding memory routines, guarded-stack, context/thread, timer-preemption, exception-frame and virtual-timer diagnostics. It was launched with the existing QemuRunner Debug configuration (`virt,gic-version=3`, `cortex-a710`, TCG, 4096 MiB, `ramfb`). Capture: `%LOCALAPPDATA%\MyOSProj\B05\arm64-debug-20261210-084646.stdout.log`. For standalone execution, generated runner settings temporarily disabled `HaltOnStart` and runner log rotation; both defaults were restored, and existing QemuRunner logs were preserved. Runtime reported 0 AHCI functions; ATA PIO is unsupported on ARM64 and is not part of B05 acceptance.
- **Result:** B05 is VERIFIED for its shared x64/ARM64 acceptance scope. No B05 parity gaps remain. x86 is not a configured kernel target; its 32-bit arithmetic boundary cases ran on both supported architectures. No follow-up task is needed for B05.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#B05
