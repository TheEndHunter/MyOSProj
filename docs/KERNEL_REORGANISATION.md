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
| `Tests/run-kernel-regression.ps1` | 54,041 | 966 | `37DB9C67CADF8C9560C4DBF4C67EB9BF8077C1CE16EB577EE1BA95FAE7817EF8E` |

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
| x64 | `461F481655F6A4B8F730233279A2AA790A7698FC71881A03A2349876836F759C` | `D58D002758D48C1BBE2E039A1CDF24679DA43F9CB4FE58FA00B3399CCA5F1595` |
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

- `HEAD` remains `88960d38b7c7071af40221f2ed17c4ad5a49b833`; the filesystem migration and this ledger update are uncommitted. Current changed files include both diagnostics modules/headers, `Kernel.cpp`, `KTest.cpp`, `KTest.h`, `Kernel.vcxproj` and this ledger. `Kernel.h` and `Tests/run-kernel-regression.ps1` remain unchanged.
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
- qemu64's five expected SKIPs are XSAVE using the FXSAVE fallback, interrupt-handler AVX, fresh-thread AVX, asynchronous AVX, and invariant-TSC validation using the reliable HPET source. max's single expected SKIP is invariant-TSC validation using HPET. Both profiles had zero unexpected skips. Runtime used QEMU TCG/q35 with one virtual CPU; no physical-hardware or SMP claim is made.

### Architecture status and checkpoint

- x64: implementation, Debug/Release builds, and required repeated runtime validation PASS. x87/SSE/XSAVE and optional AVX remain x64-specific; feature gating and FXSAVE fallback behavior are unchanged.
- ARM64: build compatibility PASS in Debug/Release; runtime NOT_REQUIRED by S11. Existing ARM64 exception/context diagnostics remain unchanged and outside this x64-only migration.
- No new follow-up task identifier is assigned; the manifest has no formal KR task IDs and S11 remains `VERIFIED`. This checkpoint does not change task-manifest status.
- `HEAD` remains `88960d38b7c7071af40221f2ed17c4ad5a49b833`; the extended-state migration and ledger update are uncommitted. No commit or push was made.

## KR03 checkpoint — x64 CPU inventory diagnostics

### Migration and verification

- The checkpoint started from clean `HEAD` `027b3204fc30a7fe07a91786a6b4c1143249ed49`, newer than the prior checkpoint's recorded HEAD. Inspection of the intervening commit confirmed it recorded the filesystem, freestanding-runtime and extended-state migrations; it did not move or replace the CPU inventory diagnostics.
- Moved the existing x64 Debug CPU inventory, BSP identity/GS-local-state, per-CPU GDT/TSS isolation, record uniqueness/lifecycle and invalid-query checks into `Diagnostics/X64CpuDiagnostics.cpp/.h`. Kernel retains CPU-manager initialization, per-CPU descriptor setup, the original invocation point, and suite aggregation. Existing result names and inventory count output are preserved. No production CPU code, public kernel interface, `Kernel.h`, `KrnlMain`, ARM64 diagnostic, or boot order changed.
- This is a diagnostic ownership change only; it does not implement or verify P01, P09 or P06. P01 remains `VERIFICATION_REQUIRED` with x64 implementation `PARTIAL`; its prerequisites are I02 `VERIFIED` and S05 `VERIFICATION_REQUIRED`. P09 remains `VERIFICATION_REQUIRED` with both architectures `NOT_ASSESSED`; its document is proposed and requires equivalent x64/ARM64 inventory diagnostics. P06 remains `VERIFICATION_REQUIRED`, with ARM64 `NOT_ASSESSED`. No manifest status or parity gap was changed.
- Native MSBuild `Rebuild` passed for x64 Debug/Release and ARM64 Debug/Release. The passing invocation used `VsDevCmd.bat -arch=<x64|arm64> -host_arch=x64`, then `MSBuild.exe Kernel\Kernel.vcxproj /t:Rebuild /p:SolutionDir=A:\Dev\Projects\MyOSProj\ /p:Configuration=<Debug|Release> /p:Platform=<x64|ARM64> /m /nologo /v:minimal`; all four configuration/platform combinations were built. The first direct-project invocation lacked `SolutionDir` and failed resolving existing `LibCommon` headers. Compilation then exposed and corrected the new API's `BootInformation` namespace qualification before the final matrix passed. `Tests/run-kernel-regression.ps1 -SelfTest` passed.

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
- Native MSBuild `Rebuild` passed for x64 Debug/Release and ARM64 Debug/Release; `run_build`, regression-harness self-tests and CRLF-aware diff checks passed. The syscall PASS marker appeared exactly once in both post-removal x64 serial captures. Existing D9025, LNK4210 and Release LTCG notices remain unchanged; no compiler settings were changed.

| Architecture | Debug `Kernel.bin` SHA-256 | Release `Kernel.bin` SHA-256 | Build | Runtime scope |
|---|---|---|---|---|
| x64 | `89AAC94F63D3185956EA60D5E4B181FA49A561F164E1E1C01DED838126EE0DB9` | `10593DCCA21C052ED0D60F5D7870E0D4DED7E2B6756D419972858EF056B46245` | PASS | x64 `max` and `qemu64` PASS |
| ARM64 | `920824FB3D7ED137C7B65997FA12C547DA2ADC552A22322B447019B6ABD1C6D` | `886B4CEF04310B562482AEDC3FCF77BC1B1639DC004DF3DA89A429D314DECB48` | PASS | NOT_APPLICABLE — x64-only diagnostic |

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
- Native MSBuild `Rebuild` passed for x64 Debug/Release and ARM64 Debug/Release with `/p:SolutionDir=A:\Dev\Projects\MyOSProj\`. Visual Studio `run_build`, `Tests/run-kernel-regression.ps1 -SelfTest`, and `git diff --check` passed. Existing D9025, LNK4210 and Release LTCG warnings are as recorded above; the code change did not adjust compiler security settings.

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
- The ARM64 capture used QemuRunner with `virt,gic-version=3`, Cortex-A710, TCG, and one CPU. It was sourced from revision `8dd5096d5a34c00d95b6763e6cba325bfac3f1a0`, with source diff SHA-256 `F115214B6B8897CA62551FB405313C5B3270BAC91BEB2D1A3E25FBE2FB9FE03E`; the captured `SYS\Kernel.bin` was 571,904 bytes with SHA-256 `FE8282C2552E8D6C4C8B63E85CC9D87B975559EC088315FF58EA962429137637`. The ARM64 suspend/resume and context/thread coverage markers and suite marker each passed once.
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

## KR17 checkpoint — remove verified orphan diagnostics

### Review and changes

- Continued from `HEAD` `3d73b265788cabb203db1815e53548633f552280`, with a clean initial worktree. Reviewed each listed Kernel.cpp candidate, its Debug/architecture guards, associated fixture state, and repository-wide references. The candidate functions and callback fixtures had no caller, registration site, or function-pointer consumer outside their own unused diagnostic groups. The legacy `RunContextSwitchTest` copies in Kernel.cpp and KTest.cpp also had no consumers.
- Removed the unused Kernel.cpp scheduler-stack duplicate, guarded-stack overlap helper, timed-wait/timer/join fixture groups, and legacy context-switch test/helpers. Removed the unused KTest context-switch copy and declaration. Retained the active scheduler-stack diagnostics in KTest.cpp, their ThreadManager and ARM64 cooperative-thread call sites, the active KTest timed-wait and thread-join coverage, `HasSupervisorWritableNxKernelStack`, all guarded-entry-stack initialization helpers, early reporting, storage helpers, and production initialization. No production boot call or order, public kernel interface, assembly contract, or active diagnostic was changed.
- The retired generic context test emitted no marker in the baseline and its declaration had no caller. Active x64 context entry/yield/resume checks remain in `X64CpuContextDiagnostics.cpp`; ARM64 suspend/resume and cooperative-thread coverage remains in KTest. Kernel.h is byte-for-byte unchanged (SHA-256 `B46DFBAAA4710CA74880FC1DB4B1EE28DFFDC51358F56A5F927C1F0B781F03CF`).
- The first x64 Debug rebuild detected an unmatched x64 Debug guard after removing a fixture block. The guard was restored immediately; the corrected x64 Debug rebuild and the remaining three configuration rebuilds passed. This transient compile failure did not produce or run an image.

### Verification

- Native MSBuild `Rebuild` passed for Debug/Release x64 and Debug/Release ARM64. Existing D9025 (`/sdl` overridden by `/GS-`), LNK4210 (`.CRT` section), and Release LTCG notices remain; no compiler or linker settings changed. `Tests/run-kernel-regression.ps1 -SelfTest` passed.
- Fresh runtime profiles passed: x64 `max` 130 PASS / 1 expected unsupported SKIP / 0 FAIL; x64 `qemu64` 126/5/0; ARM64 GICv2 59/0/0; ARM64 GICv3 59/0/0. For each profile, the ordered `[KTEST]` result-line sequence exactly matched the corresponding KR16 baseline capture (132 lines for each x64 profile; 60 for each ARM64 profile).

| Profile | Capture | PASS/SKIP/FAIL | Result |
|---|---|---:|---|
| x64 `max` | `20261212-205354-991-max-779bc166` | 130/1/0 | PASS |
| x64 `qemu64` | `20261212-205413-057-qemu64-ac44a677` | 126/5/0 | PASS |
| ARM64 GICv2 | `arm64-baseline-gicv2-20261212-205428-504-a45ee40e` | 59/0/0 | PASS |
| ARM64 GICv3 | `arm64-baseline-gicv3-20261212-205435-793-60e3eeab` | 59/0/0 | PASS |

- Build-image SHA-256: x64 Debug `8526F4C1B2A593C8CEF2C28D6F5913551E34A97FBCD9D8AB99DD4A5834A7D444`; x64 Release `0D8F6344ABB5E12D1F1DB18A866FE4D151DB31A8F1CE6EBED4F9B17A55D5EA28`; ARM64 Debug `147031428F4BCF533A0BE7ED616681255D73BF77702B37ACCF88EF9136ACC8EF`; ARM64 Release `E357EDD0D45A5910F6567B95FFFC37BC84ABA711337F3FC963966618006691E0`.
- QEMU/QemuRunner used TCG with one CPU. These results do not establish SMP or physical-hardware behavior. No parity status or manifest task status changed; KR18A is the next planned migration. No commit or push was made.

## KR18A checkpoint — scheduler-stack diagnostic module

### Migration

- Moved the active scheduler-stack allocation rollback and ownership checks from KTest.cpp to `Kernel/Diagnostics/SchedulerStackDiagnostics.cpp/.h` under `Kernel::System::Diagnostics`. The diagnostic predicates, scheduler allocation fault injection/recovery sequence, guard geometry, stack alignment/bounds, execution-context reference count, permission/guard state, release-after-return check, detailed failure output, marker text, and return values are preserved.
- Updated both `RunThreadManagerDiagnostics` and the existing ARM64 cooperative-thread diagnostic to call the common module. The tests continue to execute at their prior logical positions on x64 and ARM64; no new ARM64 boot invocation or production ThreadManager change was made. Kept the shared implementation available under `_DEBUG` without architecture restriction to preserve possible x86 Debug use.
- Removed the now-obsolete declarations from KTest.h and registered the source/header exactly once in `Kernel/Kernel.vcxproj`. KTest reporting remains the shared result writer. No production boot, result aggregation, assembly, or security behavior changed.

### Verification

- Native MSBuild `Rebuild` passed for x64 Debug/Release and ARM64 Debug/Release. The regression harness self-tests passed. Fresh runtime profiles passed with baseline counts and zero failures: x64 `max` 130/1/0, x64 `qemu64` 126/5/0, ARM64 GICv2 59/0/0, ARM64 GICv3 59/0/0. For every profile, the ordered `[KTEST]` result lines exactly matched the post-KR17 sequence (132 lines x64; 60 ARM64), including both scheduler-stack markers exactly once.

| Profile | Capture | PASS/SKIP/FAIL | Result |
|---|---|---:|---|
| x64 `max` | `20261212-205800-294-max-767573fd` | 130/1/0 | PASS |
| x64 `qemu64` | `20261212-205815-715-qemu64-28bd8727` | 126/5/0 | PASS |
| ARM64 GICv2 | `arm64-baseline-gicv2-20261212-205833-984-029c3e76` | 59/0/0 | PASS |
| ARM64 GICv3 | `arm64-baseline-gicv3-20261212-205838-672-2fa08aaf` | 59/0/0 | PASS |

- Build-image SHA-256: x64 Debug `5A20E7A05C3FF541A20B85451C5CEA7D542BD86BE76B97C7B61687F40F64079B`; x64 Release `2B5E20C0F87DA2819B7FCF12254D98652C04B8724E32B3E0477705B4A2657D18`; ARM64 Debug `A6F8305F24E18501343730406EF822BC6C9A84A6511F2E8081A39A967A8151AF`; ARM64 Release `D3ECE2D51824C303E8D0733CF706D0580820134A4B5AE4D73BF7154C945DDC9B`.
- `git diff --check` passed. Existing D9025, LNK4210, and Release LTCG notices remain. QEMU/QemuRunner used TCG with one CPU; no SMP or physical-hardware behavior is claimed. KR18B is next; no task-manifest status changed, and no commit or push was made.

## KR18B checkpoint — shared timed-wait diagnostic module

### Migration

- Moved `RunTimedWaitDiagnostics` and its private event/wait fixtures and callbacks from KTest.cpp to `Kernel/Diagnostics/TimedWaitDiagnostics.cpp/.h` under `Kernel::System::Diagnostics`. Routed both the x64 and ARM64 Kernel.cpp calls to this one implementation, preserving their original boot positions and `g_timedWaitDiagnosticsPassed` aggregation. Removed the obsolete KTest declaration and registered the module source/header once in `Kernel/Kernel.vcxproj`.
- Preserved all eight S02 checks and their original marker names/order: checked deadline conversion/overflow; zero-duration and unavailable clock/timer handling; block-to-context-switch wake boundary; early event signal; timeout-boundary signal ordering; cancellation/double-wake prevention; expiry with interrupts masked; and clock-loss wake with an error. Durations, callback races, result aggregation, cleanup, and failure behavior were moved without changes. No clock, timer, ThreadManager, or production code changed.

### Verification

- Native MSBuild `Rebuild` passed for x64 Debug/Release and ARM64 Debug/Release. The regression harness self-tests passed. Fresh runtime profiles passed: x64 `max` 130/1/0, x64 `qemu64` 126/5/0, ARM64 GICv2 59/0/0, ARM64 GICv3 59/0/0. For every profile, the ordered `[KTEST]` result lines exactly matched the post-KR18A sequence (132 lines x64; 60 ARM64); all eight timed-wait markers remained present, in order, and passing.

| Profile | Capture | PASS/SKIP/FAIL | Result |
|---|---|---:|---|
| x64 `max` | `20261212-210157-756-max-3d5dbfb7` | 130/1/0 | PASS |
| x64 `qemu64` | `20261212-210213-232-qemu64-e262632b` | 126/5/0 | PASS |
| ARM64 GICv2 | `arm64-baseline-gicv2-20261212-210231-551-f925d7c8` | 59/0/0 | PASS |
| ARM64 GICv3 | `arm64-baseline-gicv3-20261212-210237-113-dec885b5` | 59/0/0 | PASS |

- Build-image SHA-256: x64 Debug `2BDA462FCCECA1783EF8794962113C3BAE1E84CEDF14D2530D57F84445B8B523`; x64 Release `DD53829BB9B42F43C653FEAB9E7FB9E8303D77204D923C317195A16BF0AE939E`; ARM64 Debug `B548AD42F8BF1E2F0CA92757739D8693AC71E1CAD243D6ADB956A91921137BB7`; ARM64 Release `1C0CE7ECC3F70FECCF9E23F3BDEEDD4B84F498803861A6110DDB74C4EA5A0563`.
- `Kernel.h` remains unchanged at SHA-256 `B46DFBAAA4710CA74880FC1DB4B1EE28DFFDC51358F56A5F927C1F0B781F03CF`. `git diff --check` passed. Existing D9025, LNK4210, and Release LTCG notices remain. QEMU/QemuRunner used TCG with one CPU; no SMP or physical-hardware behavior is claimed. KR18C is next; no task-manifest status changed, and no commit or push was made.

## KR18C checkpoint — shared ThreadManager diagnostics

### Migration

- Moved `RunThreadManagerDiagnostics` and its private cooperative-thread, event, process-thread and no-op fixtures from KTest.cpp to `Kernel/Diagnostics/ThreadManagerDiagnostics.cpp/.h` under `Kernel::System::Diagnostics`. The existing x64 Debug boot call now targets the module at the same position; the separate `threadExtendedStatePassed` output and its aggregation into the extended-state result remain unchanged. No ARM64 boot invocation was added.
- Reused `SchedulerStackDiagnostics` for allocation rollback and stack ownership checks, and `ExtendedStateDiagnostics` for x64 per-thread extended-state coverage. Consolidated the duplicate KTest guarded-stack permission/geometry helpers into the shared scheduler-stack module and redirected the existing x64/ARM64 diagnostic consumers. Kernel.cpp's separate guarded-entry-stack helper remains in place for its existing owner.
- Removed the obsolete KTest function, fixtures and declaration. Registered the module source/header once in `Kernel/Kernel.vcxproj`. Production ThreadManager code, initialization order, assembly interfaces and security behavior were not changed.

### Verification

- Native MSBuild `Rebuild` passed for x64 Debug/Release and ARM64 Debug/Release using the matching Visual Studio developer environments. `Tests/run-kernel-regression.ps1 -SelfTest` passed.
- Fresh runtime profiles passed, and the ordered `[KTEST]` result lines matched their KR18B captures exactly: 132 lines for each x64 profile and 60 for each ARM64 profile. This includes the existing x64 ThreadManager and separate extended-state diagnostics, plus the existing ARM64 cooperative-thread path using the shared stack checks.

| Profile | Capture | PASS/SKIP/FAIL | Result |
|---|---|---:|---|
| x64 `max` | `20261212-210847-351-max-d4f7a274` | 130/1/0 | PASS |
| x64 `qemu64` | `20261212-210905-424-qemu64-383e3cc3` | 126/5/0 | PASS |
| ARM64 GICv2 | `arm64-baseline-gicv2-20261212-210921-170-45e70a13` | 59/0/0 | PASS |
| ARM64 GICv3 | `arm64-baseline-gicv3-20261212-210928-878-0df9e7fb` | 59/0/0 | PASS |

- Build-image SHA-256: x64 Debug `0A813EF0E83A1E362D8DF6F382ADE995FA1F0141D343A79F07D4157855300BF9`; x64 Release `498F3101CDBB62B05FEAC01CCA3F7C6EDE8B4A4BA02FCE48BEA2926E547F1670`; ARM64 Debug `D24C7B15EB0EABFAE582C8FCDD28246FDC45F2415DE098D0F12BFC4F0877D5A6`; ARM64 Release `9EF7829E6C09E6B0B75D8CC8993ACAE8AB42BEC4D9D89271367414D4B87EE778`.
- `Kernel.h` remains byte-for-byte unchanged at SHA-256 `B46DFBAAA4710CA74880FC1DB4B1EE28DFFDC51358F56A5F927C1F0B781F03CF`. Existing D9025, LNK4210 and Release LTCG notices remain. QEMU/QemuRunner used TCG with one CPU; no SMP or physical-hardware behavior is claimed. The shared ThreadManager diagnostic is compiled for both primary architectures, but only the existing x64 boot path invokes it; ARM64 coverage remains on its existing diagnostic path. KR18D is next. No manifest task status changed, and no commit or push was made.

## KR18D checkpoint — common memory-range diagnostics

### Migration

- Moved `RunKernelRangeReservationDiagnostics` and `RunUserMemoryRangeDiagnostics` from KTest.cpp to `Kernel/Diagnostics/MemoryRangeDiagnostics.cpp/.h` under `Kernel::System::Diagnostics`. The x64 address-space diagnostic and ARM64 virtual-memory diagnostic now call the same common implementations at their existing logical positions; no new invocation was added.
- Preserved range boundary/overflow checks, adjacent reservations, capacity rollback and stale-handle rejection, plus user-range partial-commit retry, zero-fill, permission/W^X checks, decommit/recommit and cleanup. Removed the KTest declarations and registered the module source/header once. No VMM, allocator, boot-order or production code changed.

### Verification

- Native MSBuild `Rebuild` passed for x64 Debug/Release and ARM64 Debug/Release. The final `Tests/run-kernel-regression.ps1 -SelfTest` passed.
- Fresh runtime profiles passed; each ordered `[KTEST]` result sequence exactly matched its KR18C capture (132 lines x64; 60 ARM64), with unchanged counts and no missing/extra results.

| Profile | Capture | PASS/SKIP/FAIL | Result |
|---|---|---:|---|
| x64 `max` | `20261212-211303-604-max-aac351c2` | 130/1/0 | PASS |
| x64 `qemu64` | `20261212-211319-064-qemu64-a9b07c82` | 126/5/0 | PASS |
| ARM64 GICv2 | `arm64-baseline-gicv2-20261212-211337-468-b121f977` | 59/0/0 | PASS |
| ARM64 GICv3 | `arm64-baseline-gicv3-20261212-211342-756-4d473dee` | 59/0/0 | PASS |

- Build-image SHA-256: x64 Debug `115EF2E5A788C4DD30CD0F2E629F77A2DFE6C4485CEFA18E17D75C693647B0E7`; x64 Release `C855FCB3C3DB66C6A85C33ABF16ACE7F588AD596D89F7DCD8753D8D7263F9BD5`; ARM64 Debug `9C60EF632251435E8A06826F4BD7876332E2D10020A0C6313371FD262F4CD0BF`; ARM64 Release `44BFDF504594114917644EE491F9845E3D0E36D0D0A42E16986DAE7C36682CFE`.
- `Kernel.h` remains byte-for-byte unchanged at SHA-256 `B46DFBAAA4710CA74880FC1DB4B1EE28DFFDC51358F56A5F927C1F0B781F03CF`. Existing D9025, LNK4210 and Release LTCG notices remain. QEMU/QemuRunner used TCG with one CPU; no SMP or physical-hardware behavior is claimed. KR19A is next. No manifest task status changed, and no commit or push was made.

## KR19A checkpoint — ARM64 virtual-memory diagnostics

### Migration

- Moved the existing `RunArm64VirtualMemoryDiagnostics` implementation to `Kernel/Diagnostics/ARM64VirtualMemoryDiagnostics.cpp/.h` in `Kernel::System::Diagnostics`, guarded by `_DEBUG` and `KERNEL_ARCH_ARM64`. It continues to use the common memory-range module and shared scheduler-stack permission helper.
- Redirected the existing ARM64 Debug invocation at the same boot position. Removed only the old KTest implementation and declaration; the ARM64 context-switch, cooperative-thread and preemption diagnostics remain in KTest for their later KR19 migrations. Registered the new source and header once. No production virtual-memory code, page-table management, assembly, initialization order or security policy changed.

### Verification

- Final native MSBuild Debug rebuilds passed for x64 and ARM64; both compiled the new module, with its implementation excluded on x64 by the architecture guard. The first direct-project attempts failed because the solution include root was omitted and a temporary edit artifact was malformed; the include-root invocation and source edits were corrected before the successful rebuilds. Existing D9025 and LNK4210 warnings remain.
- The Visual Studio `run_build` integration initially reported LNK2019 while its project state omitted the new source item. After the user's confirmation of both architecture builds, a subsequent `run_build` passed and the source/header registrations remained present; the earlier project-state discrepancy is resolved.
- Final ARM64 GICv2 and GICv3 baseline captures both passed with 59 PASS / 0 SKIP / 0 FAIL. Each ordered result sequence (60 `[KTEST]` result lines) exactly matched the KR18D capture. `Tests/run-kernel-regression.ps1 -SelfTest` also passed.

| Profile | Capture | PASS/SKIP/FAIL | Result |
|---|---|---:|---|
| ARM64 GICv2 | `arm64-baseline-gicv2-20261212-211955-514-06fccd79` | 59/0/0 | PASS |
| ARM64 GICv3 | `arm64-baseline-gicv3-20261212-212005-498-0c9b0b68` | 59/0/0 | PASS |

- Build-image SHA-256: x64 Debug `5B1F776E42C5E861DB8F811964EE4B50D00BBECD732FDD53C4639B513758D0C6`; final ARM64 Debug `BF11594EA0022BA610AE34A557C515D928747426C5555412E845902E0383B47E`. `Kernel.h` remains byte-for-byte unchanged at SHA-256 `B46DFBAAA4710CA74880FC1DB4B1EE28DFFDC51358F56A5F927C1F0B781F03CF`.
- QEMU/QemuRunner used TCG with one CPU; no SMP or physical-hardware behavior is claimed. Release builds and the full four-configuration matrix remain for KR24. No manifest task status changed, and no commit or push was made.

## KR19B checkpoint — ARM64 context-switch diagnostics

### Migration

- Moved `RunArm64ContextSwitchDiagnostics`, its state record, aligned 16 KiB stack, aligned ARM64 context records and entry callback to `Kernel/Diagnostics/ARM64ContextDiagnostics.cpp/.h` under `_DEBUG` and `KERNEL_ARCH_ARM64` guards.
- Redirected the existing invocation in Kernel.cpp to the diagnostics module without changing its position or aggregation. Removed the KTest declaration and context-only fixtures; timer-preemption fixtures and the existing context-switch API/assembly contract remain unchanged. Registered the module source and header exactly once.
- Preserved context initialization, the two switch/resume boundaries, stack-range verification, entry/resume counts, status checks and the exact diagnostic result text. No additional boot invocation or production context-switch code was added.

### Verification

- Visual Studio `run_build` succeeded. Native MSBuild Debug rebuilds also passed for x64 and ARM64, and both compiled the guarded module. Existing D9025 and LNK4210 warnings remain.
- ARM64 GICv2 and GICv3 baseline captures both passed with 59 PASS / 0 SKIP / 0 FAIL. Each ordered result sequence (60 `[KTEST]` result lines) exactly matched the KR19A capture. The regression harness self-tests passed.

| Profile | Capture | PASS/SKIP/FAIL | Result |
|---|---|---:|---|
| ARM64 GICv2 | `arm64-baseline-gicv2-20261212-212906-842-f8de1000` | 59/0/0 | PASS |
| ARM64 GICv3 | `arm64-baseline-gicv3-20261212-212914-165-aee6d032` | 59/0/0 | PASS |

- Build-image SHA-256: x64 Debug `9066D8B14BFD819928A25180C80953BFAA729AC8B9A7C01B5E72CB0957986D9D`; ARM64 Debug `9EBE1897AF1FA5A688A8BEA653F6F8E48565A6737F8CBB0DFD480E4FB9467CBE`. `Kernel.h` remains byte-for-byte unchanged at SHA-256 `B46DFBAAA4710CA74880FC1DB4B1EE28DFFDC51358F56A5F927C1F0B781F03CF`.
- QEMU/QemuRunner used TCG with one CPU; no SMP or physical-hardware behavior is claimed. Release builds and the full four-configuration matrix remain for KR24. KR19C is next. No manifest task status changed, and no commit or push was made.

## KR19C checkpoint — ARM64 cooperative-thread diagnostics

### Migration

- Moved `RunArm64CooperativeThreadDiagnostics`, its state/argument records and thread-entry callback to `Kernel/Diagnostics/ARM64ThreadDiagnostics.cpp/.h`, guarded by `_DEBUG` and `KERNEL_ARCH_ARM64`.
- Redirected the existing invocation in Kernel.cpp only; no new ARM64 boot invocation was added. Reused `SchedulerStackDiagnostics` for rollback, stack ownership, RW/NX permissions and disjoint-reservation checks. Exposed the existing debug diagnostic text/hex writers through KTest.h for the existing deliberate-fault message rather than duplicating formatting code.
- Preserved stack/context failure injection, thread creation/yield/reap, context quiescence, guarded stack geometry, reference checks, scheduler-gated release and `MYOS_TEST_ARM64_GUARDED_KERNEL_STACK_FAULT` semantics. No production ThreadManager or memory code changed.

### Verification

- Visual Studio `run_build` passed; native Debug rebuilds passed for x64 and ARM64, including the architecture-guarded module. Existing D9025 and LNK4210 warnings remain.
- ARM64 GICv2 and GICv3 baseline captures both passed with 59 PASS / 0 SKIP / 0 FAIL. Each ordered result sequence (60 `[KTEST]` result lines) exactly matched the KR19B capture.

| Profile | Capture | PASS/SKIP/FAIL | Result |
|---|---|---:|---|
| ARM64 GICv2 | `arm64-baseline-gicv2-20261212-214256-464-462e89ef` | 59/0/0 | PASS |
| ARM64 GICv3 | `arm64-baseline-gicv3-20261212-214307-918-66e036bb` | 59/0/0 | PASS |

- Build-image SHA-256: x64 Debug `14781F40DBEAF656895E43892446A1DEF663CD4BB87A70977CAB22279235E4D2`; ARM64 Debug `C8391DE8AD854E60F24BC926DB5674CA007F9B00B940185E1837CD178B362E52`. `Kernel.h` remains byte-for-byte unchanged at SHA-256 `B46DFBAAA4710CA74880FC1DB4B1EE28DFFDC51358F56A5F927C1F0B781F03CF`.
- QEMU/QemuRunner used TCG with one CPU; no SMP or physical-hardware behavior is claimed. The deliberate-fault build option was preserved but not invoked in this migration. Release builds and the full four-configuration matrix remain for KR24. KR19D is next. No manifest task status changed, and no commit or push was made.

## KR19D checkpoint — ARM64 timer-preemption diagnostics

### Migration

- Moved the ARM64 timer-preemption state, CPU-bound thread callbacks and `RunArm64TimerPreemptionDiagnostics` implementation into `Kernel/Diagnostics/ARM64PreemptionDiagnostics.cpp/.h`, guarded by `_DEBUG` and `KERNEL_ARCH_ARM64`.
- Redirected the existing Kernel.cpp invocation in place, passing the original `g_arm64TimerInterruptDiagnosticPassed` availability value. The KTest implementation and declaration were removed; no additional invocation, timer backend, scheduler behavior or production thread code was introduced.
- Preserved the unavailable-timer SKIP, bounded local-timer polling, peer-progress and timeout checks, thread termination/release checks, result text and result aggregation. Removed the now-empty ARM64 preprocessor guards in KTest.cpp/.h and registered the new source/header exactly once.

### Verification

- Visual Studio `run_build` passed. Native MSBuild Debug rebuilds passed for x64 and ARM64, both compiling `ARM64PreemptionDiagnostics.cpp` under the project configurations. Existing D9025 and LNK4210 warnings remain; no compiler or linker settings changed.
- `Tests/run-kernel-regression.ps1 -SelfTest` passed.
- ARM64 GICv2 and GICv3 captures passed with 59 PASS / 0 SKIP / 0 FAIL. Each result had 60 ordered `[KTEST]` result lines and exactly matched its KR19C capture, including `ARM64 timer preemption interrupts CPU-bound thread: PASS`.

| Profile | Capture | PASS/SKIP/FAIL | Result |
|---|---|---:|---|
| ARM64 GICv2 | `arm64-baseline-gicv2-20261212-214439-675-138d73e8` | 59/0/0 | PASS |
| ARM64 GICv3 | `arm64-baseline-gicv3-20261212-214446-323-e62acbd7` | 59/0/0 | PASS |

- x64 Debug regression profiles also passed: `max` capture `20261212-214455-104-max-973bf6a2` (130 PASS / 1 expected unsupported-hardware SKIP / 0 FAIL) and `qemu64` capture `20261212-214510-406-qemu64-b29f94db` (126 PASS / 5 expected unsupported-hardware SKIPs / 0 FAIL). Both reported the overall diagnostic suite and persistent-execution markers.
- Debug `Kernel.bin` SHA-256: x64 `30C5366C298EFCA4AC2F7B3299B77699353F4C7BFD955118F85AB0C0D0E398B3`; ARM64 `D24B7A5A01631C3C579E4D3E55908DEE3C19A88F3DADF8F7814D3CF9916A0E72`. `Kernel.h` remains byte-for-byte unchanged at SHA-256 `B46DFBAAA4710CA74880FC1DB4B1EE28DFFDC51358F56A5F927C1F0B781F03CF`. `git diff --check` passed.

### Parity and limitations

- This is an ARM64-specific diagnostic extraction; it adds no architecture-independent policy or x64 runtime feature. x64 behavior remains unchanged and its Debug build and regression profiles passed. The ARM64 timer diagnostic passed under both supported QEMU GIC profiles.
- QEMU/QemuRunner used TCG with one CPU; no SMP or physical-hardware behavior is claimed. Release builds and the full four-configuration matrix remain for KR24. KR20A is next. No manifest task status changed, and no commit or push was made.

## KR20 checkpoint — x64 preemption, address-space and capability diagnostics

### Scope and migration

The KR20A-C substeps were not separately defined in `task-manifest.json` or `docs/Tasks/`; they are tracked here as diagnostic-ownership migrations. The split follows the remaining x64-only diagnostic groups in KTest.cpp. No task-manifest status or parity gap was changed.

- **KR20A — asynchronous preemption:** moved the existing assembly-backed register/RFLAGS/stack test, asynchronous extended-state call, deferred-spinlock-reschedule test, preemption accounting and execution-context checks to `Kernel/Diagnostics/X64PreemptionDiagnostics.cpp/.h`. The existing x64 boot call remains in place and preserves its suite-result aggregation. Assembly entry declarations, bounded peer rendezvous, assertions, detail output and thread cleanup are unchanged.
- **KR20B — address space and guarded entry stacks:** moved the existing address-space diagnostic and the guarded RSP0/IST stack verification/allocation-rollback helpers to `Kernel/Diagnostics/X64AddressSpaceDiagnostics.cpp/.h`. Moved their input type and callback declaration with the module. The existing address-space invocation and output/result aggregation remain in place. The two helper functions had no current callers; their implementations and contracts were retained, not removed.
- **KR20C — capabilities:** moved the capability diagnostic, its private policy callback and scoped test state to `Kernel/Diagnostics/X64CapabilityDiagnostics.cpp/.h`. The existing caller, user-address-base input, output ordering, cleanup, and suite aggregation are unchanged.
- Registered each new source/header exactly once. Removed the moved implementations and declarations from KTest; no production kernel behavior, assembly, public kernel interface or `Kernel.h` changed.

### Verification

- `run_build` passed. Native MSBuild rebuilds passed for x64 Debug, x64 Release and ARM64 Debug. The x64 diagnostic implementations remain guarded by `_DEBUG` and `KERNEL_ARCH_X64`; the ARM64 Debug build confirms the project includes remain valid when those bodies are excluded. Existing D9025 and LNK4210 warnings and Release LTCG notices remain.
- `Tests/run-kernel-regression.ps1 -SelfTest` passed.
- KR20A x64 profiles passed: `max` capture `20261212-215152-404-max-d7e74394` (130 PASS / 1 expected unsupported-hardware SKIP / 0 FAIL) and `qemu64` capture `20261212-215208-274-qemu64-5c7a6624` (126/5/0).
- Final KR20B/C x64 profiles passed: `max` capture `20261212-215545-412-max-6dbdefa2` (130/1/0) and `qemu64` capture `20261212-215600-996-qemu64-a2b3697f` (126/5/0). Each final capture had 132 ordered `[KTEST]` result lines and exactly matched its KR20A capture; the KR20A sequences also matched the KR19D baseline. All captures reported suite and persistent-execution success.
- `git diff --check` passed. Debug `Kernel.bin` SHA-256: x64 `1989D36751ECEBF8026AA1F2295E419A1617F05C774B5677EF270E368D228EC5`; ARM64 `AAF0670B6BB3D2CA78FCC5A70DD5557FDB3CC6A26452FE9C03AF0B3A941E07E0`. x64 Release `Kernel.bin` SHA-256: `C68B7D1CE7C9352CD9F142825B598E3E7EFC695ED4E25DEB15586747D167D185`. `Kernel.h` remains byte-for-byte unchanged at SHA-256 `B46DFBAAA4710CA74880FC1DB4B1EE28DFFDC51358F56A5F927C1F0B781F03CF`.

### Architecture status and limits

- **Architecture-independent functionality:** none changed; these are x64-only diagnostic extractions. **x64:** implementation moved; Debug/Release builds and both QEMU profiles PASS. **ARM64:** runtime behavior unchanged; Debug build PASS, runtime not required for these x64-only diagnostic changes.
- The preemption register checks and CR3 address-space diagnostics use x64-specific mechanisms. Capability diagnostics exercise common security services but remain in the existing x64-only test path; this migration does not claim new ARM64 capability-validation coverage or close any shared feature gate.
- QEMU used TCG with one CPU; SMP and physical-hardware behavior are not validated. The full four-configuration build matrix remained for KR24. At the time this KR20 checkpoint was recorded, no later KR21 substep was defined in the then-current ledger. No commit or push was made.

## KR21 checkpoint — guarded entry-stack diagnostic ownership

### Migration

- Moved the x64 guarded-entry stack geometry/permission verifier and allocation-rollback verifier into `Kernel/Diagnostics/X64GuardedEntryStackDiagnostics.cpp/.h`.
- Kept stack objects, bootstrap storage, GDT/TSS configuration, allocation and cleanup, startup failure handling, and real initialization in `Kernel.cpp`. Its original rollback-then-initialize order and final aggregate remain: rollback PASS, production initialization success, and stack verification are all required.
- Failure injection is armed once by the extracted rollback diagnostic and cleared before rollback checks. The callback attempts initialization once. The module emits no result markers; `Kernel.cpp` remains the sole reporter. The existing Debug-only consumer condition is retained.

### Verification

- x64 Debug and Release rebuilds passed; the regression harness self-test passed. x64 `max` and `qemu64` passed with 130/1/0 and 126/5/0 PASS/SKIP/FAIL. Their ordered KTEST marker sequences matched the KR20 baseline, 135 lines per capture.
- The extracted module is x64-only and Debug-only. No x64 production stack initialization or ARM64 exception-stack ownership was changed.

## KR22–KR23 checkpoint — KTest and project ownership cleanup

- Consolidated repeated diagnostic text/hex formatting through existing KTest helpers while keeping production logging separate. Removed diagnostic subsystem includes and obsolete assembly declarations from KTest; assembly declarations with active consumers now live in their diagnostics/backend-owned headers.
- Moved the `VmmArm64ReadTcr` declaration to `LibKernel/System/Memory/VirtualMemoryManagerARM64.h`; the assembly symbol and ABI are unchanged.
- Removed the empty root `Kernel.vcxproj`, after confirming the solution references `Kernel\Kernel.vcxproj` and no consumer uses the root file. Registered the KR21 module and ARM64 VMM header once each; the diagnostic source/header inventory is 23/23, each registered exactly once.
- x64 Debug and ARM64 Debug native rebuilds passed, as did the regression harness self-test. No public kernel interface or `Kernel.h` change was made.

## KR24 checkpoint — final diagnostic reorganisation verification

### Build and runtime results

- Fresh native `Kernel\Kernel.vcxproj` Rebuilds passed for x64 Debug, x64 Release, ARM64 Debug and ARM64 Release under the Visual Studio 18 Insiders MSVC 19.53 toolchain. The expected existing D9025/LNK4210 warnings and Release LTCG notices remain. After the opt-in fault probes, x64 Debug and ARM64 Debug were rebuilt with `CL` explicitly cleared; both rebuilds passed and the fault-trigger strings were absent from the resulting kernel images.
- `Tests\run-kernel-regression.ps1 -SelfTest` passed.
- Final baseline profiles all passed with zero FAIL and no unexpected SKIP:

| Profile | Capture | PASS/SKIP/FAIL | Ordered KTEST comparison |
|---|---|---:|---|
| x64 `max` | `20261212-221350-796-max-51b15c97` | 130/1/0 | 135 lines; exact match to KR20 baseline |
| x64 `qemu64` | `20261212-221406-334-qemu64-32b2d5e6` | 126/5/0 | 135 lines; exact match to KR20 baseline |
| ARM64 GICv2 | `arm64-baseline-gicv2-20261212-221351-116-a039f62b` | 59/0/0 | 60 lines; exact match to KR19D baseline |
| ARM64 GICv3 | `arm64-baseline-gicv3-20261212-221359-084-455255e3` | 59/0/0 | 60 lines; exact match to KR19D baseline |

Each final capture contains exactly one architecture-appropriate suite PASS and one persistent-worker PASS. The x64 `max` unsupported invariant-TSC SKIP and five `qemu64` unsupported-hardware SKIPs match their baselines; ARM64 has no SKIPs. Every ordered `[KTEST]` line, including status/detail text, matches its baseline.

- Applicable existing guarded-stack deliberate-fault probes passed in isolated expected-fatal mode. x64 capture `20261212-221234-983-max-a8ec41cc`: 97/1/0, vector 14 page fault, error `0x2`, CR2 `0xFFFF800001400000`. ARM64 GICv3 capture `arm64-baseline-gicv3-20261212-221244-042-4b5ddf7f`: 33/0/0, vector 4, with FAR `0x0000007F80400000` matching the printed lower-guard address. These expected-fatal runs do not claim suite completion.
- Final image SHA-256: x64 Debug `36716718B70549AEBD71B694884AA0D77C0405D5A933403020A94D5DF9FA79A8`; x64 Release `23D9E606E6D35F0E24EE44B793939235FD00A7A4B7F311C0463044A264F31EEB`; ARM64 Debug `FD2A98F91F0C610EE517EE06CF26AA0807558B2B781DE969BDC7BB4F12A77510`; ARM64 Release `3A6183BEBDDADD1D05AAFA3E2986D67C79300CEECC2118CD20421D878AE5AF5D`. `Kernel.h` remains unchanged at SHA-256 `B46DFBAAA4710CA74880FC1DB4B1EE28DFFDC51358F56A5F927C1F0B781F03CF`.

### Protected-file review and limitations

- The complete `Kernel.cpp` diff contains diagnostic ownership/helper changes and required includes only; production startup calls remain in `KrnlMain` and their order is unchanged. `Kernel.h` is unchanged. Assembly declarations moved without changing symbols or ABI. The root project deletion and nested project registrations were checked.
- All runtime profiles used QEMU/QemuRunner TCG with one CPU. They do not validate SMP, physical hardware, or AHCI-backed storage. No manifest task status was changed, and no commit or push was made.

## KR25 checkpoint — production reorganisation plan

- Completed as a read-only planning task. No production source, project configuration, or task-manifest status was changed for KR25.
- The ordered KR26–KR33 proposal records the current code regions/state owners, invocation dependencies, architectures, minimal interfaces, security and failure requirements, validation, and migration risks in [the separate KR25 plan](Tasks/KR25-production-kernel-reorganisation-plan.md).
- `KrnlMain` remains the production initialization and diagnostic-aggregation orchestrator. Production extraction work requires a separate assignment.

## KR24 validation closure and KR26 checkpoint — 2026-12-14

### Starting state and provenance

- Starting HEAD: `88960d38b7c7071af40221f2ed17c4ad5a49b833`, the reviewed KR24 source. Initial `git status --short` showed only `Bootloader/Bootloader.vcxproj` and `QemuManager/Settings.json`; initial `git diff --stat` was 2 files changed, 5 insertions(+), 5 deletions(-), and `git diff --check` passed. The Bootloader edit changed `QemuGdbElfPath` from the old absolute A: path to `$(SolutionDir)`; the Settings edit changed four debugger `WorkingSourceDirectory` values from A: to `D:\Dev\Projects\MyOSProj\`. Both were preserved.
- Initial `SHA-256 / Git blob`: `Kernel/Kernel.cpp` `1C1FC8240E909E1FE0008CFF32D2A6C66DF5D3B6B73F8D4821DC3268980722D5` / `34863d1365f795ea32a7033b172976debf98f3f8`; `Kernel/Kernel.h` `B46DFBAAA4710CA74880FC1DB4B1EE28DFFDC51358F56A5F927C1F0B781F03CF` / `e9de078ecc9e5e6bcf6fc20f97911edb87255cb9`; `Kernel/KTest/KTest.cpp` `DBAA90C06601A6CF9E978AD8F8B1703AB9A60B7B1008A0F3476EC996A3E9473B` / `29726a146b0de7f0c117cf8cfee1baa17bd8253d`; `Kernel/Kernel.vcxproj` `22F11581E5E48130823558ACB6EA432A385578D0DABDB54236879A9879FAB2A8` / `c8617176d602dede3402d801df563bb54c2257af`.
- Existing normal Debug images matched the KR24 fault-disabled artifacts: x64 `Kernel.bin` `36716718B70549AEBD71B694884AA0D77C0405D5A933403020A94D5DF9FA79A8`; ARM64 `Kernel.bin` `FD2A98F91F0C610EE517EE06CF26AA0807558B2B781DE969BDC7BB4F12A77510`. Their image hashes and recorded KR24 provenance establish the source and fault-disabled configuration; no rebuild was needed before Part A.

### KR24 outstanding validation — PASS

- `pwsh.exe -NoLogo -NoProfile -File .\Tests\run-kernel-regression.ps1 -SelfTest` passed. The self-test was also rerun after KR26 and passed.
- The two additional x64 capture rounds used `pwsh.exe -NoLogo -NoProfile -File .\Tests\run-kernel-regression.ps1 -CpuModels max -TimeoutSeconds 180` and the same command with `-CpuModels qemu64`; default image and OVMF directories were used. Together, they supplied two captures per CPU model, and all four captures were retained.
- Three independent captures per x64 CPU model used the same fault-disabled x64 Debug image hash above. `max`: KR24 capture `20261212-221350-796-max-51b15c97`, plus `20261214-154237-075-max-01f0a70b` and `20261214-154308-778-max-c1b860fa`; each 130 PASS / 1 expected unsupported-hardware SKIP / 0 FAIL. `qemu64`: KR24 capture `20261212-221406-334-qemu64-32b2d5e6`, plus `20261214-154253-161-qemu64-b8813696` and `20261214-154324-173-qemu64-5b9574e0`; each 126 PASS / 5 expected unsupported-hardware SKIP / 0 FAIL. Each run completed with suite PASS, persistent-worker PASS, all required markers, and zero unexpected SKIPs. Every 135-line ordered KTEST sequence matched its KR24 baseline exactly.
- Required current-source ARM64 no-framebuffer QemuRunner captures passed: GICv2 `arm64-no-framebuffer-gicv2-20261214-154351-422-e2c6cb10` and GICv3 `arm64-no-framebuffer-gicv3-20261214-154357-916-616799c8`, each 58 PASS / 0 SKIP / 0 FAIL with suite and persistent-worker PASS, correct GIC selection, required markers, no framebuffer device, and successful harness completion. Their 59-line ordered KTEST sequences are the Part A reference for the KR26 no-framebuffer comparisons.
- The ARM64 no-framebuffer commands were:

  ```text
  pwsh.exe -NoLogo -NoProfile -File .\Tests\run-kernel-regression.ps1 -Architecture ARM64 -GicVersion 2 -Arm64Profiles no-framebuffer -BuildCommand "No rebuild: verified current bin\ARM64\Debug\SYS\Kernel.bin SHA-256 FD2A98F91F0C610EE517EE06CF26AA0807558B2B781DE969BDC7BB4F12A77510, matching KR24 fault-disabled artifact from source HEAD 88960d38b7c7071af40221f2ed17c4ad5a49b833." -TimeoutSeconds 180
  pwsh.exe -NoLogo -NoProfile -File .\Tests\run-kernel-regression.ps1 -Architecture ARM64 -GicVersion 3 -Arm64Profiles no-framebuffer -BuildCommand "No rebuild: verified current bin\ARM64\Debug\SYS\Kernel.bin SHA-256 FD2A98F91F0C610EE517EE06CF26AA0807558B2B781DE969BDC7BB4F12A77510, matching KR24 fault-disabled artifact from source HEAD 88960d38b7c7071af40221f2ed17c4ad5a49b833." -TimeoutSeconds 180
  ```

  The harness staged the image and used the existing Visual Studio QemuRunner workflow.
- Existing source-matched KR24 ARM64 baseline captures remain GICv2 `arm64-baseline-gicv2-20261212-221351-116-a039f62b` and GICv3 `arm64-baseline-gicv3-20261212-221359-084-455255e3`, each 59/0/0 and exact to its KR19D ordered-marker baseline. No historical failure capture was removed; none of the required Part A captures failed.

### KR26 extraction and ownership

- Added `Kernel/Startup/EarlyBootServices.cpp/.h` and registered each exactly once in the existing `Kernel/Kernel.vcxproj` (no `.vcxproj.filters` exists and no root-level `Kernel.vcxproj` was created).
- Moved the existing production implementations of `WriteEarlyText` and `WriteEarlyDecimal` to `Kernel::Startup`. Redirected their existing callers in `PersistentKernelWorkerEntry` and `KrnlMain` at the same positions and with the same arguments. Text still ignores null or uninitialized serial, writes bytes, and ignores the serial write status; decimal output remains allocation-free, `UINTN`-wide, and formats zero as `0`.
- `WriteEarlyDiagnosticResult` remains a narrow `Kernel.cpp` wrapper around `Kernel::System::KTest::WriteEarlyResult`; all diagnostic ownership, labels, colors, escape sequences, newlines, and reporting positions remain with KTest. No second reporter was added.
- The real `MyOS::BootProtocol::IsValidBootInformation(bootInformation)` call and its existing fail/report/return path remain in `KrnlMain`. No wrapper was added because it would only re-wrap the existing validator. The complete Debug synthetic fixture (overlapping reservations, unsorted valid memory regions, overlapping-region rejection, and overflowing reservation rejection), aggregation, and output position remain intact.
- Startup ordering and failure behavior are unchanged. ARM64 early serial remains after handoff validation; x64 bootstrap CPU-local setup remains before allocator setup; the separate x64 serial attempt remains in the CRT-failure branch. Normal x64 serial initialization is before x64 interrupt-architecture initialization and after the common interrupt dispatcher. No allocator, CRT, CPU, GDT, VMM, or interrupt initialization moved into the new module.

### KR26 native build evidence — PASS

- Native Visual Studio MSBuild `18.14.0.58001`, using `A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat -arch=amd64 -host_arch=amd64` and `SolutionDir=D:\Dev\Projects\MyOSProj\`.
- Before removing the original helper bodies, native `-t:Rebuild` passed for x64 Debug and ARM64 Debug with the replacements registered and called.
- After removing only the original bodies, the following native MSBuild invocations all passed:

  ```text
  & $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 >nul && cd /d D:\Dev\Projects\MyOSProj && msbuild.exe Kernel\Kernel.vcxproj -t:Rebuild -p:Configuration=Debug -p:Platform=x64 -p:SolutionDir=D:\Dev\Projects\MyOSProj\ -m -v:minimal'
  & $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 >nul && cd /d D:\Dev\Projects\MyOSProj && msbuild.exe Kernel\Kernel.vcxproj -t:Rebuild -p:Configuration=Release -p:Platform=x64 -p:SolutionDir=D:\Dev\Projects\MyOSProj\ -m -v:minimal'
  & $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 >nul && cd /d D:\Dev\Projects\MyOSProj && msbuild.exe Kernel\Kernel.vcxproj -t:Rebuild -p:Configuration=Debug -p:Platform=ARM64 -p:SolutionDir=D:\Dev\Projects\MyOSProj\ -m -v:minimal'
  & $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 >nul && cd /d D:\Dev\Projects\MyOSProj && msbuild.exe Kernel\Kernel.vcxproj -t:Rebuild -p:Configuration=Release -p:Platform=ARM64 -p:SolutionDir=D:\Dev\Projects\MyOSProj\ -m -v:minimal'
  ```

- Existing warnings observed: x64 LibCPP D9025 (`/GS-` overrides `/sdl`), linker LNK4210 for existing `.CRT` sections, and Release LTCG restart/notice. No new warning was emitted for `EarlyBootServices`; no build errors occurred.
- Final `Kernel.bin` SHA-256: x64 Debug `24ECEA5986617F337C24847D099309793C26477703071299F0AA167E8333347D`; x64 Release `1B93917E23569AA084BABA99CC729BAEA0631DADF474F1A97C9A9E421F5E773D`; ARM64 Debug `B272267E8DAB4BE90FDC40D0125630180D6A566859D9D90244BAACD23CCB35E7`; ARM64 Release `3B369380A31BA2B21AC23B90360DEC74E80A119E6D7ED7422F4FEB90E2D4489B`.

### KR26 runtime evidence — PASS

- Final harness self-test passed. x64 Debug regression command used `pwsh.exe -NoLogo -NoProfile -File .\Tests\run-kernel-regression.ps1 -Architecture x64 -ImageDirectory .\bin\x64\Debug -OvmfDirectory .\Tools\x64\Debug\QemuRunner\OVMF_BIN\Latest\x64\Debug -TimeoutSeconds 180`; the harness ran both CPU models. `max` capture `20261214-155601-796-max-b8f8adde`: 130/1/0; `qemu64` capture `20261214-155617-097-qemu64-89fc218b`: 126/5/0. Both completed successfully with suite PASS, persistent-worker PASS, all mandatory diagnostics, and zero unexpected SKIPs. Their 135-line ordered KTEST sequences match the KR24 x64 baselines exactly.
- ARM64 was invoked once per profile using the existing harness and QemuRunner workflow:

  ```text
  pwsh.exe -NoLogo -NoProfile -File .\Tests\run-kernel-regression.ps1 -Architecture ARM64 -GicVersion 2 -Arm64Profiles baseline -BuildCommand "msbuild.exe Kernel\Kernel.vcxproj -t:Rebuild -p:Configuration=Debug -p:Platform=ARM64 -p:SolutionDir=D:\Dev\Projects\MyOSProj\ -m -v:minimal (VS 18.14.0.58001)" -TimeoutSeconds 180
  pwsh.exe -NoLogo -NoProfile -File .\Tests\run-kernel-regression.ps1 -Architecture ARM64 -GicVersion 2 -Arm64Profiles no-framebuffer -BuildCommand "msbuild.exe Kernel\Kernel.vcxproj -t:Rebuild -p:Configuration=Debug -p:Platform=ARM64 -p:SolutionDir=D:\Dev\Projects\MyOSProj\ -m -v:minimal (VS 18.14.0.58001)" -TimeoutSeconds 180
  pwsh.exe -NoLogo -NoProfile -File .\Tests\run-kernel-regression.ps1 -Architecture ARM64 -GicVersion 3 -Arm64Profiles baseline -BuildCommand "msbuild.exe Kernel\Kernel.vcxproj -t:Rebuild -p:Configuration=Debug -p:Platform=ARM64 -p:SolutionDir=D:\Dev\Projects\MyOSProj\ -m -v:minimal (VS 18.14.0.58001)" -TimeoutSeconds 180
  pwsh.exe -NoLogo -NoProfile -File .\Tests\run-kernel-regression.ps1 -Architecture ARM64 -GicVersion 3 -Arm64Profiles no-framebuffer -BuildCommand "msbuild.exe Kernel\Kernel.vcxproj -t:Rebuild -p:Configuration=Debug -p:Platform=ARM64 -p:SolutionDir=D:\Dev\Projects\MyOSProj\ -m -v:minimal (VS 18.14.0.58001)" -TimeoutSeconds 180
  ```
- ARM64 used `Tests\run-kernel-regression.ps1` with the Visual Studio QemuRunner workflow, `ARM64 Debug`, `cortex-a710`, TCG, one CPU, and 180-second timeout. For each GIC version, both `baseline` and `no-framebuffer` profiles passed. GICv2: `arm64-baseline-gicv2-20261214-155644-791-3835ecaf` 59/0/0; `arm64-no-framebuffer-gicv2-20261214-155650-929-19fbce7c` 58/0/0. GICv3: `arm64-baseline-gicv3-20261214-155644-791-16d42c3e` 59/0/0; `arm64-no-framebuffer-gicv3-20261214-155650-910-22c5303c` 58/0/0. All four have the correct selected-GIC marker, suite and persistent-worker PASS, required diagnostics, zero unexpected SKIPs, and successful harness completion. Both 60-line baseline sequences match KR24 exactly; each 59-line no-framebuffer sequence matches its corresponding Part A reference exactly.
- ARM64 serial output confirms entry after `ExitBootServices`, boot-handoff PASS, physical-memory PASS, CRT initialization start, and the correct GIC backend; subsequent runtime and persistent-worker diagnostics pass. x64 serial becomes available only after the earlier handoff/allocator/CRT stages, so those pre-initialization `[EARLY]` messages are not emitted on x64; the runtime still reports boot-handoff PASS, serial-ready, and persistent-worker PASS. No output or initialization stage was reordered to manufacture earlier x64 serial messages.
- Both x64 captures demonstrate AHCI PCI MSI completion and a successful DMA block read (`0xAA55`). The ARM64 QEMU profiles discover zero AHCI functions, report ATA PIO unsupported, and continue without hardware storage; this limitation is ARM64-profile-specific and does not apply to x64.
- QEMU/QemuRunner used TCG with one CPU. Physical hardware and SMP are not validated. No destructive fault fixture was enabled or rerun. No runtime or build failures were retained from this checkpoint.

### Final protected-file and source hashes

- `Kernel/Kernel.h` remains byte-for-byte unchanged: SHA-256 `B46DFBAAA4710CA74880FC1DB4B1EE28DFFDC51358F56A5F927C1F0B781F03CF`, Git blob `e9de078ecc9e5e6bcf6fc20f97911edb87255cb9`. `Kernel/KTest/KTest.cpp` remains unchanged: SHA-256 `DBAA90C06601A6CF9E978AD8F8B1703AB9A60B7B1008A0F3476EC996A3E9473B`, Git blob `29726a146b0de7f0c117cf8cfee1baa17bd8253d`.
- Final source SHA-256 / Git blob: `Kernel/Kernel.cpp` `9743421FD04C57EEDE6EE92F4C957BE2E3EB0E5A725D7F2D449568D0A616EB54` / `254a0f7cf400e2bffe84abf1d92c69996c3199ff`; `Kernel/Kernel.vcxproj` `F69C7D8C7832DC1889EBDBEB4B362FFE47A60FC054A03CBC24D62BA7F446D19A` / `883967d637394fefc4f152ad64af3cac25f029fe`; `Kernel/Startup/EarlyBootServices.cpp` `C5635DE40F2EEB75B585AFB427C58F54D473853BA5F01B21DA8176564566F06D` / `e3b1d6fdaeb233cbe552c072c5adf936074ac05e`; `Kernel/Startup/EarlyBootServices.h` `8A437EFFFA1112B59D16E6D4A3A51DA0B5F6FF7795094E617338D3E2B2B70958` / `1890f7de13cd6800532181629e611d9b7c12d921`.
- No canonical manifest task was added or promoted. The KR25 plan now records the actual serial order, the deliberate no-wrapper handoff ownership decision, and the x64 AHCI versus ARM64 storage distinction. KR24 validation closure and KR26 are PASS; recommended next assignment is KR27. No commit or push was made.

## KR27 staged memory initialization — 2026-12-14

### Scope and source changes

- Starting HEAD remains `88960d38b7c7071af40221f2ed17c4ad5a49b833`. KR26 changes were present and uncommitted at the start of KR27, along with the preserved pre-existing edits to `Bootloader/Bootloader.vcxproj` and `QemuManager/Settings.json`; no unrelated worktree changes were discarded.
- Added `Kernel/Startup/MemoryInitialization.cpp/.h` and registered each once in `Kernel/Kernel.vcxproj`. `Kernel::Startup::InitializePhysicalAllocator` returns the original `AllocatorStatus`; `Kernel::Startup::InitializeVirtualMemory` returns the original `VirtualMemoryStatus`. They delegate directly to the existing common allocator service and architecture-selected VMM implementation in LibKernel.
- Redirected only the two existing calls in `KrnlMain`. Physical allocator setup remains after x64 bootstrap CPU-local setup and before CRT initialization. VMM setup remains after graphics/console setup at the existing architecture-specific point. No startup stage, diagnostic, or failure path moved.
- `KrnlMain` retains allocation and VMM error reporting. x64 still returns after a VMM failure; ARM64 still reports supported TCR/page-table details and retains firmware mappings for the existing failure cases. `VmmArm64ReadTcr` remains architecture-specific. No allocator state, page-table root, public ABI, or security policy changed.
- KR27 is a reorganisation checkpoint, not a canonical task-manifest entry. No manifest entry or status was created or changed.

### Native build evidence — PASS

- Native Visual Studio MSBuild `18.14.0-1.26580.1+0f1a04f93` / MSVC `19.53.37019`, launched from the x64 Developer environment with `SolutionDir=D:\Dev\Projects\MyOSProj\`. All four native rebuilds passed:

  ```text
  & $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 >nul && cd /d D:\Dev\Projects\MyOSProj && msbuild.exe Kernel\Kernel.vcxproj -t:Rebuild -p:Configuration=Debug -p:Platform=x64 -p:SolutionDir=D:\Dev\Projects\MyOSProj\ -m -v:minimal'
  & $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 >nul && cd /d D:\Dev\Projects\MyOSProj && msbuild.exe Kernel\Kernel.vcxproj -t:Rebuild -p:Configuration=Release -p:Platform=x64 -p:SolutionDir=D:\Dev\Projects\MyOSProj\ -m -v:minimal'
  & $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 >nul && cd /d D:\Dev\Projects\MyOSProj && msbuild.exe Kernel\Kernel.vcxproj -t:Rebuild -p:Configuration=Debug -p:Platform=ARM64 -p:SolutionDir=D:\Dev\Projects\MyOSProj\ -m -v:minimal'
  & $env:ComSpec /c 'call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 >nul && cd /d D:\Dev\Projects\MyOSProj && msbuild.exe Kernel\Kernel.vcxproj -t:Rebuild -p:Configuration=Release -p:Platform=ARM64 -p:SolutionDir=D:\Dev\Projects\MyOSProj\ -m -v:minimal'
  ```

- Existing warnings: x64 LibCPP D9025 (`/GS-` overrides `/sdl`), LNK4210 `.CRT` section warnings on x64/ARM64, and Release LTCG notices. No new warnings were emitted for `MemoryInitialization`; no build errors occurred.
- `Kernel.bin` SHA-256: x64 Debug `7BD3ADC29919103AA4929D8756F1A8A7E7F236E4BE4071B017785340F23B01A8`; x64 Release `FBD0648619FD59B2503D85EA2ADFBDD694A32C2DE325EB3D47B547C1872B7ADC`; ARM64 Debug `0CFCE526869E420114E05134546D89A62CFA6768EDC2F3F725819277F3B2512A`; ARM64 Release `4C65F2F21B4C289CF4F9E7CE488D15F9E6C18FACF8254F7FDE1F4B8FFA76F1D8`.

### Runtime evidence — PASS

- `pwsh.exe -NoLogo -NoProfile -File .\Tests\run-kernel-regression.ps1 -SelfTest` passed. The x64 Debug invocation used `pwsh.exe -NoLogo -NoProfile -File .\Tests\run-kernel-regression.ps1 -Architecture x64 -ImageDirectory .\bin\x64\Debug -OvmfDirectory .\Tools\x64\Debug\QemuRunner\OVMF_BIN\Latest\x64\Debug -TimeoutSeconds 180` and passed both CPU models: max `20261214-160654-748-max-f38c5f24` (130/1/0) and qemu64 `20261214-160710-001-qemu64-9b544c0c` (126/5/0).
- ARM64 used the existing Visual Studio QemuRunner harness, one CPU, `cortex-a710`, TCG and 180-second timeout. The `-BuildCommand` evidence names the native ARM64 Debug rebuild above and the ARM64 Debug artifact hash. Captures: GICv2 baseline `arm64-baseline-gicv2-20261214-160731-707-e568f3b1` (59/0/0), GICv2 no-framebuffer `arm64-no-framebuffer-gicv2-20261214-160736-958-d8c732f6` (58/0/0), GICv3 baseline `arm64-baseline-gicv3-20261214-160741-531-a5d675de` (59/0/0), GICv3 no-framebuffer `arm64-no-framebuffer-gicv3-20261214-160746-318-971f99d0` (58/0/0). All captures have suite and persistent-worker PASS, all required diagnostics, zero unexpected skips, and successful harness completion. ARM64 results record source revision `88960d38b7c7071af40221f2ed17c4ad5a49b833` and source-diff SHA-256 `8D1F72554577BABD69C3C6FAE04828241E3CF630A8ACF3B7746D6F581D573D36`.
- ANSI-normalized, complete ordered KTEST marker sequences match the KR26 reference captures exactly: 135 entries for each x64 profile, 60 for each ARM64 baseline and 59 for each no-framebuffer profile. No failures or unexpected skips were observed.
- Existing supported paging configurations passed. No unsupported-paging-mode fixture was available; the failure diagnostics were preserved but not artificially induced. Runtime is QEMU/QemuRunner TCG with one CPU; physical hardware and SMP are not validated.

### Current-source regression after F01 integration

- The KR27 delegation and call ordering were rechecked in the current worktree. Native Visual Studio MSBuild x64 Debug/Release and ARM64 Debug/Release builds pass; the harness self-test passes. The combined source-worktree fingerprint is recorded in the [F01 evidence](Tasks/F01-deterministic-disk-image-and-ahci-read-validation.md).
- Current runtime captures: x64 `max` `20261214-185122-513-max-b689fbc8` (135/1/0) and `qemu64` `20261214-185138-005-qemu64-a28823f2` (131/5/0); ARM64 GICv2 baseline `arm64-baseline-gicv2-20261214-185844-560-950ed32d` (59/0/0) and no-framebuffer `arm64-no-framebuffer-gicv2-20261214-185849-139-a7bf879b` (58/0/0); ARM64 GICv3 baseline `arm64-baseline-gicv3-20261214-185104-863-278ac227` (62/0/0) and no-framebuffer `arm64-no-framebuffer-gicv3-20261214-185109-435-4557d52a` (61/0/0), all PASS/SKIP/FAIL.
- Every current capture completed its architecture diagnostic suite and persistent worker, had zero unexpected skips/failures, and stopped through the harness as expected. ARM64 serial logs show physical-memory initialization PASS and successful VMM startup; GICv3 captures additionally exercise the read-only F01 fixture. The GICv2 KR27 regression captures did not attach that fixture. Runtime remains TCG/single-CPU; physical hardware and SMP are not validated.

### Final file provenance

- KR27 source SHA-256 / Git blob: `Kernel/Kernel.cpp` `6D7D59663DEF71A0456386D48924D163D151FD38DCABB722F88983BFBE5C3C7A` / `500c9a5aaede5117719769927f38deb394bf8d1c`; `Kernel/Kernel.vcxproj` `E474BF6253149F047F1A90A0D19A80C524054E210A1C416592498580FB1F0354` / `ff793c0e6b2896bbdc5504f7d75bcaca724438ec`; `MemoryInitialization.cpp` `469AAAA6D2CFE4A2F01DFB5651E643CDD4E5194CEC88192E6DCE7E2D7C2BF8A4` / `d74f13c37efe1284cdec79338a16961cea385ece`; `MemoryInitialization.h` `469708DF29030888F722BC031C3C36BD16A168BD2DB778728188D27F76301AE0` / `dad9f0bb9272783bce5046eac531b2cd5a42f3df`.
- `Kernel/Kernel.h` remains byte-for-byte unchanged (SHA-256 `B46DFBAAA4710CA74880FC1DB4B1EE28DFFDC51358F56A5F927C1F0B781F03CF`); `Kernel/KTest/KTest.cpp` remains unchanged (SHA-256 `DBAA90C06601A6CF9E978AD8F8B1703AB9A60B7B1008A0F3476EC996A3E9473B`). KR27 is PASS. Recommended next checkpoint is KR28; no commit or push was made.
### Historical evidence recovery note

The KR24/KR26/KR27 records were recovered from a saved diff. KR28–KR32 summaries below were restored from retained checkpoint notes and the KR25 plan after the working ledger tail was lost. Capture IDs and artifact hashes are included where preserved; missing historical values are explicitly not inferred.

## KR28 processor and descriptor initialization — PASS (2026-12-14)

### Ownership and architecture scope

- `Kernel/Startup/ProcessorInitialization.cpp/.h` owns three narrow x64-only startup entry points: bootstrap CPU-local initialization, bootstrap GDT/RSP0/IST setup, and post-VMM CPU inventory/per-CPU GDT initialization. `CpuArchitecture`, `CpuManager`, and GDT retain runtime state; `KrnlMain` retains each call position, status/failure handling, and `RunX64CpuDiagnostics` aggregation.
- Bootstrap stacks remained with the then-current owner; no AP startup or concurrent scheduling was introduced. ARM64 received no synthetic GDT/TSS or new CPU inventory behavior; its native builds and GIC profiles were regression validation only. P01/P09 and manifest statuses were unchanged.

### Validation

- Native MSBuild x64 Debug/Release and ARM64 Debug/Release passed. The regression harness self-test passed. x64 max and qemu64 passed 130/1/0 and 126/5/0; ARM64 GICv2/GICv3 baseline passed 59/0/0 and no-framebuffer passed 58/0/0.
- All complete ordered KTEST sequences matched the KR27 references. Runtime used QEMU/QemuRunner TCG with one CPU; physical hardware and SMP are not validated. Detailed command and artifact-hash records from the prior ledger were not recoverable in the remaining checkpoint files and are not reconstructed here.

## KR29 guarded entry-stack ownership — PASS (2026-12-14)

### Ownership and safety

- Moved x64 bootstrap stack arrays, five `KernelStack` instances, configuration state, rollback/cleanup logic, and the guarded-stack initializer into `Kernel/Startup/GuardedEntryStacks.cpp/.h`. The owner also supplies the fixed bootstrap descriptor stack tops and a read-only diagnostic view.
- `KrnlMain` retains GDT setup, diagnostic invocation and reporting, guarded-stack failure handling, and CPU-inventory ordering. Allocation/reference rollback, bootstrap TSS preservation, interrupt masking/restoration, descriptor rollback, and cleanup order remain unchanged. No new destructive fault fixture was added; prior M08 destructive-fault evidence remains separate.
- The extraction is x64-only. ARM64 BSP exception-stack ownership remains in the ARM64 interrupt architecture; no x64 TSS/IST emulation or manifest status change occurred.

### Validation

- Native x64 and ARM64 Debug/Release builds and the B02/B09 harness self-test passed. x64 max/qemu64 passed 130/1/0 and 126/5/0. ARM64 GICv2/GICv3 baseline passed 59/0/0 and no-framebuffer passed 58/0/0.
- Ordered sequences matched KR28 references: 135 x64 entries; 60 ARM64 baseline and 59 no-framebuffer entries. The x64 allocation-rollback and guarded-stack geometry/permission diagnostics and the unchanged ARM64 guarded BSP-stack diagnostic passed. QEMU/QemuRunner TCG used one CPU; physical hardware/SMP remain unvalidated.

## KR30 interrupt, clock, timer and core-service startup — PASS (2026-12-14)

### Ownership and ordering

- Added `Kernel/Startup/InterruptTimeInitialization.cpp/.h` with typed delegations for the common dispatcher, architecture interrupt backend, clock, local timer, process/thread managers, and x64 syscall dispatcher. `Kernel.cpp` retains orchestration, diagnostics, typed status checks and failure reporting.
- Existing architecture ordering is preserved: x64 interrupt setup remains before graphics/VMM; ARM64 interrupt setup remains after VMM/clock. x64 timer start/enable remains at the clock stage; ARM64 timer start/enable remains after process/thread initialization. The x64 syscall initializer stays x64-guarded; no ARM64 syscall entry or user mode is claimed.

### Validation

- Native MSBuild x64 Debug/Release and ARM64 Debug/Release passed; harness self-test passed. All six captures reported suite and persistent-worker PASS, all required diagnostics, zero unexpected skips, and zero FAIL. Full ordered KTEST sequences matched KR29 references (135 x64 entries; 60 ARM64 baseline and 59 no-framebuffer entries).

| Profile | Capture | PASS/SKIP/FAIL |
|---|---|---:|
| x64 max | `20261214-164718-762-max-038c190b` | 130/1/0 |
| x64 qemu64 | `20261214-164733-978-qemu64-ebacdf69` | 126/5/0 |
| ARM64 GICv2 baseline | `arm64-baseline-gicv2-20261214-164752-237-90165002` | 59/0/0 |
| ARM64 GICv2 no-framebuffer | `arm64-no-framebuffer-gicv2-20261214-164756-888-31cdf553` | 58/0/0 |
| ARM64 GICv3 baseline | `arm64-baseline-gicv3-20261214-164803-443-d17f7a53` | 59/0/0 |
| ARM64 GICv3 no-framebuffer | `arm64-no-framebuffer-gicv3-20261214-164807-409-a0321456` | 58/0/0 |

- Existing D9025 (`/GS-` overrides `/sdl`), LNK4210 `.CRT`, and Release LTCG notices remain. Runtime was single-CPU QEMU/QemuRunner TCG; physical hardware and SMP are not validated. No manifest status changed.

## KR31 graphics and console startup — PASS (2026-12-14)

### Ownership and behavior

- `Kernel/Startup/ConsoleInitialization.cpp/.h` owns render-context initialization, initial framebuffer drawing, and the conditional console initialization decision. `KrnlMain` retains the same stack-local `Console`, console-ready output, diagnostics, and all later uses.
- No-framebuffer behavior remains serial-only: graphical console initialization and console-ready output are suppressed while diagnostics and persistent-worker output continue. Framebuffer presence is platform-conditional; this does not verify the separate `VGFX` provider task or change its status.

### Validation

- All four native MSBuild configurations, harness self-test, and six runtime profiles passed. Full ordered KTEST sequences matched KR30 references: 135 x64 entries, 60 ARM64 baseline entries, 59 no-framebuffer entries.

| Profile | Capture | PASS/SKIP/FAIL |
|---|---|---:|
| x64 max | `20261214-165749-681-max-459bc256` | 130/1/0 |
| x64 qemu64 | `20261214-165804-723-qemu64-fbfbee64` | 126/5/0 |
| ARM64 GICv2 baseline | `arm64-baseline-gicv2-20261214-165836-804-f9eb6ce1` | 59/0/0 |
| ARM64 GICv2 no-framebuffer | `arm64-no-framebuffer-gicv2-20261214-165841-388-020dee02` | 58/0/0 |
| ARM64 GICv3 baseline | `arm64-baseline-gicv3-20261214-165845-778-d6859968` | 59/0/0 |
| ARM64 GICv3 no-framebuffer | `arm64-no-framebuffer-gicv3-20261214-165849-736-dceefcea` | 58/0/0 |

- Existing D9025, LNK4210 and Release LTCG notices remain. QEMU/QemuRunner runtime was single-CPU TCG; physical hardware and SMP are not validated. No canonical manifest task status changed.

## KR32 storage discovery and volume mounting — PASS (2026-12-14)

### Ownership and preserved behavior

- `Kernel/Startup/StorageInitialization.cpp/.h` owns bounded PCI discovery buffers, the sector-zero buffer, partition-adapter storage, mount bookkeeping, `BuildVolumeMountPath`, `MountVolume`, decimal-64 formatting, and the existing discovery/mount sequence. Driver implementations and `StorageDiagnostics` remain in their owners. `KrnlMain` retains startup position, output/diagnostic callbacks, VFS/filesystem diagnostics, aggregate, and abort behavior.
- `InitializeStorage` returns a typed status and bounded read-only `MountedVolumeView`, plus the x64 AHCI interrupt-diagnostic outcome. Filesystem-registration failure and null boot device still abort startup; failed sector-zero read reports failure and continues without mounting. AHCI preference, ATA PIO fallback, no-device behavior, adapter/mount limits, mount order, and partition fallback rules are unchanged.
- x64 QEMU exercised AHCI DMA reads, sector-zero signature validation and MSI completion. ARM64 QEMU exposed no AHCI controller and reported ATA PIO unsupported; ARM64 physical block access remains unvalidated and is not generalized to x64. Related F01/F02/F09 statuses and parity gaps were unchanged.

### Validation

- All four native MSBuild configurations, harness self-test, x64 max/qemu64, and ARM64 GICv2/GICv3 baseline/no-framebuffer profiles passed. Complete ordered KTEST sequences matched KR31 references. Every capture reached suite and persistent-worker PASS with no unexpected skips or failures.
- The exact KR32 capture IDs and artifact hashes were not present in the surviving checkpoint summary. The following ordered-sequence hashes are the KR32 references, verified unchanged in the KR33 captures:

| Profile | PASS/SKIP/FAIL | Ordered KTEST SHA-256 |
|---|---:|---|
| x64 max | 130/1/0 | `0AA9238A6F15CBC77B72E0CA038F3C04B22BB347A04D7E1F86B2ACA8944F8AAC` |
| x64 qemu64 | 126/5/0 | `61B0537B5EF5572068BA1A864BB2FAF37A595B5DFF19C7D3673347D1A4CA1CC0` |
| ARM64 GICv2 baseline | 59/0/0 | `A9390C2C587B021E8B4C9722BB2CA91076DBBED21BBF9DC98DE3123A6D02CF47` |
| ARM64 GICv2 no-framebuffer | 58/0/0 | `438CB3C2ED32842EDE814E0367708D7ED6CA05EC84210F98C34F8E129A93F6BB` |
| ARM64 GICv3 baseline | 59/0/0 | `E099D0734ACA33C08C6AE56CE023BF1929A6D14CB7A868A7CEDFCAE38FBAE7BE` |
| ARM64 GICv3 no-framebuffer | 58/0/0 | `FCD7BE5319BBC792B6D0E0F3EA3B2719B86D4E9C93C91E16B1248FB8FFF1E096` |

- Runtime was QEMU/QemuRunner TCG with one CPU; physical hardware and SMP are not validated. No manifest statuses changed and no commit/push occurred.

## KR33 checkpoint — persistent kernel execution ownership — PASS

### Starting state and scope

- Starting HEAD remained `88960d38b7c7071af40221f2ed17c4ad5a49b833`. The working tree already contained KR26–KR32 source, project and documentation changes plus Bootloader, guarded-stack diagnostic and QemuManager settings edits. They were preserved. `git diff --check` passed before editing; Git emitted its existing LF-to-CRLF advisory for `Kernel/Kernel.vcxproj`.
- Scope was limited to KR33. No ThreadManager, scheduler, diagnostic implementation, boot sequence, public ABI, or canonical manifest status was changed. No later checkpoint was started.

### Ownership and preserved behavior

- Added `Kernel/Startup/PersistentKernelExecution.cpp/.h` and registered each exactly once in `Kernel/Kernel.vcxproj`. The module owns the private `PersistentKernelWorkerEntry` and `StartPersistentKernelWorker`, which returns the existing `ThreadManagerStatus` from `CreateKernelThread`.
- The worker retains the one-second `SleepForMilliseconds` cadence, reports timer errors through the same early serial text and UINTN decimal helpers, halts on wait failure, and emits the same Debug KTEST result only after two successful timer wakeups; Release retains the same informational message. KTest remains the sole KTEST reporter. The early-result wrapper in `Kernel.cpp` remains for other early startup diagnostics.
- `KrnlMain` retains the original point after diagnostic aggregation and `CRT_Terminate`, handles the worker-creation status and existing terminal failure path, then calls the common `ThreadManager::Run`. Its unexpected-return report and halt are unchanged. x64 and ARM64 use this same worker and common ThreadManager API; the existing architecture-specific idle wait backend was not modified.
- `Kernel/Kernel.h` and `Kernel/KTest/KTest.cpp` remain byte-identical. No production functionality or startup ordering was removed.

### Native build evidence — PASS

- Native Visual Studio MSBuild `18.14.0-1.26580.1+0f1a04f93` passed x64 Debug, x64 Release, ARM64 Debug and ARM64 Release. ARM64 compiler: MSVC `19.53.37019 (PREVIEW)`.
- Exact commands:

  ```text
  call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 >nul && cd /d D:\Dev\Projects\MyOSProj && set "CL=" && msbuild.exe Kernel\Kernel.vcxproj -t:Rebuild -p:Configuration=Debug -p:Platform=x64 -p:SolutionDir=D:\Dev\Projects\MyOSProj\ -m -v:minimal
  call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 >nul && cd /d D:\Dev\Projects\MyOSProj && set "CL=" && msbuild.exe Kernel\Kernel.vcxproj -t:Rebuild -p:Configuration=Release -p:Platform=x64 -p:SolutionDir=D:\Dev\Projects\MyOSProj\ -m -v:minimal
  call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=arm64 -host_arch=amd64 >nul && cd /d D:\Dev\Projects\MyOSProj && set "CL=" && msbuild.exe Kernel\Kernel.vcxproj -t:Rebuild -p:Configuration=Debug -p:Platform=ARM64 -p:SolutionDir=D:\Dev\Projects\MyOSProj\ -m -v:minimal
  call "A:\Programs\Microsoft Visual Studio\18\Insiders\Common7\Tools\VsDevCmd.bat" -arch=arm64 -host_arch=amd64 >nul && cd /d D:\Dev\Projects\MyOSProj && set "CL=" && msbuild.exe Kernel\Kernel.vcxproj -t:Rebuild -p:Configuration=Release -p:Platform=ARM64 -p:SolutionDir=D:\Dev\Projects\MyOSProj\ -m -v:minimal
  ```
- Existing warnings remain: x64 D9025 (`/GS-` overrides `/sdl`); LNK4210 `.CRT` section notices; Release LTCG restart notices. No errors or new warnings from `PersistentKernelExecution.cpp` were observed; compiler-security settings were not changed.

### Runtime evidence — PASS

- Harness self-test: `& .\Tests\run-kernel-regression.ps1 -SelfTest` — PASS.
- x64 command: `& .\Tests\run-kernel-regression.ps1 -Architecture x64 -ImageDirectory .\bin\x64\Debug -OvmfDirectory .\Tools\x64\Debug\QemuRunner\OVMF_BIN\Latest\x64\Debug -TimeoutSeconds 180 -CpuModels @('max','qemu64')`.
- ARM64 used the existing Visual Studio QemuRunner with the current `bin\ARM64\Debug` image, `Tools\x64\Debug\QemuRunner`, `cortex-a710`, TCG and one CPU. GICv2 and GICv3 each ran `baseline` and `no-framebuffer`; the exact ARM64 Debug MSBuild command was recorded in each result's `BuildCommand` field.

| Profile | Result (PASS/SKIP/FAIL) | Capture ID | Ordered KTEST entries / SHA-256 |
|---|---:|---|---|
| x64 max | 130 / 1 expected unsupported / 0 | `20261214-173244-904-max-59636572` | 135 / `0AA9238A6F15CBC77B72E0CA038F3C04B22BB347A04D7E1F86B2ACA8944F8AAC` |
| x64 qemu64 | 126 / 5 expected unsupported / 0 | `20261214-173259-913-qemu64-589c9d86` | 135 / `61B0537B5EF5572068BA1A864BB2FAF37A595B5DFF19C7D3673347D1A4CA1CC0` |
| ARM64 GICv2 baseline | 59 / 0 / 0 | `arm64-baseline-gicv2-20261214-173329-747-678721cf` | 60 / `A9390C2C587B021E8B4C9722BB2CA91076DBBED21BBF9DC98DE3123A6D02CF47` |
| ARM64 GICv2 no-framebuffer | 58 / 0 / 0 | `arm64-no-framebuffer-gicv2-20261214-173334-340-ef6b3bae` | 59 / `438CB3C2ED32842EDE814E0367708D7ED6CA05EC84210F98C34F8E129A93F6BB` |
| ARM64 GICv3 baseline | 59 / 0 / 0 | `arm64-baseline-gicv3-20261214-173338-353-750cc9dc` | 60 / `E099D0734ACA33C08C6AE56CE023BF1929A6D14CB7A868A7CEDFCAE38FBAE7BE` |
| ARM64 GICv3 no-framebuffer | 58 / 0 / 0 | `arm64-no-framebuffer-gicv3-20261214-173342-332-fa626aa3` | 59 / `FCD7BE5319BBC792B6D0E0F3EA3B2719B86D4E9C93C91E16B1248FB8FFF1E096` |

- Each profile reached its architecture-specific diagnostic-suite PASS and persistent-worker PASS; the ordered KTEST sequences exactly match the corresponding KR32 captures. There were zero failures and zero unexpected skips. A first x64 launch through `pwsh -File` mis-bound `qemu64` as the QEMU executable and failed before creating a capture; rerunning the documented in-process PowerShell invocation above passed both profiles. No failed capture was produced.
- Serial review confirmed CRT initialization and boot-handoff PASS in the current captures. ARM64 logs explicitly show `[EARLY] physical memory initialization: PASS`; x64 has no distinct physical-memory PASS serial line, but reaches CRT diagnostics, suite PASS and persistent-worker PASS. In all six captures the suite PASS precedes persistent-worker PASS. Existing ARM64 QEMU storage limitations and single-CPU TCG scope remain unchanged; physical hardware and SMP are not validated.

### Final hashes and completion

- SHA-256 / Git blob: `Kernel/Kernel.cpp` `3CBC0F73AD73633051160D39C1C19B985C9C434B2047CD58F964F81881A23B62` / `b9bd9123c4ab4580c15a6561cf540cd81a5d4c2d`; `Kernel/Kernel.vcxproj` `F13EED22F4E6081D86C05547D57E8B0EF879B74D43896344131A9B4219536B2F` / `9dfd750866e063022347e62ab5c3c7d9ead9c2f1`; `PersistentKernelExecution.cpp` `1F75D806303F6CE993A9CB36D921C79A94C3558F065256684FC5E7C5438A6D4E` / `b993fd15c339601e2e6ff5b8db6e90407fdf1b68`; header `384531026E071AD2B83085CE5A3D7CDFB7E63B730F32C0517370633EAA7176C5` / `87d294acbcf8c355f962a023cee6620649dc2ff3`.
- `Kernel/Kernel.h` remains byte-identical: SHA-256 `B46DFBAAA4710CA74880FC1DB4B1EE28DFFDC51358F56A5F927C1F0B781F03CF`, Git blob `e9de078ecc9e5e6bcf6fc20f97911edb87255cb9`. `Kernel/KTest/KTest.cpp` remains unchanged: SHA-256 `DBAA90C06601A6CF9E978AD8F8B1703AB9A60B7B1008A0F3476EC996A3E9473B`, Git blob `29726a146b0de7f0c117cf8cfee1baa17bd8253d`. No canonical manifest task was changed.
- `Kernel.bin` SHA-256: x64 Debug `67C002552467F54DCF60F25434065197852633895C033BB624AC641376B72AB8`; x64 Release `CC5E99EF3E2444FB4CFEC02A3BD93176E38CC3A5B34BE10DFF8A26DDF63361E6`; ARM64 Debug `B79019233399CC178A1418E118E84C6BD76BBDBEB640C13E1F09C2DA33B3B1D3`; ARM64 Release `7C6F5520ECFDA01C64857021E950F1371F56D2FBD3FE234CEB0B11F5C7A941D0`.
- KR33 is PASS for its shared x64/ARM64 scope. No new parity gaps or follow-up task IDs were introduced. No commit or push was made; stop after KR33.

## KR34 checkpoint — final diagnostic and source-ownership closure — PASS

### Scope and ownership

- The pinned tree still contained empty, tracked root-level `Startup/StorageInitialization.cpp/.h` files despite this checkpoint's earlier removal report. A repository-wide reference check found no consumers; they are removed in the continuation correction. The populated `Kernel/Startup/StorageInitialization.cpp/.h` remains. `Kernel.cpp` remains the startup and diagnostic coordinator; its unused checked-arithmetic include and empty trailing namespace were removed. No broad structural refactor was undertaken, and `Kernel/Kernel.h` remains byte-for-byte identical to the pinned baseline.
- Renamed the shared interrupt registry diagnostic from `X64IrqSpinLockDiagnostics.cpp/.h` to `InterruptRegistryDiagnostics.cpp/.h`. Its function signature, implementation, test names and output are unchanged; each new file is registered exactly once in `Kernel/Kernel.vcxproj`.
- The common diagnostic aggregate includes F01 and contributes to both x64 and ARM64 suite results. An absent optional fixture emits an explicit non-fatal SKIP; a fixture-backed failure propagates to the aggregate. Dedicated F01 runs still require actual fixture evidence. Common diagnostics were not duplicated.

### Native build and harness evidence — PASS

- Native Visual Studio MSBuild 18.14.0 passed x64 Debug/Release and ARM64 Debug/Release. The deliberate-fault Debug builds also passed; normal x64 and ARM64 Debug images were rebuilt without the opt-in fault macros afterward. The regression harness self-test passed. Existing D9025 and LNK4210 warnings remain.
- Debug runtime used QEMU/QemuRunner TCG with one virtual CPU. Physical hardware and SMP are not validated.

### Ordinary runtime and complete ordered-sequence comparison — PASS

Each KR34 sequence below is byte-for-byte identical to its prior reference after removing only the newly intentional `[KTEST] optional F01 storage fixture: SKIP (not attached; fixture-backed checks not run)` marker. The previous/current result counts are shown as PASS/SKIP/FAIL; the sequence hash is SHA-256 over the normalized ordered KTEST lines.

| Profile | Previous → KR34 PASS/SKIP/FAIL | KR34 capture | Normalized ordered KTEST entries / SHA-256 |
|---|---:|---|---|
| x64 max | 154/1/0 → 154/2/0 | `20261214-220803-275-max-1c56fb46` | 159 / `2073093960057207976C56D36FADA15A75D0B5C720938B4552CF62DAB07A828D` |
| x64 qemu64 | 150/5/0 → 150/6/0 | `20261214-220820-083-qemu64-7985f024` | 159 / `B7CD43394209819C8D287F643E774BA400C9AD26E7BF0FFDD3409E724A9D9315` |
| ARM64 GICv2 baseline | 114/0/0 → 114/1/0 | `arm64-baseline-gicv2-20261214-220840-455-4f15f58c` | 115 / `A85ED94E4C5540CDBE043D7BF11C7A4D82D83D56BEF743ADA27162DB6453806A` |
| ARM64 GICv2 no-framebuffer | 113/0/0 → 113/1/0 | `arm64-no-framebuffer-gicv2-20261214-220843-444-a2437f99` | 114 / `3D72E0838F2B3FDAE1976DCAAC09FBDE62D7B8BC977C4687FA49EF89580452B3` |
| ARM64 GICv3 baseline | 114/0/0 → 114/1/0 | `arm64-baseline-gicv3-20261214-220850-865-dba42d23` | 115 / `326B48D91B0C87911030794E960132D94A136DA72757124219B0EF9414BB07BF` |
| ARM64 GICv3 no-framebuffer | 113/0/0 → 113/1/0 | `arm64-no-framebuffer-gicv3-20261214-220853-436-b4fe9b44` | 114 / `2F569294986B7CC306B2D951027AA0FEE06B12BCC0213D5ACDE84EB771ABA004` |

- Dedicated F01 fixture profiles passed with real fixtures: x64 max/qemu64 `158/1/0` and `154/5/0`; ARM64 GICv3 baseline/no-framebuffer `117/0/0` and `116/0/0`. All captures retained the fixture-backed PASS markers.
- Scripted serial input passed on x64 (`155/2/0`, capture `serial-input-x64-20261214-220900-954-0953ba9c`) and on the unchanged ARM64 retry (`115/1/0`, capture `serial-input-ARM64-20261214-220952-604-ea705950`); both observed exact guest echo, concurrent serial logging, clean stream forwarding, and owned-process stop. Both required forced runner cleanup; graceful runner exit was not established.
- The first ARM64 serial-input attempt is retained as a reliability finding: `66/1/1`, capture `serial-input-ARM64-20261214-220924-980-f6eab681`, failed `[KTEST] thread join waits for target completion`. Its source and image hashes match the passing retry; the cause is unknown. The retry does not erase the failure.
- Existing deliberate-fault profiles passed: x64 max observed the expected page fault (`99/2/0`, capture `20261214-221118-699-max-604a5dc2`); ARM64 GICv3 baseline observed the expected vector-4 lower-guard fault (`103/1/0`, capture `arm64-baseline-gicv3-20261214-221154-769-da9e3861`).
- KR34 is closed for its shared x64/ARM64 scope. No new parity gap or follow-up task was introduced. The ARM64 thread-join reliability observation remains open; QEMU/QemuRunner transport success is not evidence of graceful runner shutdown. No commit or push was made.
