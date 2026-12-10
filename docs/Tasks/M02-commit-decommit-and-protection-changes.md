# M02 — Commit, decommit and protection changes

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** M01

**Wave:** 3 | **Status:** VERIFIED (x64 and ARM64, 2026-12-10)

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: VirtualMemoryManager, ProcessManager, SecurityManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Implement page-range commit/decommit/protect with explicit partial-failure or atomic rollback semantics
2. keep W^X and supervisor-only kernel mappings
3. record logical size separately from page-rounded size
4. never release a mapped frame until invalidation completes


## Acceptance tests and evidence

- [x] Zero-filled new pages, permissions correctly enforced, decommit/recommit returns zero.
- [x] Failure injection leaves a documented retryable state.
- [x] Write+execute rejected.

- [x] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [x] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Verification evidence (2026-12-10)

- Base and final HEAD: `8506c1d4b5a7aeeb0d452d2c93bbfe29c45320c4`; no commit was created. M01 is VERIFIED and satisfies the prerequisite. The tested source was this HEAD plus the uncommitted M02 implementation and Debug diagnostics.
- Added the move-only `UserMemoryRange` descriptor and shared commit/decommit/protect APIs. It retains the logical byte size separately from the page-rounded mapping size and binds the handle to an address-space generation, rejecting stale handles. Commit zero-fills allocator pages and advances a committed-prefix count; allocation failure preserves that prefix for retry with the same address, size and permissions. Decommit removes pages in reverse order and updates the prefix as mappings are removed. Protection validates the entire range before changing permissions and rejects W+X. The new VMM APIs remain kernel-internal; ProcessManager, SecurityManager and syscall interfaces were not changed.
- The x64 backend reads and updates user PTE permissions and invalidates the active page locally. ARM64 applies the equivalent AP/UXN/PXN permissions, data-cache clean, TLB invalidation and instruction-cache invalidation. Debug diagnostics on both architectures cover injected partial-commit/retry, logical versus rounded size, zero-fill, writable/read-only/executable permission descriptors, W+X rejection, decommit/recommit zero-fill and cleanup. The diagnostics inspect hardware page-table permission bits; they do not deliberately trigger user-mode write/execute faults.
- Native MSBuild 18.14.0, toolset `v145`, initialized with `VsDevCmd.bat -arch=amd64 -host_arch=amd64`. Exact x64 Debug/Release and ARM64 Debug/Release Kernel build matrix (all four PASS):

  ```powershell
  & $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 >nul && cd /d A:\Dev\Projects\MyOSProj && msbuild.exe MyOSProj.slnx -t:Kernel -p:Configuration=Debug -p:Platform=x64 -v:minimal && msbuild.exe MyOSProj.slnx -t:Kernel -p:Configuration=Release -p:Platform=x64 -v:minimal && msbuild.exe MyOSProj.slnx -t:Kernel -p:Configuration=Debug -p:Platform=ARM64 -v:minimal && msbuild.exe MyOSProj.slnx -t:Kernel -p:Configuration=Release -p:Platform=ARM64 -v:minimal'
  ```

  Existing D9025 and LNK4210 warnings remained; no new warning was attributed to M02. Debug artifacts: x64 `Kernel.bin` SHA-256 `AA083A3E033B0DDACDBEBADA5542365A3707C036EB2FDA1A9CEBD96FC04AC8AF`; ARM64 `Kernel.bin` SHA-256 `048ED43878FD06169B322391018D21AA5FA767DBFE4609FA3D104D77695A9EB5`.
- x64 Debug regression command:

  ```powershell
  & '.\Tests\run-kernel-regression.ps1' -QemuPath 'C:\Program Files\qemu\qemu-system-x86_64.exe' -ImageDirectory '.\bin\x64\Debug' -OvmfDirectory '.\Tools\x64\Debug\QemuRunner\OVMF_BIN\Latest\x64\debug' -TimeoutSeconds 180
  ```

  QEMU `max`: 100 PASS/1 unsupported-feature SKIP/0 FAIL. `qemu64`: 97 PASS/4 unsupported-feature SKIPs/0 FAIL. Both emitted the overall suite PASS marker and all M02 diagnostics passed. Captures: `%LOCALAPPDATA%\MyOSProj\KernelRegression\20261210-092245-674-max-ca87d517` and `%LOCALAPPDATA%\MyOSProj\KernelRegression\20261210-092258-208-qemu64-613b6036`.
- ARM64 Debug runner command: `QemuRunner.exe ARM64 debug A:\Dev\Projects\MyOSProj\bin\ARM64\Debug`. QEMU profile: `virt,gic-version=3`, `cortex-a710`, TCG, 4096 MiB, `ramfb`. Result: 33 PASS/0 SKIP/0 FAIL with aggregate suite PASS and all M02 diagnostics passing. The capture, exact generated QEMU command and result JSON are at `%LOCALAPPDATA%\MyOSProj\M02\arm64-debug-20261210-0915`; the isolated staging directory was removed and no M02 runner/QEMU process remains.
- Runtime evidence is from single-vCPU QEMU profiles, not physical hardware. Remote SMP TLB shootdown/address-space quiescence is outside M02 and remains tracked by P04 (x64) and P06 (ARM64); M02 does not enable SMP. There is no M02-specific x64/ARM64 parity gap or hardware-exclusive behavior.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#M02
