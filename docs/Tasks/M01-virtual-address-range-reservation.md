# M01 — Virtual address range reservation

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** B01

**Wave:** 2 | **Status:** VERIFIED (x64 and ARM64, 2026-12-10)

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: LibKernel/System/Memory/VirtualMemoryManager.h/.cpp, PageAllocator. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Add kernel-owned region records for reserved ranges with checked size and alignment
2. implement reserve/release without allocating data pages, reject overlap and overflow
3. maintain per-address-space region ownership
4. preserve existing UserPage token API


## Acceptance tests and evidence

- [x] Reserve adjacent ranges, reject overlapping/cross-boundary requests.
- [x] Releasing a reservation with mappings is rejected.
- [x] Rollback on capacity failure leaves state unchanged.

- [x] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [x] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Consolidated requirements / baseline-specific correction
Library §34: reserve supervisor-only ranges in an unused high-half PML4 subtree established before cloning address spaces; map caller-owned NX pages with unmapped guards, reject release while mapped, test stale reservation reuse and visibility in an older clone. Verify whether already implemented locally first.
These corrections take precedence over older overlapping steps above; do not expand scope into named sibling tasks.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Verification evidence (2026-12-10)

- Base and final HEAD: `8506c1d4b5a7aeeb0d452d2c93bbfe29c45320c4`; no commit was created. The tested source was this commit plus the uncommitted `Kernel/Kernel.cpp` diagnostic changes. B01 is VERIFIED and satisfies the M01 prerequisite.
- Both backends already implemented the kernel-global range arena and mapping lifecycle. Initialization establishes the range page-table area before address-space creation; range reservation updates fixed slot metadata without allocating caller data pages; mapped pages remain caller-owned and are NX; guards stay unmapped. `ReleaseKernelVirtualRange` rejects live mappings. A range is allocator-selected (the API does not accept a caller-selected base), so overlap is prevented by disjoint slots rather than by accepting/rejecting an explicit overlapping-base request.
- Added common Debug diagnostics for invalid/overflowing sizes, adjacent full-slot reservations and disjoint extents, capacity exhaustion with retained-handle/state checks and successful recovery, and stale-handle rejection after slot reuse. The x64 path also checks cross-boundary mapping rejection and mapped-release rejection. The ARM64 path now checks those same behaviors and creates its address-space clone before the kernel mapping to verify visibility in an older clone.
- Native MSBuild 18.14.0-1.26580.1+0f1a04f93, Visual Studio Developer Command Prompt environment initialized by `VsDevCmd.bat -arch=amd64 -host_arch=amd64`, toolset `v145`. Exact matrix command (all four targets PASS):

  ```powershell
  & $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 >nul && cd /d A:\Dev\Projects\MyOSProj && msbuild.exe MyOSProj.slnx -t:Kernel -p:Configuration=Debug -p:Platform=x64 -v:minimal && msbuild.exe MyOSProj.slnx -t:Kernel -p:Configuration=Release -p:Platform=x64 -v:minimal && msbuild.exe MyOSProj.slnx -t:Kernel -p:Configuration=Debug -p:Platform=ARM64 -v:minimal && msbuild.exe MyOSProj.slnx -t:Kernel -p:Configuration=Release -p:Platform=ARM64 -v:minimal'
  ```

  Existing D9025 and LNK4210 warnings remained; no new warning was attributed to M01. Debug artifacts tested: x64 `Kernel.bin` SHA-256 `C801C20A5AD971EE625C3DB4EC6F4C22BD42749F93ACC1CB2A6CBE6E105E6E42`; ARM64 `Kernel.bin` SHA-256 `C6B863E50E84DE823F4B2027FBFD38B2DE4F8E410AF25A0ADB3050A61027C7FE`.
- x64 Debug regression command:

  ```powershell
  & '.\Tests\run-kernel-regression.ps1' -QemuPath 'C:\Program Files\qemu\qemu-system-x86_64.exe' -ImageDirectory '.\bin\x64\Debug' -OvmfDirectory '.\Tools\x64\Debug\QemuRunner\OVMF_BIN\Latest\x64\debug' -TimeoutSeconds 180
  ```

  QEMU `max`: 95 PASS, 1 unsupported-feature SKIP, 0 FAIL; `qemu64`: 92 PASS, 4 unsupported-feature SKIPs, 0 FAIL. Both emitted the overall suite PASS marker. Captures: `%LOCALAPPDATA%\MyOSProj\KernelRegression\20261210-085606-730-max-9283927f` and `%LOCALAPPDATA%\MyOSProj\KernelRegression\20261210-085619-085-qemu64-3ad164aa`.
- ARM64 Debug used the existing QemuRunner build and Debug profile from an isolated staging copy, with a separate writable OVMF variable store and temporary `HaltOnStart=false`/logging-disabled settings. Runner arguments: `QemuRunner.exe ARM64 debug A:\Dev\Projects\MyOSProj\bin\ARM64\Debug`. QEMU used `virt,gic-version=3`, `cortex-a710`, TCG, 4096 MiB, `ramfb`, and stdio serial. Result: 28 PASS, 0 SKIP, 0 FAIL, aggregate ARM64 suite PASS. Capture (stdout, stderr, exact QEMU command and result JSON): `%LOCALAPPDATA%\MyOSProj\M01\arm64-debug-20261210-085932`. The temporary staging directory was removed; the original runner settings hash and existing logs were unchanged.
- No architecture-exclusive M01 behavior or hardware prerequisite remains. The QEMU ARM64 profile is GICv3/TCG; its lack of AHCI and ATA PIO support is unrelated to M01. No API or ownership contract changed, and no M01 parity gap remains. M02 and M03 remain separate dependent tasks; this verification does not close the guarded-stacks checkpoint.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#M01
