# Kernel Reorganisation Recovery

## Scope and guardrails

This ledger records KR01, KR02, and the first guarded KR03 call-site switch. `Kernel.cpp` remains the reference for diagnostic invocation behavior until each corresponding KTest replacement is migrated and verified. No original diagnostic implementation has been deleted, and `KrnlMain` has not been moved.

The repository was at reviewed commit `80b7ed6acdc19d56f5df544a2311214b812ea196` (`Expand kernel runtime diagnostics`), preceded by `81943d27c6210ae7f9e32d7703d2cd197e5f1290`. The initial worktree was clean. The task manifest has no KR task entries; its parity policy identifies x64 and ARM64 as primary architectures.

## KR01 — Safe baseline

| File | Baseline Git blob | Baseline bytes | Baseline lines |
|---|---|---:|---:|
| `Kernel/Kernel.cpp` | `e385fc7` | 297,934 | 5,597 |
| `Kernel/Kernel.h` | `ff08fbdd` | 1,297 | 30 |

The source inventory identified the boot entry point in `Kernel.h`, architecture-conditioned assembly diagnostic symbols, and diagnostic implementations/result state in `Kernel.cpp`. `Kernel.cpp` has nested namespace and architecture/debug conditional regions; edits remained scoped to diagnostic declarations, callback dependencies, and the extended-state test data types. The existing x64 and ARM64 diagnostic behavior remains the reference pending KR03.

Baseline build failures recorded before the KTest repair:

- x64 Debug: link failures for missing KTest helper and thread diagnostic symbols.
- x64 Release and ARM64 Release: Debug-only test implementation was compiled in Release.
- ARM64 Debug: passed.

## KR02 — KTest ownership and repair

### Ownership decision

Usage/call-site review found that diagnostic code exists in both `Kernel.cpp` and `KTest.cpp`. Before the first KR03 change, `Kernel.cpp`'s boot path called its local `RunExtendedStateDiagnostics`, `RunThreadManagerDiagnostics`, and `RunExceptionDispatchDiagnostics`. The x64 Debug extended-state call now routes to KTest; the thread-manager and exception-dispatch boot calls still invoke their local Kernel.cpp implementations. KTest also has local calls among its own diagnostic routines.

The following diagnostic-only dependencies are now explicitly owned by KTest:

- x64 and ARM64 diagnostic assembly declarations, plus test-only breakpoint/page-fault/NMI trigger declarations, are in `Kernel/KTest/KTest.h`.
- `YieldForExtendedStateDiagnostic` and `ClobberKernelExtendedStateDiagnosticCallback` are declared in `KTest.h` and defined once in `KTest.cpp`; definitions were removed from the shared `Kernel.h` header.
- `Kernel.h` now contains only the kernel entry-point declaration. `KTest.cpp` no longer includes `Kernel.h` merely to obtain diagnostic declarations.
- Shared extended-state diagnostic data types are defined in `KTest.h`; the legacy Kernel.cpp consumer uses those types by their KTest-qualified names.

This is a test-dependency ownership change only. It does not remove the corresponding diagnostic implementations or migrate the Kernel.cpp boot call sites.

### First KR03 step — x64 extended-state diagnostics

The x64 Debug boot path now calls `Kernel::System::KTest::RunExtendedStateDiagnostics`. The original local `Kernel.cpp` implementation remains in place but is no longer called; it is retained for comparison until the KTest replacement is fully verified.

### Verification

- Visual Studio `run_build` passed after moving the callback definitions/declarations and again after switching the extended-state call site. The tool did not report the active configuration in its result.
- The prior full native build matrix passed after the main KTest repairs: Debug/Release x64 and Debug/Release ARM64. The test-ownership adjustment and the subsequent extended-state call-site switch were each followed by a successful project build, but no fresh four-configuration matrix result was emitted in this session.
- `Tests/run-kernel-regression.ps1 -SelfTest`, run with PowerShell Preview, passed its x64/ARM64 PASS, FAIL, missing-marker, timeout, required-diagnostic, conditional-SKIP, unexpected-SKIP, and expected-fatal cases.
- The user confirmed that x64 and ARM64 runtime suites were run and passed. The user's only reported non-PASS result was x64 `[KTEST] invariant TSC frequency validated: SKIP (reliable HPET source)`, an expected alternate-clock-path SKIP.
- After switching the x64 extended-state call site, QEMU max and qemu64 serial captures contained the extended-state PASS markers, the overall x64 suite PASS marker, the persistent-execution PASS marker, and zero diagnostic FAIL markers. The regression harness nevertheless returned `Timeout` at 180 seconds for both profiles; a 600-second max capture also timed out. These captures are not recorded as harness PASS results, despite the final serial content showing the markers.
- The full working-tree diff passed `git diff --check` after the test-dependency ownership edit.

## Current worktree record

Current HEAD remains `80b7ed6acdc19d56f5df544a2311214b812ea196`. The working tree contains changes to `Kernel/Kernel.cpp`, `Kernel/Kernel.h`, `Kernel/KTest/KTest.cpp`, and `Kernel/KTest/KTest.h`, plus this new ledger; no commit or push was made.

| File | Current Git blob | Current SHA-256 | Current lines |
|---|---|---|---:|
| `Kernel/Kernel.cpp` | `b323c5d6b7add8c2fa02b6e17157c46e8be24b72` | `E201ABE93C8534495930AAEB6959B4CC434399AB22B7EB419AD80597C20F93B3` | 5,561 |
| `Kernel/Kernel.h` | `e9de078e` | `B46DFBAAA4710CA74880FC1DB4B1EE28DFFDC51358F56A5F927C1F0B781F03CF` | 7 |
| `Kernel/KTest/KTest.cpp` | `0048b0ef` | `4A565C8947904530DC9BFE84CF951C2984A80B348491EA9CD674740783FBE4BB` | 3,776 |
| `Kernel/KTest/KTest.h` | `6b315023` | `AB2CD77B1BCFA2F28BD2902F4EDA797CAC5E61B1B6B76499C1B224E24F55DE6D` | 167 |

## Remaining work

1. Close the build evidence record with a fresh x64/ARM64 Debug/Release matrix and retain the runtime serial logs as evidence when available.
2. Diagnose why the regression capture wait reports `Timeout` even though the serial files contain all required markers.
3. Continue KR03 one diagnostic call site at a time; compare result assignments and output markers, and remove each original implementation only after replacement verification.
4. Keep any remaining Kernel.cpp code that is required for production behavior; do not remove a helper solely because a similarly named KTest function exists.
