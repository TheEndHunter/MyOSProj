# M08 — Migrate BSP RSP0 and IST stacks

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** M03

**Wave:** 4 | **Status:** VERIFIED (x64 paired backend; 2026-12-11)

**Architecture scope:** `paired_backend`; x64 BSP RSP0/IST stacks only. ARM64 BSP exception/entry stacks are owned by I05 and use the guarded-stack contract from M03; do not emulate x64 TSS/IST on ARM64.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and source anchors
Kernel/Kernel.cpp; LibKernel/System/MemoryManagement/GDT; KernelStack owner from M03.

## Implementation steps (in order)
1. Check whether the Library 4E.4 changes exist locally. If so, verify them; do not reimplement.
2. Allocate and pin five separate 16 KiB guarded supervisor RW/NX stacks for BSP RSP0 and IST1–4 before altering the live TSS. Keep early static bootstrap stacks for rollback.
3. Disable maskable interrupts around the TSS update; validate every top address, restore prior interrupt state. On partial failure roll back or halt safely; do not continue with a partially installed TSS.
4. Keep references pinned for the BSP lifetime. Do not enable user-mode entry or migrate AP stacks here.

## Acceptance tests
- [x] Five separate 16 KiB guarded stacks have valid usable bounds, 16-byte-aligned tops, unmapped guards, supervisor RW/NX pages, one pinned execution reference each, and matching RSP0/IST1-4 TSS tops.
- [x] Injected allocation failure after one stack allocation rolls back all guarded resources before TSS publication; the original bootstrap TSS pointers remain intact and normal initialization succeeds on retry.
- [x] x64 QEMU `max` and `qemu64` pass the full regression suite and both M08 diagnostics. No ring transition or actual emergency fault is claimed.

## Verification evidence (2026-12-11)

- Tested source HEAD: `b092b47a1370c64d3b011487464aba43ce800e7d`, with the M09 and M08 worktree changes uncommitted. No commit or push was made.
- Native Visual Studio MSBuild 18.14.0 x64 Debug and Release `Kernel.vcxproj` builds passed using the current v145 toolset. Existing D9025 (`/sdl` overridden by `/GS-`) and LNK4210 (`.CRT` section) warnings remain.

  ```powershell
  & $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 >nul && cd /d A:\Dev\Projects\MyOSProj && set CL= && msbuild.exe Kernel\Kernel.vcxproj -t:Build -p:Configuration=Debug -p:Platform=x64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -v:minimal && msbuild.exe Kernel\Kernel.vcxproj -t:Build -p:Configuration=Release -p:Platform=x64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -v:minimal'
  & '.\Tests\run-kernel-regression.ps1' -QemuPath 'C:\Program Files\qemu\qemu-system-x86_64.exe' -ImageDirectory '.\bin\x64\Debug' -OvmfDirectory '.\Tools\x64\Debug\QemuRunner\OVMF_BIN\Latest\x64\Debug' -ResultsDirectory (Join-Path $env:LOCALAPPDATA 'MyOSProj\M08\x64-debug') -CpuModels @('max','qemu64') -TimeoutSeconds 180
  ```

- Current-source QEMU TCG/q35 captures both reached the complete suite marker. `max`: 107 PASS / 1 unsupported SKIP / 0 FAIL, capture `%LOCALAPPDATA%\MyOSProj\M08\x64-debug\20261211-084817-236-max-e2d1e73c`; `qemu64`: 104 PASS / 4 unsupported SKIPs / 0 FAIL, capture `%LOCALAPPDATA%\MyOSProj\M08\x64-debug\20261211-084832-115-qemu64-1646fb9c`. Both serial logs report PASS for `guarded RSP0/IST allocation rollback preserves bootstrap TSS` and `guarded RSP0 and IST exception stacks`. Tested x64 Debug `SYS\Kernel.bin` SHA-256: `0E4A209E8ADA47019D9C466B94471E7997DFAEAB3E9019F4EE3D02F49D588888`.
- M08 is x64-specific: ARM64 BSP exception/entry stacks are separately owned by I05 and are not emulated with x64 TSS/IST. Runtime evidence is single-CPU QEMU TCG only; no physical-hardware run, ring transition or emergency-fault exercise is claimed. The Debug-only GDT inspection query does not change the production GDT API or descriptor ownership.

**Completion:** M08 is VERIFIED for its x64 BSP RSP0/IST scope. M03, I05, M08 and M09 are all verified, satisfying the manifest's `guarded_stacks` checkpoint.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- ARCHITECTURE_ROADMAP.md §33–37 (Library; newer than remote, verify first)
- KERNEL_EXECUTION_ROADMAP.md
