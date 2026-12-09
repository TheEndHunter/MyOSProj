# B02 — Automate kernel regression captures

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** B01

**Wave:** 2 | **Status:** VERIFIED (revalidated 2026-12-07)

**Architecture scope:** `paired_backend`; this task verifies x64 automation only. ARM64 automation is tracked by B09, and the integration parity checkpoint remains open until both capture systems pass.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: Kernel/Kernel.cpp KTest, existing QEMU runner, proposed tests/run scripts. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Create repeatable headless q35/OVMF runs with max and qemu64, independent disk copies and timeouts
2. parse KTest PASS/FAIL/SKIP and overall completion marker, reject silent hangs
3. preserve serial logs and command lines outside tracked build artifacts
4. support expected-fatal diagnostic cases separately


## Acceptance tests and evidence

- [x] A synthetic FAIL, missing overall marker and timeout fail the harness.
- [x] Both baseline runs captured.
- [x] Unsupported AVX/TSC skips distinguished from passes.

- [x] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [x] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#B02
- OS Event Model Design/T00-restore-reproducible-build-and-runtime-evidence.md

## Revalidation evidence (2026-12-07)

- Base/pinned baseline: `91232f6cdc160c54bfc637d217c10fdc7fe4d409`. Checkout HEAD: `16e6ca826bc65af2e5f2561337be34c38e1afe99`. B01 prerequisite is VERIFIED. Existing harness and prior records were present, so no implementation rewrite was needed.
- Harness self-test: **PASS**, exit 0. It verified synthetic KTEST FAIL, missing suite marker, timeout rejection, feature-SKIP classification and expected-fatal mode.

  ```powershell
  & '.\Tests\run-kernel-regression.ps1' -SelfTest
  ```

- Fresh baseline capture command: **PASS**, exit 0, QEMU 11.1.0, TCG/q35, OVMF, 4096 MiB, 90-second timeout. Each CPU model completed with an overall suite marker and zero KTEST failures.

  ```powershell
  & '.\Tests\run-kernel-regression.ps1' -QemuPath 'C:\Program Files\qemu\qemu-system-x86_64.exe' -ImageDirectory '.\bin\x64\Debug' -OvmfDirectory '.\Tools\x64\QemuRunner\OVMF_BIN\Latest\x64\debug' -TimeoutSeconds 90
  ```

  | CPU model | Result | PASS | SKIP | FAIL | Capture directory |
  |---|---|---:|---:|---:|---|
  | `max` | PASS | 85 | 1 unsupported (invariant TSC) | 0 | `%LOCALAPPDATA%\MyOSProj\KernelRegression\20261207-174728-457-max-3c43b1b8` |
  | `qemu64` | PASS | 82 | 4 unsupported (XSAVE/AVX/TSC) | 0 | `%LOCALAPPDATA%\MyOSProj\KernelRegression\20261207-174744-019-qemu64-d7fa151e` |

- Both captures contain independent EFI/LIBS/SYS disk directories, a per-run OVMF variable store, `serial.log`, `command.txt`, and `result.json`; both stdout/stderr files were empty. Artifacts remain outside the repository. No ARM64/x86 QEMU run or real expected-fatal fixture was performed. No kernel behavior or public ABI changed.
