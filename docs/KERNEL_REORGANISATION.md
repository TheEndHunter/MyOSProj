# Kernel Reorganisation Recovery

## Scope and guardrails

This ledger records KR01, KR02, and controlled KR03 migrations. Earlier checkpoints retained legacy implementations; this recovery removed only partition-diagnostic duplicates after the replacement passed validation. `Kernel.cpp` remains the reference for boot invocation and result aggregation until each diagnostic migration is verified. `KrnlMain` has not been moved.

The preceding KR01/KR02 ledger was created at reviewed commit `80b7ed6acdc19d56f5df544a2311214b812ea196` (`Expand kernel runtime diagnostics`), preceded by `81943d27c6210ae7f9e32d7703d2cd197e5f1290`. Its initial worktree was clean. The task manifest has 182 tasks and no formal KR task entries; its parity policy identifies x64 and ARM64 as primary architectures. The recovery and partition migration recorded below started from reviewed commit `9e49110dedd25dac5bc332f5af9be5792d5dcb62` (`Move diagnostic ownership into KTest`).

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

## Historical worktree snapshot before commit 9e49110

The following four-file snapshot is retained from the earlier 80b7ed6 checkpoint. It is not the current worktree state.

| File | Current Git blob | Current SHA-256 | Current lines |
|---|---|---|---:|
| `Kernel/Kernel.cpp` | `b323c5d6b7add8c2fa02b6e17157c46e8be24b72` | `E201ABE93C8534495930AAEB6959B4CC434399AB22B7EB419AD80597C20F93B3` | 5,561 |
| `Kernel/Kernel.h` | `e9de078e` | `B46DFBAAA4710CA74880FC1DB4B1EE28DFFDC51358F56A5F927C1F0B781F03CF` | 7 |
| `Kernel/KTest/KTest.cpp` | `0048b0ef` | `4A565C8947904530DC9BFE84CF951C2984A80B348491EA9CD674740783FBE4BB` | 3,776 |
| `Kernel/KTest/KTest.h` | `6b315023` | `AB2CD77B1BCFA2F28BD2902F4EDA797CAC5E61B1B6B76499C1B224E24F55DE6D` | 167 |

## Stage A/B — Diagnostic recovery and verified checkpoint

### Starting state and source fingerprints

- `HEAD` was exactly `9e49110dedd25dac5bc332f5af9be5792d5dcb62`; the pre-edit worktree was clean and `git diff --check` passed. No pre-existing user changes were overwritten.
- Starting-file sizes, line counts and SHA-256 values were collected from the reviewed commit:

| File | Bytes | Lines | SHA-256 |
|---|---:|---:|---|
| `Kernel/Kernel.cpp` | 296,884 | 5,903 | `4E40F7A8AFF3FCF87B667B5715CCECC2654706F7887C166A47EB8977AFC52D70` |
| `Kernel/Kernel.h` | 183 | 9 | `4CDE72A80403D94AECD0E3C291154520781C6BD87DFC3F5DA169F2EF8F30D0E8` |
| `Kernel/KTest/KTest.cpp` | 222,201 | 3,992 | `9E6C62868614B7E561DE35BF8FB7BFFC1A815219E666627F6129A1782FB9A0FC` |
| `Kernel/KTest/KTest.h` | 7,321 | 187 | `B7C390859DACE9FA231F1DFD4531C62DAEB955DBE8E920BEDF739D5A91F6ACEB` |
| `Kernel/Diagnostics/StorageDiagnostics.cpp` | 5,337 | 125 | `D6DC8511A0D4C5520CA99DF39E76B724AAC47D7E77CC411D7AC5523C1886ECD9` |
| `Kernel/Diagnostics/StorageDiagnostics.h` | 215 | 18 | `C6B5A852FC2D8A81ADA0F92A27D130D8156B8C1513153BD46F7675DA652E8AD2` |
| `Kernel/Kernel.vcxproj` | 11,337 | 238 | `299BC56DE252E3459483764C648289D86ACDD8AEB23355770F193CD8B64A909D` |
| `Tests/run-kernel-regression.ps1` | 51,036 | 1,007 | `760FCEAA69D73B948C2F79E73B4941C62E84128D6660975150AE587B5740865F` |

### Recovered diagnostics and harness

- Corrected the required x64 marker names for cooperative per-thread ownership and asynchronous x87/SSE state. The independent x87 and SSE/MXCSR asynchronous results require their respective bits from both threads, successful thread lifecycle/cleanup, workload and peer progress, and bounded rendezvous completion. AVX/YMM remains conditional on validated feature support.
- Added the fresh-thread extended-state fixture that enters the assembly diagnostic directly, before a C++ prologue can alter the initial register state. The assembly-visible fixed-width state layout has compile-time offset/size assertions. It checks initial x87, MXCSR, XMM and supported YMM state, isolation, bounded rendezvous and cleanup; its result contributes to the suite. The separate initial-AVX marker passes on `max` and is capability-gated on `qemu64`. No context-switch assembly was changed.
- The pre-fix captures contained suite and persistent-worker evidence but lacked required diagnostic evidence, including the old combined/renamed x64 state markers and the serial polling receive marker. The harness was waiting for all required markers, so the 180-second and 600-second reports were consequences of missing mandatory output, not serial decoding, ANSI removal, suite-marker detection or persistent-execution detection. It now reports missing identifiers promptly and its synthetic completed-suite/missing-xstate capture fails; a complete applicable capture passes.
- `Tests/run-kernel-regression.ps1 -SelfTest` passed after the recovery and again after the partition migration, including required-marker, expected-SKIP, unexpected-SKIP and expected-fatal cases.

### Changed files and final source fingerprints

| File | Functions/declarations changed | Purpose |
|---|---|---|
| `Kernel/Kernel.cpp` | x64 async extended-state reporting; fresh-thread diagnostic invocation/aggregation; ARM64 and x64 partition call sites; retired local partition fixture | Restore S11 result ownership, then route partition diagnostics through StorageDiagnostics while retaining suite aggregation |
| `Kernel/KTest/KTest.cpp` | Fresh-thread fixture and independent async state reporting; retired duplicate partition fixture | Restore S11 coverage and remove the verified-unused subsystem duplicate; preserve byte writers used by filesystem fixtures |
| `Kernel/KTest/KTest.h` | Fresh-thread fixture declaration; remove unused partition declaration | Keep diagnostic declarations with their active owners |
| `Tests/run-kernel-regression.ps1` | Required x64 markers, early missing-marker reporting and synthetic self-test captures | Enforce actual diagnostic evidence and prevent completed suites from becoming generic timeouts |
| `docs/KERNEL_REORGANISATION.md` | Recovery and migration evidence | Preserve the verified checkpoint and next migration record |

| File | Final bytes | Final lines | Final SHA-256 |
|---|---:|---:|---|
| `Kernel/Kernel.cpp` | 298,605 | 5,481 | `3DD1E4B6BBFAED676FCF1D740E660FE439090DA873B3021F1B8DC59114C41623` |
| `Kernel/Kernel.h` | 192 | 7 | `B46DFBAAA4710CA74880FC1DB4B1EE28DFFDC51358F56A5F927C1F0B781F03CF` |
| `Kernel/KTest/KTest.cpp` | 227,121 | 3,784 | `A234C48526054477A7BD6D88773BBB156C43793156AB57CD1346D5F3001528E1` |
| `Kernel/KTest/KTest.h` | 7,518 | 167 | `61FFFDDC332BC3C2BD3A556A16E38902AE51CF477F7DC007A004C7EBBF3C3A98` |
| `Kernel/Diagnostics/StorageDiagnostics.cpp` | 5,462 | 111 | `A276E72724BD40B01C7159FE4EBBBFB3392CC498D1D431EB8080ED0DBAA4E424` |
| `Kernel/Diagnostics/StorageDiagnostics.h` | 232 | 15 | `7114276C12026F82FB99112B438D5F5B62F7955B902513BF2B22C56FA0C7C19F` |
| `Kernel/Kernel.vcxproj` | 11,574 | 238 | `9F31CA9EFE3C96AE8B11BC3036B016BF6603C7E7E7EEB832928FA5DC4FDBD71A` |
| `Tests/run-kernel-regression.ps1` | 54,041 | 966 | `37DB9C67CADF8C9560C4DB4C67EB9BF8077C1CE16EB577EE1BA95FAE7817EF8E` |

### Native build and runtime evidence

- Native MSBuild: `A:\Programs\Microsoft Visual Studio\18\Insiders\MSBuild\Current\Bin\amd64\MSBuild.exe`, MSBuild `18.14.0.58001`; MSVC `19.53.37019` (ARM64 compiler banner). Commands used `/t:Rebuild`, `Kernel\Kernel.vcxproj`, the exact `/p:Configuration` and `/p:Platform`, `/p:SolutionDir=A:\Dev\Projects\MyOSProj\`, `/m /nologo /v:minimal`.
- The final post-migration matrix passed in all four configurations. There were no build errors. Existing warnings include x64 D9025 (`/sdl` overridden by `/GS-`), LNK4210 (`.CRT` section), and Release LTCG notices; the compiler-security configuration was not changed.

| Architecture | Debug | Release |
|---|---|---|
| x64 | PASS — `Kernel.bin` SHA-256 `370AA7BEB13B23893BA6610231024250BEADE52C6790AA915B20377E090DEAB1` | PASS — `1A815F274C2D9E2F3AC1093206AA5D66982F047AB316F292CF7348FDC6C1B746` |
| ARM64 | PASS — `BE1B7FE8195E897B6A71DFBF3DE3CE75D3843380C474FA28D5B46D454651717A` | PASS — `58275FA2983AA889A17BDBF5CF01A12B2EACD618D2DD511556B65F931FE78A13` |

- Stage B Debug runtime images, from the matrix that immediately preceded those captures: x64 `Kernel.bin` SHA-256 `C6145C67CBDF1EC7BA012AF586DA70812A5492BF1F5506AFCE3FE1ABAAE5E866`; ARM64 `FEF332A8CA9FB8F7A3DCF315CECC97968035BA93CEB196D70390F4F81F98A160`. The table above records the later post-migration matrix artifacts.
- Stage B x64 Debug acceptance: ten independent `max` captures and ten `qemu64` captures all passed. `max`: 128 PASS / 1 expected hardware/clock SKIP / 0 FAIL per run. `qemu64`: 124 PASS / 5 capability-classified SKIP / 0 FAIL per run. Every run had zero unexpected skips, all mandatory diagnostics, suite PASS, persistent-worker PASS and controlled harness termination.
- Stage B ARM64 Debug acceptance, through the existing Visual Studio QemuRunner workflow: GICv2 baseline (59 PASS), GICv2 no-framebuffer (58 PASS), GICv3 baseline (59 PASS), and GICv3 no-framebuffer (58 PASS). Every run had 0 SKIP / 0 FAIL, all mandatory diagnostics, suite PASS, persistent-worker PASS and controlled termination.
- The isolated documented lower-guard probes passed independently: x64 `max`, 95 PASS / 1 expected SKIP / 0 FAIL, test `Kernel.bin` SHA-256 `D911BC877F8D4E079910D4141CB490F7F5B6531F0164C12CA959BECC37997E50`; ARM64 GICv3 baseline, 33 PASS / 0 SKIP / 0 FAIL, test `Kernel.bin` SHA-256 `649676589589E24D2D3652C5433BC23F36BEEB42E8005A10A8A4A1638DF3B7B1`. Each result reported the expected fatal event; the ARM64 harness also verified the vector-4 guard FAR check. Fault-injection builds were followed by normal Debug rebuilds and normal-image regression passes.
- Current serial logs, resolved QEMU commands and JSON results are retained under `%LOCALAPPDATA%\MyOSProj\KRRecovery\20261212-*`. No current acceptance capture failed. Two earlier exploratory S11 `KTestFailure` captures remain retained and are not counted as acceptance: `20261211-184600-480-qemu64-0baac3f3` and `20261211-185334-443-qemu64-ab3938d1`. The previously reported 180/600-second pre-fix attempts had no capture IDs recorded in the prior ledger; no IDs are inferred.
- Kernel Debug bootloader artifacts used for runtime tests: x64 `BOOTX64.efi` SHA-256 `0D91B83B41F448AECC64E30B90933457172293BDDF78496F489956C49C6DAFD1`; ARM64 `BOOTAA64.efi` SHA-256 `65A6ECF11C7FE476BEBB4EC6609476755FD8D949408B32D7217C58A00966DFD4`. The Kernel project does not build the bootloader; the artifacts post-date the latest Bootloader/UEFI source commit (`127dcf8b4889d4a7834634ad15c2e22dd7fee87d`, 2026-12-08), and those sources were unchanged for this task.

### Parity and limitations

- The partition diagnostic is architecture-independent and uses one common implementation for x64 and ARM64. Both architectures passed their required runtime profiles; architecture-specific controller configuration remained in the existing ARM64 QemuRunner profiles.
- QEMU runtime validation used TCG and one CPU. It does not establish physical-hardware or SMP behavior. The x64 `qemu64` feature-gated skips were accepted by the harness; no unsupported feature was reported as PASS.

## Stage C — Partition/storage diagnostic migration

- Compared all three implementations in `Kernel.cpp`, `KTest.cpp` and `Diagnostics/StorageDiagnostics.cpp`. The existing StorageDiagnostics implementation had the full active coverage: MBR entry parsing, output-capacity rejection without overwriting the caller's entry, partition-relative read translation, read bounds/no extra parent read, and rejection of out-of-device extents. Its output and boolean result semantics match the Kernel implementation; KTest's duplicate had the same cases but no suite-result global.
- `Kernel.vcxproj` already includes `StorageDiagnostics.cpp` and `StorageDiagnostics.h`; no project-file or filter-file edit was needed. No `Kernel.vcxproj.filters` exists in the project tree.
- Redirected the x64 and ARM64 call sites to `Kernel::System::Diagnostics::RunPartitionDiagnostics` while retaining the two old definitions for initial validation. The x64 return still writes `g_partitionDiagnosticsPassed`, which remains included in the final x64 suite aggregation; the ARM64 return remains in `allArm64DiagnosticsPassed`. All partition markers executed and all x64/ARM64 profiles passed before removal.
- Removed the now-unused `Kernel.cpp` and `KTest.cpp` partition fixtures/implementations and the KTest declaration. Kept the shared little-endian fixture writers because filesystem diagnostics use them. The diagnostic owner is now `StorageDiagnostics.cpp`; no partition duplicate remains.
- After removal, all four native builds passed again. Runtime regressions passed again in six captures: x64 `max` and `qemu64` (128/1/0 and 124/5/0 PASS/SKIP/FAIL), plus ARM64 GICv2/GICv3 baseline and no-framebuffer (59 or 58 PASS, 0 SKIP, 0 FAIL). All six pre-removal and all six post-removal serial captures contain the three partition diagnostic PASS markers; no required partition marker is missing, and each overall suite passed.

## Current worktree and next checkpoint

- `HEAD` remains `9e49110dedd25dac5bc332f5af9be5792d5dcb62`; changes are uncommitted. Modified files: `Kernel/Kernel.cpp`, `Kernel/KTest/KTest.cpp`, `Kernel/KTest/KTest.h`, `Tests/run-kernel-regression.ps1`, and this ledger. `Kernel/Kernel.h`, `StorageDiagnostics.cpp/.h` and `Kernel.vcxproj` were not changed.
- `git diff --check` passed. Visual Studio `run_build` reported success after the final source edits. No commit or push was made.
- No production implementation was removed; `KrnlMain`, production context-switch code, boot order, storage/filesystem functionality and project configuration remain in place. Other diagnostic groups still have duplicates and remain staged for later checkpoints.
- Recommended next KR03 migration: filesystem diagnostics, following the manifest/roadmap ordering. Do not combine it with another group; inventory, compare, redirect, validate, then remove its duplicates in a separate checkpoint.
