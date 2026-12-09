# B05 — Freestanding CRT and dependency audit

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** B01

**Wave:** 2 | **Status:** IMPLEMENTED_UNVALIDATED — x64 and ARM64 diagnostic suites pass; exact x64 CPU model and post-fix qemu64/max evidence pending

**Architecture scope:** `shared`; acceptance requires x64 and ARM64. The architecture-specific evidence and outstanding x64 regression gap are tracked separately in `task-manifest.json`.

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

- [ ] Existing applicable regression tests pass; the prior qemu64 and x64 `max` runs stopped in the capacity scheduler before this handoff change. Re-run both after the fix (details below).
- [x] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

### Verification report (2026-12-09)

- **Task/status:** B05 — IMPLEMENTED_UNVALIDATED. CRT/runtime checks, the x64/ARM64 Kernel build matrix and fresh linker-map comparison remain passing evidence. A user-provided post-fix x64 QemuRunner transcript passes the complete x64 diagnostic suite, including capacity and async-preemption checks; its CPU model is not identified. ARM64 runtime evidence is now recorded; qemu64 and `max` x64 runs and CPU-model identification remain outstanding.
- **Base/final source commit:** `127dcf8b4889d4a7834634ad15c2e22dd7fee87c` (unchanged; all work remains uncommitted). The checkout already contained unrelated B04 and user changes; they were preserved.
- **B05 source changes:** `Kernel/Kernel.cpp`, `Kernel/TypeDefs.h`, `Kernel/Kernel.vcxproj`, and new `Kernel/Kernel.Common.props`. The CRT probe is now placed in `.CRT$XIB`, between the CRT C-initializer boundary anchors; kernel startup checks and stops on a failed `CRT_Initialize()`; duplicate placeholder `DllImport`/`DllExport`/`API_DLL` definitions were removed. The new property sheet consolidates compiler settings shared by all four supported Kernel configurations and enables linker-map output.
- **Audit:** CRT public entry points and callbacks use `CDECL`; the CRT owns a per-image lifecycle state and rejects reinitialization from invalid states. Existing x64 and ARM64 stack probes are present and compile. Kernel references LibKernel and LibCPP; Bootloader references LibBoot, UEFI and LibCPP; LibBoot references UEFI. No Kernel-to-LibBoot or Bootloader-to-LibKernel dependency was found.
- **Build and size evidence:** Native VS 2026 MSBuild `Kernel.vcxproj` Debug and Release builds passed for x64 and ARM64 after consolidation. Fresh linker-map sizes before -> after were x64 Debug 440237 -> 440237 bytes, ARM64 Debug 226219 -> 226219 bytes, x64 Release 149711 -> 149711 bytes, and ARM64 Release 111545 -> 111545 bytes (0-byte delta for each). Final kernel image sizes remain x64 Debug 496640, ARM64 Debug 442880, x64 Release 305152 and ARM64 Release 113152 bytes. Existing D9025 (`/sdl` overridden by `/GS-`) and LNK4210 custom-CRT-section warnings remain; no unresolved CRT or C4005 macro-redefinition diagnostics were emitted.
- **x64 runtime:** The earlier `max` regression passed (89 PASS, 1 unsupported-feature SKIP, 0 FAIL), but it is historical evidence. The pre-fix qemu64 regression timed out after 180 seconds with 28 PASS, 8 SKIP (1 unsupported), 0 reported KTest failures and no suite marker; its final serial line was `[KTEST detail] capacity scheduler starting`. Run record: `%LOCALAPPDATA%\MyOSProj\KernelRegression\20261209-193049-605-qemu64-f11f924a\result.json`. The user-provided pre-fix x64 `max` QemuRunner transcript stopped at the same marker. A prior QEMU monitor capture observed null saved-frame and extended-state pointers in the asynchronous-resume path. The current change removes that pointer-based trampoline: timer preemption saves the interrupt-dispatch continuation into the owning thread's context, which resumes through the original interrupt stub; the separate resume stack is no longer allocated. The user-provided post-fix x64 transcript reports the capacity test, timer-preemption GPR/RFLAGS/stack checks, x87/SSE switching, AVX switching, deferred-preemption check and full x64 diagnostic suite all PASS. The CPU model and exact runner configuration were not included; record qemu64 and `max` separately before treating the x64 regression requirement as complete.
- **ARM64 runtime:** The latest user-provided ARM64 Debug QemuRunner transcript reports ACPI GICD/GICR discovery, exception-frame capture/resume PASS, virtual timer IRQ delivery PASS, CPU-bound timer preemption PASS, cooperative and timer-preemptive context/thread coverage PASS, and the full ARM64 diagnostic suite PASS. PCIe exposed no AHCI functions, and ATA PIO is unsupported on this architecture.
- **x86 limitation:** `Kernel.vcxproj` and `LibKernel.vcxproj` define x64 and ARM64 configurations only; no x86 kernel runtime/build was claimed. The tests exercise 32-bit arithmetic boundaries when compiled and run on both supported kernel architectures.
- **Remaining verification:** The latest user-provided x64 QemuRunner transcript passes the capacity, timer-preemption, x87/SSE, AVX and deferred-preemption checks and the full diagnostic suite, but omits the CPU model. Record the runner configuration and confirm post-fix `qemu64` and `max` runs on the current x64 image; retain B05 as IMPLEMENTED_UNVALIDATED until that evidence is recorded.
- A later headless x64 regression attempt on `bin\x64\Debug` passed the full suite markers on both profiles (`max`: 34 PASS/9 SKIP, 1 unsupported; `qemu64`: 33 PASS/10 SKIP, 2 unsupported; 0 FAIL), including capacity, timer-preemption, x87/SSE and AVX checks where available. It is not accepted as current-source evidence: the image timestamp is older than the current `Kernel.cpp` source, and the active Visual Studio build refreshed ARM64 Debug instead. Rebuild x64 Debug and rerun before closing B05.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#B05
