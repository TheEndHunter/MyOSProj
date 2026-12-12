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

## KR03 checkpoint — Filesystem diagnostic migration

### Migration and verification

- Compared the active `Kernel.cpp` and `KTest.cpp` implementations before redirecting call sites. The consolidated implementation retains FAT12 mount/root/offset-read coverage and invalid-cluster-geometry rejection; Ext2 mount/path/range-read/EOF coverage; exFAT boot-region mount/checksum rejection; and VFS root/nested enumeration, metadata/read-only open, offset-read, seek and EOF coverage.
- `Kernel/Diagnostics/FilesystemDiagnostics.cpp/.h` now own these diagnostic fixtures and implementations. The VFS diagnostic retains its existing x64 Debug-only invocation scope. The shared FAT12, Ext2 and exFAT diagnostics run on both x64 and ARM64 Debug paths. No production filesystem or mount implementation was moved or removed.
- Redirected the x64 and ARM64 call sites while retaining invocation order and result aggregation. x64 stores the synthetic filesystem and VFS results in the existing suite globals; ARM64 folds the three shared filesystem results into its existing aggregate. The module and header are registered in `Kernel/Kernel.vcxproj`; no project filters file exists.
- Pre-removal captures passed after call-site redirection and before deleting duplicates. Captures are retained under `%LOCALAPPDATA%\MyOSProj\KR03-Filesystem\pre-removal`: x64 `20261212-171344-835-max-2e9f8ca0`, `20261212-171402-669-qemu64-9ccbf55a`; ARM64 `arm64-baseline-gicv2-20261212-171422-506-035e6a8b`, `arm64-no-framebuffer-gicv2-20261212-171430-012-a65327b8`, `arm64-baseline-gicv3-20261212-171436-406-adf32cc3`, and `arm64-no-framebuffer-gicv3-20261212-171440-447-6ad04ee7`.
- After removing the proven-unused `Kernel.cpp` and `KTest.cpp` duplicates and KTest declarations, the native rebuild passed for x64 Debug/Release and ARM64 Debug/Release. The first x64 rebuild exposed a missing x64-Debug guard around the remaining Kernel-local diagnostics; that guard was restored before the successful matrix. `run_build` and `Tests/run-kernel-regression.ps1 -SelfTest` also passed.
- Native commands ran after `VsDevCmd.bat -arch=amd64 -host_arch=amd64` (x64) or `VsDevCmd.bat -arch=arm64 -host_arch=amd64` (ARM64), with `CL` cleared:
  - x64 Debug: `msbuild.exe Kernel\Kernel.vcxproj -t:Rebuild -p:Configuration=Debug -p:Platform=x64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -nologo -v:minimal`
  - x64 Release: `msbuild.exe Kernel\Kernel.vcxproj -t:Rebuild -p:Configuration=Release -p:Platform=x64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -nologo -v:minimal`
  - ARM64 Debug: `msbuild.exe Kernel\Kernel.vcxproj -t:Rebuild -p:Configuration=Debug -p:Platform=ARM64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -nologo -v:minimal`
  - ARM64 Release: `msbuild.exe Kernel\Kernel.vcxproj -t:Rebuild -p:Configuration=Release -p:Platform=ARM64 -p:SolutionDir=A:\Dev\Projects\MyOSProj\ -m -nologo -v:minimal`

| Architecture | Debug `Kernel.bin` SHA-256 | Release `Kernel.bin` SHA-256 |
|---|---|---|
| x64 | `461F481655F6A4B8F730233279A2AA790A7698FC71881A03A2349876836E759C` | `D58D002758D48C1BBE2E039A1CDF24679DA43F9CB4FE58FA00B3399CCA5F1595` |
| ARM64 | `92E2B7D83C05BCCE012036B4504A5DBBE5969F60AE9A4D9896CFD5E93C70686A` | `ACF3CDDBE205846F2E2A1D730A620ABB013250576E9DD0FAE8E700231139FFC2` |

- Native toolchain: MSBuild `18.14.0.58001`; x64 MSVC `19.52.37035`; ARM64 MSVC `19.53.37019` Preview. Existing warnings remain: x64 D9025 (`/sdl` overridden by `/GS-`), LNK4210 `.CRT` section warnings, and Release LTCG notices. No compiler-security settings were changed.
- Post-removal runtime captures are retained under `%LOCALAPPDATA%\MyOSProj\KR03-Filesystem\post-removal`:

| Architecture/profile | Capture | PASS/SKIP/FAIL | Harness |
|---|---|---:|---|
| x64 max | `20261212-171929-991-max-4adac8f0` | 128/1/0 | PASS |
| x64 qemu64 | `20261212-171945-006-qemu64-a3964d46` | 124/5/0 | PASS |
| ARM64 GICv2 baseline | `arm64-baseline-gicv2-20261212-172006-412-bc1f6c15` | 59/0/0 | PASS |
| ARM64 GICv2 no-framebuffer | `arm64-no-framebuffer-gicv2-20261212-172010-997-ceaa20e3` | 58/0/0 | PASS |
| ARM64 GICv3 baseline | `arm64-baseline-gicv3-20261212-172016-973-e038c5d3` | 59/0/0 | PASS |
| ARM64 GICv3 no-framebuffer | `arm64-no-framebuffer-gicv3-20261212-172020-968-7419879b` | 58/0/0 | PASS |

- The post-removal capture audit found all four shared filesystem PASS markers in every run and all four VFS PASS markers in both x64 runs. Every result reported suite PASS, persistent execution, controlled test-VM stop, zero FAIL, and zero unexpected SKIP; result JSON had no missing mandatory diagnostics. The x64 max TSC SKIP and qemu64 feature-gated SKIPs were accepted by the harness.
- Debug bootloader artifacts used for runtime validation: x64 `EFI\efi\boot\BOOTX64.efi` SHA-256 `3EE3054E1340C6FDC765F38D132DAE107E5D044E44DE766FC0A1EDA49D68AA51`; ARM64 `EFI\efi\boot\BOOTAA64.efi` SHA-256 `00ECF8626919F24D24CEF0D86308F1CCFE245AFCB4F2A2BAC54012425CAB69DD`.

### Parity and limitations

- FAT12, Ext2 and exFAT use the same diagnostic implementation on both primary architectures, and their equivalent cases passed on x64 and ARM64. VFS diagnostics remain x64 Debug-only as inherited from the existing invocation scope; ARM64 VFS diagnostic execution and parity are not claimed. A follow-up should enable and validate the equivalent VFS cases on ARM64. The manifest has no formal KR task IDs, so no task ID is invented here.
- Runtime validation used QEMU TCG with one CPU. It does not establish physical-hardware or SMP behavior. No failed post-removal capture was produced.

### Current worktree and next checkpoint

- `HEAD` remains `407374922777b963355a7cbf03a636ffc157d15e`; the filesystem migration and this ledger update are uncommitted. Changed files: `Kernel/Diagnostics/FilesystemDiagnostics.cpp`, `Kernel/Diagnostics/FilesystemDiagnostics.h`, `Kernel/Kernel.cpp`, `Kernel/Kernel.vcxproj`, `Kernel/KTest/KTest.cpp`, `Kernel/KTest/KTest.h`, and this ledger. `Kernel/Kernel.h` and `Tests/run-kernel-regression.ps1` were not changed in this checkpoint.
- The filesystem diagnostic migration is verified for the existing applicable x64 and ARM64 runtime profiles. `KrnlMain`, production context-switch code, boot order, filesystem functionality and compiler-security settings remain unchanged. Other diagnostic groups still have duplicates and remain for later checkpoints. No commit or push was made.
- Next at this checkpoint: freestanding runtime diagnostics (completed in the next KR03 checkpoint below).

## KR03 checkpoint — Freestanding runtime diagnostics

### Migration and verification

- The active implementation and CRT probe were in `Kernel.cpp`; `KTest.cpp` contained an unreferenced duplicate with externally supplied probe state. No KTest call site existed. The active CRT initializer probe, arithmetic boundary checks, memory-routine checks and failure details now belong to `Diagnostics/FreestandingRuntimeDiagnostics.cpp`. The unused KTest implementation, declaration and its CRT-only decimal helper/include were removed.
- The module uses KTest's shared `WriteResult` reporting for the same three result identifiers. Kernel still invokes the diagnostics at the original startup point and stores its returned result in `g_freestandingRuntimeDiagnosticsPassed`, which remains included in x64 and ARM64 suite aggregation. The CRT service, boot sequence, and production runtime code were not changed.
- `Kernel.vcxproj` registers the new source/header. The CRT `.CRT$XIB` preinitializer probe and exactly-once dynamic initializer moved with the diagnostic fixture; they remain Debug-only. No x64/ARM64 backend split or hardware capability dependency applies to these common checks.
- Native x64 Debug, x64 Release, ARM64 Debug and ARM64 Release `Kernel.vcxproj` Rebuilds passed. `run_build` and `Tests/run-kernel-regression.ps1 -SelfTest` passed. Native toolchain and existing D9025, LNK4210 and Release LTCG warnings are as recorded above; the code change did not adjust compiler security settings.

| Architecture | Debug `Kernel.bin` SHA-256 | Release `Kernel.bin` SHA-256 |
|---|---|---|
| x64 | `A1F022DC24B929EFA1DE1AA6A619B70E56A3D095925DB8FC9464AE2B5CFBF57A` | `C6D190907368442AED136824036BFB061C6111C85E2D3CCB169E1478F488342C` |
| ARM64 | `79C3DCEC863395007AD657D0653B5FA0E3134363082CE95C8F5AC3058A36B475` | `7055E17449DDC390E8EF90E52289EC5279CF5394292238FDFEEB53A638E65156` |

- Runtime captures are retained under `%LOCALAPPDATA%\MyOSProj\KR03-FreestandingRuntime\post-removal`. The three freestanding markers (CRT initializer lifecycle, arithmetic boundaries, memory routines/overlapping moves) passed in every listed capture.

| Architecture/profile | Capture | PASS/SKIP/FAIL | Harness |
|---|---|---:|---|
| x64 max | `20261212-173021-124-max-6f87b334` | 128/1/0 | PASS |
| x64 qemu64 | `20261212-173036-305-qemu64-3df60fb5` | 124/5/0 | PASS |
| ARM64 GICv2 baseline (retry) | `arm64-baseline-gicv2-20261212-173111-929-4f73c2b5` | 59/0/0 | PASS |
| ARM64 GICv2 no-framebuffer | `arm64-no-framebuffer-gicv2-20261212-173059-430-e96753f9` | 58/0/0 | PASS |
| ARM64 GICv3 baseline | `arm64-baseline-gicv3-20261212-173121-164-ff2ed580` | 59/0/0 | PASS |
| ARM64 GICv3 no-framebuffer | `arm64-no-framebuffer-gicv3-20261212-173125-163-528b8736` | 58/0/0 | PASS |

- One initial ARM64 GICv2 baseline capture, `arm64-baseline-gicv2-20261212-173056-701-eb44b0c1`, is retained: all three migrated diagnostic markers and the ARM64 suite marker passed, but the persistent scheduler returned status 7 and persistent-worker execution reported FAIL (58 PASS / 0 SKIP / 1 FAIL), so the harness did not observe persistent execution. An isolated retry of that profile passed with 59/0/0. The failure was not reproduced; it is recorded as an unresolved intermittent scheduler/persistent-worker observation, not attributed to the freestanding diagnostic change. All successful captures showed persistent execution and controlled runner termination.
- Runtime acceptance uses QEMU TCG with one CPU and does not establish physical-hardware or SMP behavior. No failed CRT, arithmetic or memory diagnostic was observed. The B05 task remains `VERIFIED` under its recorded task-specific evidence; this source-ownership migration does not change manifest task status or historical evidence.

### Current worktree and next checkpoint

- `HEAD` remains `407374922777b963355a7cbf03a636ffc157d15e`; filesystem and freestanding runtime migrations are uncommitted. Current changed files include both diagnostics modules/headers, `Kernel.cpp`, `KTest.cpp`, `KTest.h`, `Kernel.vcxproj` and this ledger. `Kernel.h` and `Tests/run-kernel-regression.ps1` remain unchanged.
- The freestanding diagnostic implementation is shared and has passing x64 max/qemu64 and ARM64 GICv2/GICv3 profile captures. The initial ARM64 persistent-worker failure remains disclosed above. No commit or push was made.
- At the freestanding checkpoint, extended-state diagnostics were the recommended next migration; their verified migration and x64-only scope are recorded below.

## KR03 checkpoint — x64 extended-state diagnostics

### Migration and verification

- Moved the active x64 Debug interrupt/ordinary-ABI, cooperative per-thread, fresh-thread initialization, and asynchronous x87/SSE/MXCSR/AVX diagnostic implementations and their private state fixtures into `Kernel/Diagnostics/ExtendedStateDiagnostics.cpp/.h`. The module owns its x64 assembly declarations and callback hooks. KTest remains the shared result/serial reporting helper; Kernel retains boot order, result aggregation, non-xstate asynchronous GPR/RFLAGS/stack testing, and deferred-preemption/accounting checks.
- Kernel invokes the module at the original three points: early ABI/interrupt checks, thread-manager cooperative/fresh-thread checks, and asynchronous preemption. The emitted independent marker names and expected capability-gated SKIPs are unchanged. The cooperative result now participates in `g_extendedStateDiagnosticsPassed`, so a failed cooperative ownership case cannot be hidden by a passing fresh-thread case.
- Removed only the unreferenced KTest copies and dormant Kernel interrupt-state implementation, their private fixtures/declarations, and the duplicate KTest asynchronous-preemption suite. The active Kernel GPR and deferred-lock checks remain. No assembly, production context-switch or interrupt-save code, ARM64 implementation, `Kernel.h`, harness, or boot entry point changed. No shared kernel behavior changed.
- The retained-copy redirection stage passed x64 Debug rebuild and harness self-test. Pre-removal `max` capture `20261212-173907-485-max-07ee095e` passed 128/1/0; `qemu64` capture `20261212-173922-409-qemu64-6ef22483` passed 124/5/0.
- After duplicate removal, `Tests/run-kernel-regression.ps1 -SelfTest` passed. Native MSBuild Rebuilds passed for x64 Debug, x64 Release, ARM64 Debug and ARM64 Release. `run_build` also reported success. Build warnings were the existing x64 D9025 (`/sdl` overridden by `/GS-`), `.CRT` LNK4210 warnings and Release LTCG notices; no compiler-security settings were changed.

| Architecture | Debug `Kernel.bin` SHA-256 | Release `Kernel.bin` SHA-256 | Build | Runtime scope |
|---|---|---|---|---|
| x64 | `57369F7EFCFBC853AC3B7BD179F85B3F979DE3851E38D65918CE4CE5111C5071` | `E3899ABCA9E0F9584CF84857CFD524659F33477A781207404EAE5BA94A5656BA` | PASS | Required; 10 qemu64 and 10 max captures PASS |
| ARM64 | `E7874158CE6BDC2F6AFD03285800B35F3973E43EAEE938D6A20D84B3EDD9F838` | `ABCE1472C1757E206E74F0623ECB8A204445B33F2678E33C20B6EEE5EA265953` | PASS | NOT_REQUIRED by S11; ARM64 sources and shared behavior unchanged |

- Post-removal runtime captures are retained under `%LOCALAPPDATA%\MyOSProj\KR03-ExtendedState\post-removal`. All twenty harness result records report `Success=true`, complete required diagnostics, suite PASS, persistent execution and controlled stop; no capture failed.
  - qemu64: 10/10 passed, each 124 PASS / 5 expected unsupported SKIP / 0 FAIL: `20261212-174203-900-qemu64-54b5b6c9`, `20261212-174219-529-qemu64-ae603dee`, `20261212-174238-373-qemu64-7bdcc3af`, `20261212-174253-706-qemu64-8642ec81`, `20261212-174312-156-qemu64-74716575`, `20261212-174327-568-qemu64-ab4acfd5`, `20261212-174345-609-qemu64-fa1cf35a`, `20261212-174400-654-qemu64-75574422`, `20261212-174418-690-qemu64-22732c76`, and `20261212-174433-764-qemu64-4c2edda9`.
  - max: 10/10 passed, each 128 PASS / 1 expected SKIP / 0 FAIL: `20261212-174453-907-max-5a80cd30`, `20261212-174508-863-max-732f824f`, `20261212-174526-509-max-c6f2c65a`, `20261212-174541-533-max-b1ce4b81`, `20261212-174556-549-max-d760c5be`, `20261212-174614-367-max-afea9a6a`, `20261212-174629-369-max-5616690a`, `20261212-174644-356-max-5cfa4070`, `20261212-174702-138-max-2acd228c`, and `20261212-174717-131-max-31f3e7b9`.
- qemu64's five expected SKIPs are XSAVE using the FXSAVE fallback, interrupt-handler AVX, fresh-thread AVX, asynchronous AVX, and invariant-TSC validation using the reliable HPET source. max's single expected SKIP is invariant-TSC validation using HPET. Both profiles had zero unexpected SKIPs. Runtime used QEMU TCG/q35 with one virtual CPU; no physical-hardware or SMP claim is made.

### Architecture status and checkpoint

- x64: implementation, Debug/Release builds, and required repeated runtime validation PASS. x87/SSE/XSAVE and optional AVX remain x64-specific; feature gating and FXSAVE fallback behavior are unchanged.
- ARM64: build compatibility PASS in Debug/Release; runtime NOT_REQUIRED by S11. Existing ARM64 exception/context diagnostics remain unchanged and outside this x64-only migration.
- No new follow-up task identifier is assigned; the manifest has no formal KR task IDs and S11 remains `VERIFIED`. This checkpoint does not change task-manifest status.
- `HEAD` remains `407374922777b963355a7cbf03a636ffc157d15e`; the extended-state migration and ledger update are uncommitted. No commit or push was made. Stop here before beginning another diagnostic group.

## KR03 checkpoint — x64 CPU inventory diagnostics

### Migration and verification

- The checkpoint started from clean `HEAD` `027b3204fc30a7fe07a91786a6b4c1143249ed49`, newer than the prior checkpoint's recorded HEAD. Inspection of the intervening commit confirmed it recorded the filesystem, freestanding-runtime and extended-state migrations; it did not move or replace the CPU inventory diagnostics.
- Moved the existing x64 Debug CPU inventory, BSP identity/GS-local-state, per-CPU GDT/TSS isolation, record uniqueness/lifecycle and invalid-query checks into `Diagnostics/X64CpuDiagnostics.cpp/.h`. Kernel retains CPU-manager initialization, per-CPU descriptor setup, the original invocation point, and suite aggregation. Existing result names and inventory count output are preserved. No production CPU code, public kernel interface, `Kernel.h`, `KrnlMain`, ARM64 diagnostic, or boot order changed.
- This is a diagnostic ownership change only; it does not implement or verify P01, P09 or P06. P01 remains `VERIFICATION_REQUIRED` with x64 implementation `PARTIAL`; its prerequisites are I02 `VERIFIED` and S05 `VERIFICATION_REQUIRED`. P09 remains `VERIFICATION_REQUIRED` with both architectures `NOT_ASSESSED`; its document is proposed and requires equivalent x64/ARM64 inventory diagnostics. P06 remains `VERIFICATION_REQUIRED`, with ARM64 `NOT_ASSESSED`. No manifest status or parity gap was changed.
- Native MSBuild `Rebuild` passed for x64 Debug/Release and ARM64 Debug/Release. The passing invocation used `VsDevCmd.bat -arch=<x64|arm64> -host_arch=x64`, then `MSBuild.exe Kernel\Kernel.vcxproj /t:Rebuild /p:SolutionDir=A:\Dev\Projects\MyOSProj\ /p:Configuration=<Debug|Release> /p:Platform=<x64|ARM64> /m /nologo`; all four configuration/platform combinations were built. The first direct-project invocation lacked `SolutionDir` and failed resolving existing `LibCommon` headers. Compilation then exposed and corrected the new API's `BootInformation` namespace qualification before the final matrix passed. `Tests/run-kernel-regression.ps1 -SelfTest` passed.

| Architecture | Debug `Kernel.bin` SHA-256 | Release `Kernel.bin` SHA-256 | Build | Runtime scope |
|---|---|---|---|---|
| x64 | `F5AAC0B0C212F900903BA8681B7DA85224EDE8732A9E04297065B0AB6E8FD986` | `9E3952C769262FAB6A3E6992186B07702A27D8C43D57BF6FF058D4C2C1BFDEB3` | PASS | x64 Debug CPU diagnostic profiles passed |
| ARM64 | `E100C44063F72C04CD02F5198EB6878B770BCB8BE640429EC27DB6E7CA383952` | `7E86C8DF540B35378A268BEDFBB861822ADE6B5D7D33CE481F852D0585EC5C2B` | PASS | NOT_REQUIRED for this x64-only diagnostic move; no ARM64 runtime claim |

- Current-source x64 captures were produced with `Tests/run-kernel-regression.ps1 -CpuModels qemu64` and `Tests/run-kernel-regression.ps1 -CpuModels max`, and are retained under `%LOCALAPPDATA%\MyOSProj\KernelRegression`. Both passed all five CPU diagnostic markers, the overall diagnostic suite, and the regression harness:

| Profile | Capture | PASS/SKIP/FAIL | Result |
|---|---|---:|---|
| qemu64 | `20261212-180325-660-qemu64-5c125f80` | 124/5/0 | PASS |
| max | `20261212-180347-467-max-a3280747` | 128/1/0 | PASS |

- Both captures observed one processor. Runtime used QEMU TCG; this validates the existing single-CPU diagnostic path only and does not establish multi-CPU topology, SMP, or physical-hardware behavior. ARM64 Debug/Release builds passed, but ARM64 runtime and equivalent inventory/topology diagnostics were not part of this x64-only migration. P09 remains the follow-up for the shared inventory contract; P06 consumes that inventory for ARM64 SMP.
- `HEAD` remains `027b3204fc30a7fe07a91786a6b4c1143249ed49`; this migration and ledger update are uncommitted. No commit or push was made.

## KR03 checkpoint — exception and interrupt dispatch diagnostics

### Migration and verification

- Continued from `HEAD` `027b3204fc30a7fe07a91786a6b4c1143249ed49` with the prior CPU-inventory migration still uncommitted. Moved the existing classifier, reserved-vector, source-allocation/completion, and controlled-breakpoint diagnostics into `Diagnostics/ExceptionDispatchDiagnostics.cpp/.h`. Kernel retains both architecture-specific call sites, boot order, and suite aggregation; KTest retains shared result reporting only. The duplicate diagnostic implementations and obsolete KTest declarations were removed after the redirected-call validation passed.
- Preserved all diagnostic result names and harness markers. x64 retains its exception/syscall/scheduler/spurious-vector checks; ARM64 retains its core-owned timer PPI and GIC SPI 48 registration checks. The common source-allocation and completion-policy cases are shared. No production interrupt/exception handling, public kernel interface, `Kernel.h`, `KrnlMain`, I02 task status, boot order, or manifest parity gap changed.
- The pre-removal redirection stage passed x64 `max`/`qemu64` and ARM64 GICv2/GICv3 baseline/no-framebuffer captures. After removing the old copies, native MSBuild `Rebuild` passed for x64 Debug/Release and ARM64 Debug/Release, `run_build` passed, the regression harness self-test passed, and the same six runtime profiles passed again. Existing D9025, LNK4210 and Release LTCG notices remain; no compiler settings were changed.

| Architecture | Debug `Kernel.bin` SHA-256 | Release `Kernel.bin` SHA-256 | Build | Runtime result |
|---|---|---|---|---|
| x64 | `AE29D96C44A1C745676516FA288AE18AB6D0E2C6D0098733294657A4758A744C` | `CCA21A8AA8490DDF3557A580C99BC8F1B9387660BC1C3B915EA46116935F4025` | PASS | `max` and `qemu64` PASS |
| ARM64 | `8C54A690A949D521DFAE29DDDA57DE590B2AD9727120CBE1703F7CA71343E0B6` | `3FAC0FF862E66C87F6F72913F65639487551F3A99FE54C86840CB2B6860C9FF7` | PASS | GICv2/GICv3 baseline and no-framebuffer PASS |

| Post-removal profile | Capture | PASS/SKIP/FAIL | Result |
|---|---|---:|---|
| x64 `max` | `20261212-181913-347-max-3ccf0383` | 128/1/0 | PASS |
| x64 `qemu64` | `20261212-181928-393-qemu64-cce0a024` | 124/5/0 | PASS |
| ARM64 baseline GICv2 | `arm64-baseline-gicv2-20261212-181949-006-547bc00c` | 59/0/0 | PASS |
| ARM64 no-framebuffer GICv2 | `arm64-no-framebuffer-gicv2-20261212-181953-604-e0de934d` | 58/0/0 | PASS |
| ARM64 baseline GICv3 | `arm64-baseline-gicv3-20261212-181957-574-d066fbcf` | 59/0/0 | PASS |
| ARM64 no-framebuffer GICv3 | `arm64-no-framebuffer-gicv3-20261212-182001-580-f9f2834b` | 58/0/0 | PASS |

- Captures and serial logs are retained under `%LOCALAPPDATA%\MyOSProj\KernelRegression`. QEMU used TCG; no physical-hardware behavior is claimed. No new architecture disparity or follow-up task identifier was introduced, and no manifest task status was changed.
- `HEAD` remains `027b3204fc30a7fe07a91786a6b4c1143249ed49`; the CPU-inventory and exception/interrupt diagnostic migrations and this ledger entry are uncommitted. No commit or push was made.

## KR03 checkpoint — x64 syscall-safety diagnostics

### Migration and verification

- Continued from `HEAD` `027b3204fc30a7fe07a91786a6b4c1143249ed49` with the CPU-inventory and exception/interrupt migrations still uncommitted. Moved the x64 Debug syscall-entry and reserved-vector diagnostic into `Diagnostics/X64SyscallDiagnostics.cpp/.h`. Kernel retains the x64 suite call and aggregation; KTest retains shared result reporting. The duplicate Kernel/KTest implementations, handlers and obsolete KTest declaration were removed only after the redirected-call captures passed.
- Preserved the result text `[KTEST] user syscall entry remains disabled and vector 0x80 is reserved: PASS`. This is an x64-only diagnostic for the x64 syscall interrupt vector `0x80`; no ARM64 equivalent was previously invoked by the boot suite. ARM64 Debug/Release builds passed, but ARM64 runtime is NOT_APPLICABLE to this x64-only check; this checkpoint makes no claim about ARM64 SVC diagnostics and does not change any parity gap or manifest task status.
- Native MSBuild `Rebuild` passed for x64 Debug/Release and ARM64 Debug/Release; `run_build`, regression-harness self-tests and CRLF-aware diff checks passed. The syscall PASS marker appeared exactly once in both post-removal x64 serial captures. Existing D9025, LNK4210 and Release LTCG notices remain unchanged; no compiler settings or production syscall behavior changed.

| Architecture | Debug `Kernel.bin` SHA-256 | Release `Kernel.bin` SHA-256 | Build | Runtime scope |
|---|---|---|---|---|
| x64 | `89AAC94F63D3185956EA60D5E4B181FA49A561F164E1E1C01DED838126EE0DB9` | `10593DCCA21C052ED0D60F5D7870E0D4DED7E2B6756D419972858EF056B46245` | PASS | x64 `max` and `qemu64` PASS |
| ARM64 | `920824FB3D7ED137C7B65997FA12C547DA2ADC552A22322B447019B6AABD1C6D` | `886B4CEF04310B562482AEDC3FCF77BC1B1639DC004DF3DA89A429D314DECB48` | PASS | NOT_APPLICABLE — x64-only diagnostic |

| Post-removal profile | Capture | PASS/SKIP/FAIL | Result |
|---|---|---:|---|
| x64 `max` | `20261212-183948-566-max-d847c9df` | 128/1/0 | PASS |
| x64 `qemu64` | `20261212-184003-774-qemu64-7165d4cc` | 124/5/0 | PASS |

- The pre-removal redirected-call captures also passed: x64 `max` `20261212-183835-540-max-9cf54e37` (128/1/0) and `qemu64` `20261212-183850-889-qemu64-69629429` (124/5/0). All captures are retained under `%LOCALAPPDATA%\MyOSProj\KernelRegression`; QEMU used TCG, with no physical-hardware claim.
- No follow-up task identifier was added and no manifest task status changed. `HEAD` remains `027b3204fc30a7fe07a91786a6b4c1143249ed49`; these migrations and ledger entries are uncommitted. No commit or push was made.

## KR03 checkpoint — x64 cooperative context diagnostics

### Migration and verification

- Continued from clean `HEAD` `8dd5096d5a34c00d95b6763e6cba325bfac3f1a0`. Moved the x64 Debug cooperative-context diagnostic, its private x64 context records, stack and entry callback into `Diagnostics/X64CpuContextDiagnostics.cpp/.h`. Kernel retains the original boot-suite call position and result aggregation; only the diagnostic call is redirected. The unused KTest copy and its declaration were removed after the redirected-call captures passed. `KrnlMain`, production context-switch code, and `Kernel.h` were not changed.
- Preserved all four diagnostic results: overlapping stack rejection, cooperative x64 context initialization, dedicated-stack entry/yield, and caller resume/return. The module is guarded by `_DEBUG` and `KERNEL_ARCH_X64`; ARM64 context diagnostics and their call paths are unchanged. The moved diagnostic itself is NOT_APPLICABLE on ARM64. The independent ARM64 GICv3 baseline suite was also run against this worktree and passed.
- Native MSBuild `Rebuild` passed for x64 Debug/Release and ARM64 Debug/Release with `/p:SolutionDir=A:\Dev\Projects\MyOSProj\`. Visual Studio `run_build`, `Tests/run-kernel-regression.ps1 -SelfTest`, and `git diff --check` passed. Existing D9025, LNK4210 and Release LTCG notices remain; compiler settings were not changed.

| Architecture | Debug `Kernel.bin` SHA-256 | Release `Kernel.bin` SHA-256 | Build | Runtime scope |
|---|---|---|---|---|
| x64 | `DDE4E9AF6FEA47537BAD72973B6CB1162F445C96CA3034F2A1B1D635C81B7D1D` | `0E267B50307BDE0F8BD10A6B85D7B39AA8573B64631C010479AF0B474B3A9AA6` | PASS | x64 QEMU `max` and `qemu64` PASS |
| ARM64 | `FE8282C2552E8D6C4C8B63E85CC9D87B975559EC088315FF58EA962429137637` | `1CBE9E2218FA007ADC376C5087A46350E8FF954CE0E9AB846A2FA52DA30E41C6` | PASS | GICv3 baseline suite PASS; moved x64 diagnostic NOT_APPLICABLE |

| Capture stage | Profile | Capture | PASS/SKIP/FAIL | Result |
|---|---|---|---:|---|
| Pre-removal | x64 `max` | `20261212-185505-020-max-31f71df6` | 128/1/0 | PASS |
| Pre-removal | x64 `qemu64` | `20261212-185520-212-qemu64-728a509e` | 124/5/0 | PASS |
| Post-removal | x64 `max` | `20261212-185625-137-max-b92766fd` | 128/1/0 | PASS |
| Post-removal | x64 `qemu64` | `20261212-185640-356-qemu64-5a993508` | 124/5/0 | PASS |
| Post-removal | ARM64 GICv3 baseline | `arm64-baseline-gicv3-20261212-190221-857-34ae223e` | 59/0/0 | PASS |

- Each pre-removal and post-removal x64 capture contained the four context PASS markers and `[KTEST] CPU context diagnostics: PASS` exactly once; the overall x64 suite marker also appeared exactly once. QEMU used TCG and the default single-CPU setup; these results do not establish SMP or physical-hardware behavior. Captures are retained under `%LOCALAPPDATA%\MyOSProj\KernelRegression`.
- The ARM64 capture used QemuRunner with `virt,gic-version=3`, Cortex-A710, TCG, and one CPU. It was sourced from revision `8dd5096d5a34c00d95b6763e6cba325bfac3f1a0`, with source diff SHA-256 `F115214B6B8897CA62551FB405313C5B3270BAC91BEB2D1A3E25FBE2FB9FE03E`; the captured `SYS\Kernel.bin` was 571,904 bytes with SHA-256 `FE8282C2552E8D6C4C8B63E85CC9D87B975559EC088315FF58EA962429137637`. The ARM64 suspend/resume and context/thread coverage markers and suite marker each appeared once.
- No task-manifest status or parity gap changed and no follow-up task identifier was added. This migration remains uncommitted at `HEAD` `8dd5096d5a34c00d95b6763e6cba325bfac3f1a0`; no commit or push was made.

## KR03 checkpoint — x64 IRQ-state diagnostics

### Migration and verification

- Continued at `HEAD` `8dd5096d5a34c00d95b6763e6cba325bfac3f1a0`, with the preceding context-diagnostic migration still uncommitted. Moved the x64 Debug IRQ-safe handler-registry checks and their private interrupt-state helper/handler into `Diagnostics/X64IrqSpinLockDiagnostics.cpp/.h`. Kernel retains the call position and suite aggregation. The Kernel and KTest copies were removed only after redirected-call captures passed; no interrupt-dispatcher or spin-lock production behavior changed.
- Preserved the tests for restoring the original interrupt state after handler registration/dispatch and for remaining disabled inside an outer disabled scope. The diagnostic uses x64 RFLAGS.IF (bit 9) and diagnostic vector `0xF2`; it is x64-only, guarded by `_DEBUG` and `KERNEL_ARCH_X64`. ARM64 interrupt/context implementations and their call paths are unchanged. ARM64 builds passed; runtime is NOT_APPLICABLE to this x64-only diagnostic.
- Native MSBuild `Rebuild` passed for x64 Debug/Release and ARM64 Debug/Release with `/p:SolutionDir=A:\Dev\Projects\MyOSProj\`. Visual Studio `run_build`, regression-harness self-tests and `git diff --check` passed. Existing D9025, LNK4210 and Release LTCG notices remain; compiler settings were not changed.

| Architecture | Debug `Kernel.bin` SHA-256 | Release `Kernel.bin` SHA-256 | Build | Runtime scope |
|---|---|---|---|---|
| x64 | `928E790DEFDBE0966F0658376E5F79687F5D1A7CA4F04D5DBF342D5C3642D0A9` | `B70A8FC8B601865E8D64EB90BE946D2CA4ACD07104A17132DCD5EE45C57FC5B5` | PASS | x64 QEMU `max` and `qemu64` PASS |
| ARM64 | `803C4D7AF70069B37E7593B4E66CDA76A65A011D439B87D419FB101C6353FFCB` | `2D1DA23116DE1E911503CC14DD28A99155C8612A197246AD85E70A0F48693E9D` | PASS | GICv3 baseline full suite PASS; this x64 diagnostic NOT_APPLICABLE |

| Capture stage | Profile | Capture | PASS/SKIP/FAIL | Result |
|---|---|---|---:|---|
| Before redirect | x64 `max` | `20261212-190342-921-max-f08faef0` | 128/1/0 | PASS |
| Before redirect | x64 `qemu64` | `20261212-190400-745-qemu64-9b91568b` | 124/5/0 | PASS |
| Redirected, duplicates retained | x64 `max` | `20261212-190506-798-max-1bc62187` | 128/1/0 | PASS |
| Redirected, duplicates retained | x64 `qemu64` | `20261212-190522-007-qemu64-0ad454f2` | 124/5/0 | PASS |
| Post-removal | x64 `max` | `20261212-190622-983-max-4a3c5c48` | 128/1/0 | PASS |
| Post-removal | x64 `qemu64` | `20261212-190638-232-qemu64-aa0383c7` | 124/5/0 | PASS |
| Post-removal | ARM64 GICv3 baseline | `arm64-baseline-gicv3-20261212-190757-867-57f3dc65` | 59/0/0 | PASS |

- Both IRQ result markers, `[KTEST] IRQ spin-lock diagnostics: PASS`, and the overall x64 suite marker appeared exactly once in each redirected and post-removal capture. QEMU used TCG with its default single-CPU setup; these results do not establish SMP or physical-hardware behavior. Captures are retained under `%LOCALAPPDATA%\MyOSProj\KernelRegression`.
- The final ARM64 GICv3 baseline used QemuRunner with Cortex-A710, TCG, and one CPU. It was sourced from revision `8dd5096d5a34c00d95b6763e6cba325bfac3f1a0`, source diff SHA-256 `F02ED6E4A82CA56F4AD784EE5922A7C2882BF61A72C24CA26C7F6284BDCA952E`, and `SYS\Kernel.bin` SHA-256 `803C4D7AF70069B37E7593B4E66CDA76A65A011D439B87D419FB101C6353FFCB`. The ARM64 context suspend/resume, context/thread coverage, suite and persistent-execution markers each appeared once.
- No task-manifest status or parity gap changed and no follow-up task identifier was added. The context and IRQ diagnostic migrations remain uncommitted at `HEAD` `8dd5096d5a34c00d95b6763e6cba325bfac3f1a0`; no commit or push was made.

## KR03 checkpoint — x64 local timer diagnostics

### Migration and verification

- Continued from `HEAD` `ecc568750485a7389c1ec7f04f91341c7a94f67b`, which contains the preceding context and IRQ diagnostic extractions. Moved the active x64 Debug local APIC timer and atomic enable-and-wait checks into `Diagnostics/X64LocalTimerDiagnostics.cpp/.h`. Kernel retains the boot-suite call position and result aggregation; the module reports the interrupt-wait result through the existing output flag. Removed the old Kernel implementation and the unused duplicate KTest helper only after redirected-call captures passed. No timer subsystem or `KrnlMain` behavior changed.
- The diagnostic is x64-only and guarded by `_DEBUG` and `KERNEL_ARCH_X64`; ARM64's local-timer PPI and timer-preemption diagnostics remain unchanged. The x64-specific check is NOT_APPLICABLE on ARM64, while an ARM64 GICv3 baseline suite passed against the final source.
- Native Visual Studio 18 Insiders MSBuild 18.14.0 `Rebuild` passed for x64 Debug/Release and ARM64 Debug/Release with `/p:SolutionDir=A:\Dev\Projects\MyOSProj\`. Visual Studio `run_build`, regression-harness self-tests and `git diff --check` passed. Build warning counts were 13, 6, 12 and 2 respectively; all four builds reported zero errors.

| Architecture | Debug `Kernel.bin` SHA-256 | Release `Kernel.bin` SHA-256 | Build | Runtime scope |
|---|---|---|---|---|
| x64 | `AE2F0546593DFA03A3284C3FA1AE149B98B0975A4AE21CB417A57DBFF56F96FB` | `518D56B9AB4A2CFB32887A27A513C9A1B36D1047AE3A705C51EF77013AAFF266` | PASS | QEMU `max` and `qemu64` PASS |
| ARM64 | `C35169B50BB5688E937641B28AFC578B19227A7E29D6A6A76FF2C5145C50BE81` | `9849303F6F4CB73336B89F023ED5DA941ED360F1EFE7903AAEE28B0DB505DC87` | PASS | GICv3 baseline suite PASS; x64-specific diagnostic NOT_APPLICABLE |

| Capture stage | Profile | Capture | PASS/SKIP/FAIL | Result |
|---|---|---|---:|---|
| Before redirect | x64 `max` | `20261212-192023-361-max-15fa857d` | 128/1/0 | PASS |
| Before redirect | x64 `qemu64` | `20261212-192046-467-qemu64-8d152af0` | 124/5/0 | PASS |
| Redirected, duplicates retained | x64 `max` | `20261212-192616-825-max-a54b53dd` | 128/1/0 | PASS |
| Redirected, duplicates retained | x64 `qemu64` | `20261212-192634-862-qemu64-40412844` | 124/5/0 | PASS |
| Post-removal | x64 `max` | `20261212-192831-882-max-4f8137a6` | 128/1/0 | PASS |
| Post-removal | x64 `qemu64` | `20261212-192847-071-qemu64-6ad7a9f9` | 124/5/0 | PASS |
| Post-removal | ARM64 GICv3 baseline | `arm64-baseline-gicv3-20261212-192907-157-d6ec1f61` | 59/0/0 | PASS |

- Both x64 timer result markers, `[KTEST] local timer diagnostics: PASS`, the architecture suite marker and persistent-execution marker appeared exactly once in each redirected and post-removal capture. The final ARM64 capture contained the ARM64 suite, context/thread coverage and persistent-execution markers. QEMU used TCG with one CPU; no SMP or physical-hardware behavior is claimed. Captures are retained under `%LOCALAPPDATA%\MyOSProj\KernelRegression`.
- The final ARM64 baseline used QemuRunner with `virt,gic-version=3`, Cortex-A710, TCG and one CPU. It was sourced from revision `ecc568750485a7389c1ec7f04f91341c7a94f67b`, source diff SHA-256 `521F781FD0F602D3B395779BF77CBCC7EF6121004DE1F539C73DBFBF89659ADD`, and `SYS\Kernel.bin` SHA-256 `C35169B50BB5688E937641B28AFC578B19227A7E29D6A6A76FF2C5145C50BE81`.
- No task-manifest status or parity gap changed and no follow-up task identifier was added. This extraction remains uncommitted; no commit or push was made.

## KR03 checkpoint — shared serial receive diagnostics

### Migration and verification

- Continued from `HEAD` `ecc568750485a7389c1ec7f04f91341c7a94f67b`. Moved the shared x64/ARM64 serial polling receive, empty-buffer, invalid-input and capability checks into `Diagnostics/SerialReceiveDiagnostics.cpp/.h`. Both architecture call sites retain their original boot order and suite aggregation. The Kernel implementation and unused KTest copy/declaration were removed only after redirected-call captures passed; the now-unused serial header dependency was also removed from `KTest.h`. No serial driver behavior changed.
- Preserved the common result marker and the architecture-specific conditional SKIPs (`COM1 unavailable` and `PL011 unavailable`). The shared implementation uses `KernelSerial` APIs and KTest reporting; no backend behavior or permission was altered.
- Native Visual Studio 18 Insiders MSBuild 18.14.0 `Rebuild` passed for x64 Debug/Release and ARM64 Debug/Release with `/p:SolutionDir=A:\Dev\Projects\MyOSProj\`. Visual Studio `run_build` passed; every matrix build reported zero errors. Existing D9025, LNK4210 and Release LTCG warnings remain.

| Architecture | Debug `Kernel.bin` SHA-256 | Release `Kernel.bin` SHA-256 | Build | Runtime scope |
|---|---|---|---|---|
| x64 | `B2FCF29DF1D93CC9FF87EB73F4D98378CA536E3EC8A2B389461B3BC87B6B13A6` | `C70F7CDC05DD6991957F39B1E39CF9817C3FF67E12DD1318FC70D6C517933CD0` | PASS | QEMU `max` and `qemu64` PASS |
| ARM64 | `4AEE80D6EE106C41CEF515E2E2554B9F887348B93C619D49E83953121DFDF219` | `28B0824BF692E0863436AA1F6461E2CCB89D4D9AF359F06E107E21A4CE731F3E` | PASS | GICv2 and GICv3 baseline PASS |

| Capture stage | Profile | Capture | PASS/SKIP/FAIL | Result |
|---|---|---|---:|---|
| Before redirect | x64 `max` | `20261212-192831-882-max-4f8137a6` | 128/1/0 | PASS |
| Before redirect | x64 `qemu64` | `20261212-192847-071-qemu64-6ad7a9f9` | 124/5/0 | PASS |
| Before redirect | ARM64 GICv3 baseline | `arm64-baseline-gicv3-20261212-192907-157-d6ec1f61` | 59/0/0 | PASS |
| Redirected, duplicates retained | x64 `max` | `20261212-193913-832-max-9a097221` | 128/1/0 | PASS |
| Redirected, duplicates retained | x64 `qemu64` | `20261212-193928-988-qemu64-5351813e` | 124/5/0 | PASS |
| Redirected, duplicates retained | ARM64 GICv2 baseline | `arm64-baseline-gicv2-20261212-193950-716-7d50ce60` | 59/0/0 | PASS |
| Redirected, duplicates retained | ARM64 GICv3 baseline | `arm64-baseline-gicv3-20261212-193958-350-e83b6312` | 59/0/0 | PASS |
| Post-removal | x64 `max` | `20261212-194054-343-max-cc8480eb` | 128/1/0 | PASS |
| Post-removal | x64 `qemu64` | `20261212-194109-733-qemu64-5ce228a7` | 124/5/0 | PASS |
| Post-removal | ARM64 GICv2 baseline | `arm64-baseline-gicv2-20261212-194130-503-233241dc` | 59/0/0 | PASS |
| Post-removal | ARM64 GICv3 baseline | `arm64-baseline-gicv3-20261212-194138-165-f296bf4f` | 59/0/0 | PASS |

- The serial receive result marker and each architecture's suite/persistent-execution markers appeared exactly once in all listed captures. QEMU used TCG with one CPU; no SMP or physical-hardware behavior is claimed. Captures are retained under `%LOCALAPPDATA%\MyOSProj\KernelRegression`.
- The final ARM64 GICv3 baseline used QemuRunner with Cortex-A710, TCG and one CPU. It was sourced from revision `ecc568750485a7389c1ec7f04f91341c7a94f67b`, source diff SHA-256 `6D83BBB9568CC6855E159259C247A11C56F04CADFA8FB62A330F233CAE06680D`, and `SYS\Kernel.bin` SHA-256 `4AEE80D6EE106C41CEF515E2E2554B9F887348B93C619D49E83953121DFDF219`.
- No task-manifest status or parity gap changed and no follow-up task identifier was added. This extraction remains uncommitted; no commit or push was made.

## KR03 checkpoint — shared timed-wait diagnostics

### Migration and verification

- Continued from `HEAD` `ecc568750485a7389c1ec7f04f91341c7a94f67b`. Redirected the x64 and ARM64 boot-suite call sites to the existing `Kernel::System::KTest::RunTimedWaitDiagnostics` implementation. After redirected captures passed, removed the duplicate Kernel-local timed-wait fixtures and implementation. Kernel retains the original invocation order and `g_timedWaitDiagnosticsPassed` aggregation. No production clock, timer, or thread-manager behavior changed.
- Preserved all eight shared S02 diagnostic checks: deadline conversion/overflow, zero-duration and unavailable clock/timer status, block-to-switch wake boundary, early signal, timeout-boundary ordering, cancellation/double-wake, masked-interrupt expiry, and clock-loss wake. All eight markers appeared exactly once in every before-redirect, redirected-with-duplicates, and post-removal capture on both primary architectures.
- Native Visual Studio 18 Insiders MSBuild `Rebuild` passed for x64 Debug/Release and ARM64 Debug/Release with `/p:SolutionDir=A:\Dev\Projects\MyOSProj\`. Visual Studio `run_build`, `git diff --check`, and `Tests/run-kernel-regression.ps1 -SelfTest` passed. Existing D9025, LNK4210, and Release LTCG warnings remain.

| Architecture | Debug `Kernel.bin` SHA-256 | Release `Kernel.bin` SHA-256 | Build | Runtime scope |
|---|---|---|---|---|
| x64 | `439C8290FA5B572CBA679BFDFE8755329764AADB303E82CA6F6EB8C4BC5FE104` | `BFE88F7AA97D823C1ED00EEF644F66C6DC11FC20F073C853C9761788B7D65B40` | PASS | QEMU `max` and `qemu64` PASS |
| ARM64 | `51DD9B152533603C0D080F26434FC0D8B9ED417F41B9D8495448D7242EF845DD` | `E639F7988390895919A9929DCB3043E5FC43A5760E876EA64A65F719819E2D39` | PASS | QemuRunner GICv2 and GICv3 baseline PASS |

| Capture stage | Profile | Capture | PASS/SKIP/FAIL | Result |
|---|---|---|---:|---|
| Before redirect | x64 `max` | `20261212-194054-343-max-cc8480eb` | 128/1/0 | PASS |
| Before redirect | x64 `qemu64` | `20261212-194109-733-qemu64-5ce228a7` | 124/5/0 | PASS |
| Before redirect | ARM64 GICv2 baseline | `arm64-baseline-gicv2-20261212-194130-503-233241dc` | 59/0/0 | PASS |
| Before redirect | ARM64 GICv3 baseline | `arm64-baseline-gicv3-20261212-194138-165-f296bf4f` | 59/0/0 | PASS |
| Redirected, duplicates retained | x64 `max` | `20261212-194359-365-max-f4b6ea12` | 128/1/0 | PASS |
| Redirected, duplicates retained | x64 `qemu64` | `20261212-194414-399-qemu64-882a745f` | 124/5/0 | PASS |
| Redirected, duplicates retained | ARM64 GICv2 baseline | `arm64-baseline-gicv2-20261212-194437-194-4b42132d` | 59/0/0 | PASS |
| Redirected, duplicates retained | ARM64 GICv3 baseline | `arm64-baseline-gicv3-20261212-194441-991-d16a3642` | 59/0/0 | PASS |
| Post-removal | x64 `max` | `20261212-200137-147-max-072b7f2c` | 128/1/0 | PASS |
| Post-removal | x64 `qemu64` | `20261212-200152-365-qemu64-b384d1fc` | 124/5/0 | PASS |
| Post-removal | ARM64 GICv2 baseline | `arm64-baseline-gicv2-20261212-200215-418-78280076` | 59/0/0 | PASS |
| Post-removal | ARM64 GICv3 baseline | `arm64-baseline-gicv3-20261212-200223-008-f120f648` | 59/0/0 | PASS |

- Runtime used QEMU TCG with one CPU; no SMP or physical-hardware behavior is claimed. ARM64 used the existing Visual Studio QemuRunner workflow with Cortex-A710. S02 remains `VERIFIED` as shared x64/ARM64 functionality; this diagnostic-ownership change adds no parity gap or follow-up task. The migration remains uncommitted; no commit or push was made.

## KR03 checkpoint — ThreadManager and ARM64 diagnostics

### Migration and verification

- Continued from `HEAD` `ecc568750485a7389c1ec7f04f91341c7a94f67b`. Consolidated the x64/ARM64 ThreadManager diagnostic ownership in KTest while retaining its x64-only extended-state result, failure details, capacity progress reporting, result aggregation and scheduler-success-gated cleanup.
- Redirected the ARM64 context suspend/resume and virtual-memory boot diagnostics to KTest, preserving invocation order and aggregate results. The virtual-memory diagnostic continues to include its kernel-range reservation and user-memory range checks.
- Redirected ARM64 cooperative-thread lifecycle and timer-preemption diagnostics to KTest. Removed the Kernel-local duplicates only after the redirected-with-duplicates ARM64 GICv2 and GICv3 baseline captures passed. The timer diagnostic retains the original timer-availability gate. Production scheduler, context-switch, timer and virtual-memory implementations were not changed.
- The final ARM64 GICv2 and GICv3 captures contain the scheduler-stack, failure rollback, guarded-thread-stack, cooperative-thread, timer-preemption, context/thread-coverage, suite and persistent-execution PASS markers exactly once. The final x64 `max` and `qemu64` captures contain all required x64 extended-state markers, suite and persistent-execution markers exactly once.
- Native Visual Studio 18 Insiders MSBuild 18.14 `Rebuild` passed for all four configurations. `Tests/run-kernel-regression.ps1 -SelfTest` passed, and `git diff --check` passed.

| Architecture | Debug `Kernel.bin` SHA-256 | Release `Kernel.bin` SHA-256 | Build |
|---|---|---|---|
| x64 | `891C88285CED7C1F98B597A6C0DFD981B7EF9BF785D622BC835EB080A5DC05B1` | `920869F83BE0801DC34CC40F193D51E6C0DF3427219760004FB9519455EA30BE` | PASS |
| ARM64 | `169788862412C22318F6E982402E7EEA98D687E8F34E9588CB48E4B8B36FFEDD` | `894C490BAAC58C7FC73492D79A1BD701F18F9AAC28D26C4FF6944D38B7872C61` | PASS |

| Capture stage | Profile | Capture | PASS/SKIP/FAIL | Result |
|---|---|---|---:|---|
| Redirected, duplicates retained | ARM64 GICv2 baseline | `arm64-baseline-gicv2-20261212-201220-987-a1ca4825` | 59/0/0 | PASS |
| Redirected, duplicates retained | ARM64 GICv3 baseline | `arm64-baseline-gicv3-20261212-201225-940-a1eb4b67` | 59/0/0 | PASS |
| Post-removal | ARM64 GICv2 baseline | `arm64-baseline-gicv2-20261212-201351-838-1b58df98` | 59/0/0 | PASS |
| Post-removal | ARM64 GICv3 baseline | `arm64-baseline-gicv3-20261212-201356-850-2dd34a30` | 59/0/0 | PASS |
| Final source | x64 `max` | `20261212-201441-316-max-435f06d7` | 128/1/0 | PASS |
| Final source | x64 `qemu64` | `20261212-201456-556-qemu64-4d250877` | 124/5/0 | PASS |

- Existing build warnings remain: x64 D9025 (`/sdl` overridden by `/GS-`), LNK4210 (`.CRT` section), and Release LTCG notices. No warning suppression or security-setting change was made.
- ARM64 validation used the existing QemuRunner GICv2/GICv3 profiles; x64 used QEMU `max` and `qemu64`. QEMU used TCG with one CPU, so these captures do not establish SMP or physical-hardware behavior. The x64 conditional feature SKIPs are reported by the harness as unsupported; no unsupported feature is treated as PASS.
- Both primary architectures passed their applicable current-source build and runtime checks. No task-manifest status or parity gap changed, and no follow-up task identifier was added. This extraction remains uncommitted; no commit or push was made.

## KR03 checkpoint — address-space and async-preemption diagnostics

### Migration and verification

- Continued at `HEAD` `ecc568750485a7389c1ec7f04f91341c7a94f67b`, with the prior KR03 changes still uncommitted. Removed the Kernel-local range-reservation, user-memory, ARM64 virtual-memory, and x64 address-space diagnostic bodies after their KTest implementations were active and runtime captures passed. `KrnlMain` retains the KTest invocation order and result aggregation; no production memory-manager behavior changed.
- Moved the active x64 async-preemption fixtures and runner from `Kernel.cpp` to KTest. Preserved the assembly-backed register/stack test and its layout assertions, timer-preemption checks, asynchronous extended-state diagnostics, deferred-reschedule test, execution-context/accounting checks, failure details, and result markers. Kernel retains the call position and writes the returned result into `g_asyncPreemptionDiagnosticsPassed` for the existing suite aggregation.
- The async register diagnostic is x64-only because it uses the x64 assembly ABI and `ReadCpuFlagsX64`. ARM64's existing timer-preemption and exception-frame FP/SIMD diagnostics remain active; no ARM64 code or behavior was changed and no parity gap or manifest status was updated.
- Native Visual Studio MSBuild `Rebuild` passed for x64 Debug/Release and ARM64 Debug/Release. The final `Kernel.bin` SHA-256 values are:

| Architecture | Debug `Kernel.bin` SHA-256 | Release `Kernel.bin` SHA-256 | Build |
|---|---|---|---|
| x64 | `964EBF97E79F3F10ED412FD0976FF4A5B5C76BAA282CF348AA9ED7FE28143ACE` | `408BD072B1E715957E6DEA900F38446854D80D8016ADE766552570736D98B0E2` | PASS |
| ARM64 | `1F972D7FBD772C5D2F265552782F9E0BD7BECC36AF3FAC2B303B54B9290DCE79` | `2F855529B7453333F467E37A34F29D7713E0CA870FFB92D70F48A5DEA27CC78A` | PASS |

| Architecture/profile | Capture | PASS/SKIP/FAIL | Result |
|---|---|---:|---|
| x64 QEMU `max` | `20261212-202726-536-max-c99073bc` | 130/1/0 | PASS |
| x64 QEMU `qemu64` | `20261212-202742-396-qemu64-d5ab4586` | 126/5/0 | PASS |
| ARM64 QemuRunner GICv2 | `arm64-baseline-gicv2-20261212-202759-437-cb1b20ee` | 59/0/0 | PASS |
| ARM64 QemuRunner GICv3 | `arm64-baseline-gicv3-20261212-202804-278-e9c8159b` | 59/0/0 | PASS |

- All four runtime profiles passed the regression harness. The x64 captures passed the async-preemption, address-space, suite, and persistent-worker requirements; both ARM64 captures passed the virtual-memory, timer-preemption, context/thread, suite, and persistent-worker requirements. `Tests/run-kernel-regression.ps1 -SelfTest`, Visual Studio `run_build`, and `git diff --check` passed after the code and documentation changes.
- QEMU/QemuRunner used TCG with one CPU. These results do not establish SMP or physical-hardware behavior. Existing D9025 (`/sdl` overridden by `/GS-`), LNK4210 (`.CRT` section), and Release LTCG notices remain; compiler settings and warning policy were not changed.
- No task-manifest status, parity gap, or follow-up task identifier changed. The migration remains uncommitted at the same `HEAD`; no commit or push was made.
