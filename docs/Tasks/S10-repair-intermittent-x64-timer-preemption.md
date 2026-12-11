# S10 — Repair intermittent x64 timer-preemption regression

**Baseline:** `b092b47a1370c64d3b011487464aba43ce800e7d`

**Prerequisites:** S01, M09

**Wave:** 5 | **Status:** VERIFIED (x64 paired-backend scope)

**Architecture scope:** `paired_backend`; x64 regression only. ARM64 timer preemption remains governed by S01/I05 and is not modified here. If the repair changes shared scheduling policy, expand the task scope and validate both primary architectures.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and source anchors

Repair the intermittent failure of `timer preemption preserves GPRs, RFLAGS, and stack state while both CPU-bound threads progress` without weakening its register, flags, stack, or peer-progress requirements. Source anchors: `Kernel/Kernel.cpp` `RunAsyncPreemptionDiagnostics`, `AsyncRegisterDiagnosticState`, and `LibKernel/System/Interrupts/InterruptStubsX64.asm` `RunAsyncRegisterDiagnostic`.

The retained failure at `%LOCALAPPDATA%\MyOSProj\I05\final-x64-current-build\20261210-182847-837-qemu64-d91134e7` reports 94 PASS / 3 unsupported SKIP / 1 FAIL. Both register and stack results were 1, saved RFLAGS contained CF/DF, both counts reached 30,000,000, and the peer-progress snapshots were `0x1C9C380/0`. The isolated retry at `%LOCALAPPDATA%\MyOSProj\I05\final-x64-recheck\20261210-182915-569-qemu64-749608ce` passed 100 PASS / 4 unsupported SKIP / 0 FAIL. Both historical captures remain retained; the retry alone was not treated as resolution. Existing S01 and I02 scopes did not fully cover this specific peer-progress diagnostic failure.

## Root cause and repair

The old assembly sampled the peer counter immediately after the 30,000,000-iteration GPR loop, before its separate 30,000,000-iteration RFLAGS loop. The threads had no rendezvous. The retained failure therefore recorded a phase-boundary snapshot, not evidence that the peer failed to progress during the complete CPU-bound diagnostic; the other register, flags and stack assertions passed. The test did not establish a production timer or scheduler defect.

The x64 debug diagnostic now marks each thread ready and uses a bounded 30,000,000-iteration rendezvous. Failure to observe the peer records a failed barrier and flows into the existing failing assertions rather than hanging or passing. Peer progress is sampled after the complete flags workload. Existing GPR, RFLAGS, stack, count, peer-progress and asynchronous extended-state checks remain enabled. No production timer, interrupt or scheduler behavior changed. The separate historical `CpuHaltForever`/pending-APIC-vector QMP stall recorded in `ARCHITECTURE_ROADMAP.md` is not shown to be the same issue and remains a distinct, unverified concern.

## Implementation steps

1. Reproduce and explain the captured asymmetry from source and runtime evidence; distinguish a production timer/scheduler defect from a timing-sensitive diagnostic setup.
2. If the diagnostic starts the CPU-bound phases in schedule-order-dependent fashion, add a bounded, explicit two-thread rendezvous before the measured phase. A missing peer must fail explicitly rather than hang or pass; preserve all existing register, RFLAGS, stack and timer-preemption checks.
3. If synchronized validation still exposes a production failure, repair the root cause in the narrowest responsible x64 backend while preserving the common API and ownership contracts. Do not mask the failure by retrying, relaxing assertions, or disabling preemption.
4. Run repeated current-source validation on x64 QEMU `max` and `qemu64`. Retain every capture, including failures, with artifact hashes and exact commands.

## Acceptance tests

- [x] Root cause is supported by the retained failure evidence and source-level explanation; the repair addresses the diagnostic phase-boundary race without claiming a production scheduler defect.
- [x] The bounded rendezvous fails if a peer is absent, and the final peer-progress sample requires both CPU-bound threads to progress during the complete timed workload.
- [x] Existing GPR, RFLAGS, stack, async extended-state and timer diagnostics remain enabled and pass.
- [x] Ten independent x64 `qemu64` and five independent x64 `max` current-source captures pass with the M08/M09/S01 markers and zero KTest failures. Logs and per-run command files are retained.
- [x] x64 Debug/Release builds pass. ARM64 is not required for this x64-only diagnostic repair; no shared scheduler semantics changed.

## Build and runtime evidence

- Source revision: `b092b47a1370c64d3b011487464aba43ce800e7d` plus the current uncommitted source changes. Native MSBuild 18.14.0 `Rebuild` passed for `Kernel\Kernel.vcxproj`, x64 Debug and Release, using `A:\Programs\Microsoft Visual Studio\18\Insiders\MSBuild\Current\Bin\amd64\MSBuild.exe`. Existing D9025 (`/sdl` overridden by `/GS-`) and LNK4210 (`.CRT` section) warnings remain; there were no build errors. Debug `SYS\Kernel.bin` SHA-256: `DD52D186F57E627210259E316D33B2BD215AA36F7A03AF23ADE97725A9A036C8`; Release: `665111EC0E4D5F110565BF0DA405FEFF28F3C7F217022FDB05730DA194CC6272`.
- Final runtime command used QEMU 11.1.0, x64 TCG, one CPU, and `Tests\run-kernel-regression.ps1` with `-ImageDirectory .\bin\x64\Debug`, the x64 Debug OVMF directory, `-TimeoutSeconds 180`, and `-CpuModels @('qemu64' x10, 'max' x5)`. All runs used the Debug image hash above.
- `qemu64`: 10/10 runs each 104 PASS / 4 unsupported SKIP / 0 FAIL. Run IDs: `20261211-090918-694-qemu64-f7752c91`, `20261211-090936-172-qemu64-97cfc663`, `20261211-090950-708-qemu64-aae70662`, `20261211-091005-243-qemu64-650164ed`, `20261211-091022-645-qemu64-282afd97`, `20261211-091037-142-qemu64-e2ca834d`, `20261211-091051-678-qemu64-495f2cdf`, `20261211-091109-219-qemu64-ac6c4ae7`, `20261211-091123-703-qemu64-cc586a8c`, `20261211-091138-152-qemu64-2cef7aeb`.
- `max`: 5/5 runs each 107 PASS / 1 unsupported SKIP / 0 FAIL. Run IDs: `20261211-091155-520-max-908340f3`, `20261211-091209-989-max-892d7b3d`, `20261211-091224-540-max-01c4cca5`, `20261211-091241-717-max-314f58dd`, `20261211-091256-264-max-aa96040f`.
- Every final serial passed the timer-preemption, guarded RSP0/IST, guarded scheduler-stack and persistent-worker diagnostics. Logs and command files are under `%LOCALAPPDATA%\MyOSProj\S10\x64-debug-final-build`. The original failure and retry remain under the I05 capture paths above. Runtime is single-CPU QEMU TCG only; physical hardware and SMP are not validated.
- ARM64 is `NOT_REQUIRED_FOR_TASK`: only x64 debug assembly and diagnostics changed. ARM64 timer/exception behavior remains covered by I05; no cross-architecture behavior or security contract changed.

## Execution and stop rules

- Verify S01/M09 prerequisites and preserve the historical failed and successful captures.
- Do not claim resolution from a successful retry or compilation alone. Report the exact failure mechanism, repeat counts, all failure captures, tested image hash, and remaining hardware/runtime limits.
- Do not modify the IRQ source-aware EOI contract as a substitute for evidence; I02 remains a separate task.
- No commit or push without explicit permission.
