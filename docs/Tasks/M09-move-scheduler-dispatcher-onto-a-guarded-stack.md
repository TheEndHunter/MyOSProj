# M09 — Move scheduler dispatcher onto a guarded stack

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** M03, S01

**Wave:** 4 | **Status:** VERIFIED (shared x64/ARM64 scope; 2026-12-11)

**Architecture scope:** `shared`; preserve the common scheduler-stack ownership/lifetime contract and implement equivalent guarded dispatcher stacks on x64 and ARM64 using each native context-switch backend.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and source anchors
ThreadManager.cpp, CpuArchitecture cooperative switch, KernelStack from M03.

## Implementation steps (in order)
1. Check local checkout for Library 4E.5; reuse existing work.
2. Create a guarded scheduler stack and hold an execution reference before switching from caller to dispatcher; preserve caller context and existing voluntary/async resume target.
3. On Run exit switch back to caller first, then release stack reference and reclaim. Roll back failures without changing active context.
4. Implement the ARM64 equivalent behind its native context-switch backend using the same `KernelStack` ownership and release contract. No AP work is added by this task.

## Acceptance tests
- [x] On x64 and ARM64, a stack-local address lies inside the usable range; both guard pages are verified unmapped while the stack is live, and every usable page is supervisor RW/NX.
- [x] Repeated `Run`, injected scheduler-stack allocation failure and recovery, timed waits, timer preemption and async register diagnostics pass; the execution reference is one while active and reclamation is observed only after returning to the caller.
- [x] x64 and ARM64 retain 16-byte stack alignment and their native context/ABI rules. M08 has since passed its x64 RSP0/IST scope; with M03 and I05, all required `guarded_stacks` tasks are verified.

## Verification evidence (2026-12-11)

- Tested source: HEAD `b092b47a1370c64d3b011487464aba43ce800e7d` plus the uncommitted changes recorded here; no commit or push was made. Source diff SHA-256 for the kernel/architecture source set: `BC697380775E800B62C1CDF4578B15D0F8A16863F7F6C990BDC09B83374B0766`.
- The latest KTest refactor at HEAD built successfully before implementation. After implementation, native Visual Studio MSBuild 18.14.0 builds passed for `Kernel.vcxproj` in x64 Debug, x64 Release, ARM64 Debug and ARM64 Release. Existing D9025 (`/sdl` overridden by `/GS-`) and LNK4210 (`.CRT` section) warnings remain.

  ```powershell
  & $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 >nul && cd /d A:\Dev\Projects\MyOSProj && set "CL=" && msbuild.exe Kernel\Kernel.vcxproj -t:Build -p:Configuration=Debug -p:Platform=x64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -v:minimal'
  & $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 >nul && cd /d A:\Dev\Projects\MyOSProj && set "CL=" && msbuild.exe Kernel\Kernel.vcxproj -t:Build -p:Configuration=Release -p:Platform=x64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -v:minimal'
  & $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=arm64 -host_arch=amd64 >nul && cd /d A:\Dev\Projects\MyOSProj && set "CL=" && msbuild.exe Kernel\Kernel.vcxproj -t:Build -p:Configuration=Debug -p:Platform=ARM64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -v:minimal'
  & $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=arm64 -host_arch=amd64 >nul && cd /d A:\Dev\Projects\MyOSProj && set "CL=" && msbuild.exe Kernel\Kernel.vcxproj -t:Build -p:Configuration=Release -p:Platform=ARM64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -v:minimal'
  ```

- B02/B09 regression harness self-tests passed. Current-source runtime captures reached the suite and persistent-worker markers with zero KTest failures:

  | Architecture/profile | Result | Capture |
  |---|---:|---|
  | x64 QEMU q35/TCG `max` | 106 PASS / 1 unsupported SKIP / 0 FAIL | `%LOCALAPPDATA%\MyOSProj\KernelRegression\20261211-083947-279-max-5d1292f8` |
  | x64 QEMU q35/TCG `qemu64` | 103 PASS / 4 unsupported SKIPs / 0 FAIL | `%LOCALAPPDATA%\MyOSProj\KernelRegression\20261211-084004-884-qemu64-3eacf12e` |
  | ARM64 QemuRunner GICv3 baseline (`virt`, `cortex-a710`, TCG, 1 CPU) | 44 PASS / 0 SKIP / 0 FAIL | `%LOCALAPPDATA%\MyOSProj\KernelRegression\arm64-baseline-gicv3-20261211-083947-468-195e3f61` |
  | ARM64 QemuRunner GICv3 no-framebuffer (same CPU/platform) | 43 PASS / 0 SKIP / 0 FAIL | `%LOCALAPPDATA%\MyOSProj\KernelRegression\arm64-no-framebuffer-gicv3-20261211-083953-234-de7d1819` |

- Both architectures passed the shared KTest identifiers `scheduler stack allocation failure rolls back before retry` and `scheduler executes on guarded owned bootstrap stack`. x64 also passed timer-preemption GPR/RFLAGS/stack checks and x87/SSE switching; AVX passed on `max` and was correctly skipped on `qemu64`. ARM64 passed timer IRQ/preemption and cooperative/thread-context diagnostics. x64 Debug `SYS\Kernel.bin` SHA-256: `E7E65A6C4109755AF91116C42F65EF9FFE6A688A859D7DD83C1D569812FAF653`; both retained x64 captures use that exact image. ARM64 Debug `SYS\Kernel.bin` SHA-256: `DCE9B273589F01E9164E70CC93AF8AA5B63636D448617CD67E8BB9D3AB7C6613`; `BOOTAA64.efi`: `12084F4A733CF474D4E3BC74C7CF3B01E4E944FD324E98ABFF2E4C57F1671A19`.
- Initial failed captures are retained: x64 `20261211-083619-416-max-484c5da0` and `20261211-083621-803-qemu64-bf5ffdf8` exposed a test that queried guard mappings after the stack had been reclaimed; the checks now capture guard and permission state while the stack is active. ARM64 captures `arm64-baseline-gicv3-20261211-083619-611-5cc2fd5a` and `arm64-no-framebuffer-gicv3-20261211-083625-188-3e14b11b` passed all KTests but the harness rejected an obsolete `[KTEST]` physical-memory marker; the expected marker now matches the actual `[EARLY]` output. These failures and their results remain under `%LOCALAPPDATA%\MyOSProj\KernelRegression`.
- Runtime evidence is QEMU TCG, single CPU only; physical hardware and SMP are not claimed. The separate S10 x64 diagnostic investigation is now VERIFIED; its evidence does not alter M09's shared guarded-stack acceptance or resolve the distinct historical QMP `CpuHaltForever` stall.

**Completion:** M09 is VERIFIED for shared x64 and ARM64 guarded scheduler-stack ownership, context switching, rollback, and post-return reclamation. M08 has since passed, and M03/I05 are verified; the manifest's `guarded_stacks` checkpoint is closed.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- ARCHITECTURE_ROADMAP.md §33–37 (Library; newer than remote, verify first)
- KERNEL_EXECUTION_ROADMAP.md
