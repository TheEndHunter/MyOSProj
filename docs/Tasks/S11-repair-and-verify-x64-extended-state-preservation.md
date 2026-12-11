# S11 — Repair and verify x64 extended-state preservation

**Reviewed baseline:** `c13670b06995bd59139f265214627e36dda03f87`

**Prerequisites:** I02, I07, M09, S02, S10 (all VERIFIED)

**Wave:** 7 | **Status:** VERIFIED (x64 paired-backend scope)

**Architecture scope:** `paired_backend`; required implementation/runtime architecture is x64. Audit ARM64 diagnostics for ordinary-ABI correctness; do not rewrite or claim new ARM64 behavior unless shared kernel code is changed.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and hypotheses

Repair and verify the x64 FXSAVE/XSAVE context and interrupt-preservation diagnostics without weakening enabled-state assertions, disabling supported features, or treating a successful retry as resolution of historical failures.

I02 retained failing x64 captures `20261211-101937-915-max-08633f76` and `20261211-101939-588-qemu64-281a7287`, whose failures included x87/SSE and extended-state diagnostics. S02 records that these diagnostics did not recur in its successful captures but does not establish a root cause. Treat the following as hypotheses to test, not conclusions:

- `RunThreadExtendedStatePattern` places volatile XMM/YMM and x87 data state across an ordinary C++ callback; compiler-generated changes permitted by the Microsoft x64 ABI could create false failures.
- `ClobberKernelExtendedState` uses `vzeroall` across an ordinary C++ call boundary; this may violate preservation of nonvolatile XMM6-XMM15. Its `fninit` may also change nonvolatile x87 control state.

No production-state defect is presumed until contract-correct diagnostics and runtime evidence establish one.

## Findings and implementation

- The Microsoft x64 ABI does not preserve volatile GPRs, XMM0-XMM5, x87 data registers, MXCSR status flags or YMM upper lanes across an ordinary C++ call. The old callback-based state pattern could therefore report a failure without a context-switch defect. `ClobberKernelExtendedState` also used `vzeroall`, which cleared the nonvolatile low lanes of XMM6-XMM15. The revised ordinary-call diagnostic tests only nonvolatile GPRs, XMM6-XMM15 low lanes, x87 control word, MXCSR control bits, stack preservation and the required clear direction flag. The intentional clobber now changes only caller-volatile vector/data state and preserves ABI control state.
- Cooperative `Yield` checks remain separate and use the same ABI-preserved-state pattern. The asynchronous GPR/RFLAGS/stack and x87/SSE/MXCSR/AVX tests now use controlled assembly workloads with no intervening C++ calls; both peers rendezvous before the measured loops and must show peer progress after completion. RFLAGS is compared as a complete captured value, not just selected CF/DF bits.
- New-thread entry is tested by assembly before a C++ prologue: x87 control/status/tag, MXCSR, XMM0-XMM15 and, when AVX is enabled, all YMM state must be initialized. Bounded assembly-only handshakes keep the first thread's seeded xstate live until the second thread has inspected its own initial state; timeout paths fail the relevant result instead of hanging. AVX-only feature gating uses AVX instructions; AVX2-only `vpxor`/`vpcmpeqd` instructions were removed rather than broadening the CPU feature requirement.
- The x64 state-storage audit found the existing 64-byte-aligned `CpuContextX64::ExtendedState[832]` sufficient for the enabled x87/SSE/AVX XSAVE layout; its x87/SSE fallback uses the 512-byte FXSAVE image. Interrupt and context-switch areas are aligned, the 64-byte XSAVE header is cleared, XCR0/feature masks are explicitly bounded to x87/SSE/optional AVX, and new contexts initialize FCW/MXCSR and zero state. No production context-switch or interrupt-save policy was changed.
- ARM64 audit: the exception-frame diagnostic seeds and validates X0-X30, SP, PSTATE, FPCR/FPSR and Q0-Q31 in assembly around an SVC exception, which correctly requires the exception path to preserve all interrupted state. ARM64 cooperative diagnostics check stack/context behavior and do not assert volatile FP/SIMD values across ordinary C++ calls. No analogous invalid ordinary-ABI assumption was found; ARM64 files were not changed.
- The assembly-only asynchronous xstate diagnostic returns independent result bits (x87 `1`, SSE `2`, AVX `4`). Its first C++ integration still compared each result to boolean `1`, so a successful `7/7` result was incorrectly reported as failure. The aggregation now checks the x87/SSE bits and optional AVX bit independently; a subsequent user-provided x64 run reports both asynchronous state diagnostics and the x64 suite as PASS.
- The first new qemu64 probe (`20261211-184600-480-qemu64-0baac3f3`) is retained and failed two asynchronous state result lines. Its assembly state bits were `3/3` and both workloads completed, but peer snapshots were `0/0`: the diagnostic read the peer's snapshot slot instead of its progress counter. That test-only offset was corrected. This intermediate capture is not counted as current-source acceptance evidence and does not explain the historical I02 x87/SSE failures. The follow-up qemu64 probe (`20261211-184635-746-qemu64-c423a1e0`) and max probe (`20261211-184657-866-max-4d178059`) passed before the final AVX2-gate audit; later probes and repeated final captures are recorded below.
- The first repeated run after adding the deterministic fresh-thread handshake retained another qemu64 failure (`20261211-185334-443-qemu64-ab3938d1`): x87/SSE state result bits were `3/3`, both progress counters reached 30,000,000, but the peer-finish snapshots were `0x1C9C380/0`. The first finishing thread could sample before its peer completed. This was a diagnostic phase-boundary race, not a failed xstate comparison. A bounded assembly-only finish rendezvous now requires both CPU-bound workloads to complete before either peer-progress sample is taken; timeout fails the diagnostic. This capture is not counted toward final acceptance, and the partial batch was retained without retrying it as a pass.

## Implementation steps

1. Read the retained I02 and S02 records and inspect x64 interrupt entry/resume, CPU feature setup, thread context initialization/switching, extended-state diagnostics, and ARM64 exception/context diagnostics.
2. Separate ordinary ABI preservation, cooperative context switching, and asynchronous interrupt/timer-preemption preservation. Ordinary C++ call diagnostics may assert only ABI-preserved state. Use controlled assembly workloads with no intervening C++ calls to assert volatile GPR/SIMD/x87 state across asynchronous preemption.
3. Make the intentional interrupt-handler clobber obey the Microsoft x64 ABI while still clobbering the caller-volatile state needed by the interrupt-preservation diagnostic. Verify nonvolatile GPR/SIMD and x87/MXCSR control state at an ordinary call boundary.
4. Exercise every enabled x64 state component: GPRs, applicable RFLAGS bits, RSP/stack, x87 data/control state, XMM0-XMM15, MXCSR, and AVX YMM upper halves when enabled. Verify new thread contexts begin with architectural initial x87/SSE/MXCSR/AVX state and do not inherit another thread's residual extended state.
5. Audit and, only if needed, repair FXSAVE/XSAVE sizes, alignment, XCR0/feature masks, header initialization and restore paths. Preserve existing explicit feature gating and fallback behavior.
6. Run x64 Debug/Release builds and at least ten independent current-source QEMU TCG captures for each of `qemu64` and `max`. Preserve every capture, including failures; do not suppress a failure or count a retry as proof. ARM64 Debug/Release and GICv2/GICv3 runtime validation are required if shared kernel behavior changes.

## Acceptance criteria

- [x] ABI, cooperative-switch, and asynchronous-preemption diagnostics have independent, valid contracts and distinct KTest results.
- [x] No ordinary C++ callback is used to assert volatile GPR, x87 data, XMM0-XMM5, or YMM upper-lane preservation.
- [x] Asynchronous x64 workloads hold tested volatile state in controlled assembly across actual timer preemption without unrestricted C++ calls; both CPU-bound peers make progress in the rebuilt-source probes.
- [x] Enabled x64 GPRs, RFLAGS, stack, x87, SSE, MXCSR, XSAVE and AVX state are tested as applicable. Unsupported optional CPU features remain explicitly disabled/skipped, not reported as pass.
- [x] New thread contexts are verified to start from safe architectural extended-state initialization and do not expose another thread's residual xstate.
- [x] FXSAVE/XSAVE storage size/alignment, state masks, initialization and restoration are verified without weakening the feature gate.
- [x] ARM64 ABI-boundary audit is recorded; no established ARM64 functionality is rewritten without a demonstrated defect.
- [x] x64 Debug/Release builds pass. Ten `qemu64` and ten `max` independent current-source captures pass the required diagnostics; all failed captures and their findings remain preserved.
- [x] No shared kernel behavior changed; ARM64 Debug/Release and GICv2/GICv3 runtime regressions are not required for this x64-only diagnostic repair.

## Build and runtime evidence

Current source is based on reviewed commit `c13670b06995bd59139f265214627e36dda03f87`. After adding the bounded fresh-thread and finish rendezvous handshakes, native x64 Debug and Release builds passed with MSBuild 18.14.0-1.26580.1. Commands used:

```text
MSBuild.exe Kernel\Kernel.vcxproj /t:Build /p:Configuration=Debug /p:Platform=x64 /p:SolutionDir=A:\Dev\Projects\MyOSProj\ /m /v:minimal
MSBuild.exe Kernel\Kernel.vcxproj /t:Build /p:Configuration=Release /p:Platform=x64 /p:SolutionDir=A:\Dev\Projects\MyOSProj\ /m /v:minimal
```

- Final Debug `Kernel.bin` SHA-256: `428A5FE0C36866F25C63C4DBF26526664FEFF9D75D51D6EDE99DAA8614B8B44D`.
- Final Release `Kernel.bin` SHA-256: `ECC37C3B319C9CED99C7CD670BE30F790B1840837F4D4674FD79BD992D757CBF`.
- Final modified-source SHA-256: `Kernel\Kernel.cpp` `7E14A37DFD10DF1E6EE6A3A4906B0097013A9CF2B6F252F90DF37F1118B9B261`; `LibKernel\System\Interrupts\InterruptStubsX64.asm` `51AD77AEB7CCACD990D1FBD9FFD7BABC552DBC0C487CDA9EB2666EBCDB54EAAF`.
- `Tests\run-kernel-regression.ps1 -SelfTest` passed, including required-marker, timeout, feature-SKIP and unexpected-SKIP checks.
- Final-source runtime used QEMU emulator 11.1.0, TCG, q35, one virtual CPU, and the x64 Debug image. Ten independent `qemu64` captures all passed 122 PASS / 5 expected unsupported SKIP / 0 FAIL: `20261211-185643-565-qemu64-1bb8dfb2`, `20261211-185701-693-qemu64-917ef157`, `20261211-185716-758-qemu64-24302f86`, `20261211-185735-088-qemu64-8a5e69ae`, `20261211-185750-423-qemu64-36a68b86`, `20261211-185812-466-qemu64-f9e0a650`, `20261211-185827-769-qemu64-ee01a6fd`, `20261211-185845-727-qemu64-52e59de1`, `20261211-185900-782-qemu64-e0b8d51e`, and `20261211-185918-793-qemu64-a1a1bbfd`.
- Ten independent `max` captures all passed 126 PASS / 1 expected unsupported SKIP / 0 FAIL: `20261211-185937-337-max-e6672708`, `20261211-185956-507-max-5a7ec286`, `20261211-190011-673-max-3819bad0`, `20261211-190029-684-max-f4225871`, `20261211-190044-892-max-28f61e5f`, `20261211-190106-776-max-15e33d61`, `20261211-190122-094-max-6a51566c`, `20261211-190140-021-max-a58893e1`, `20261211-190155-069-max-44960788`, and `20261211-190212-982-max-b04e696a`.
- qemu64's five expected SKIPs are the XSAVE/AVX cases under its FXSAVE/no-AVX profile and invariant-TSC validation using HPET; max's one expected SKIP is invariant-TSC validation using HPET. All unexpected-SKIP counts are zero. Artifacts and serial logs are retained under `%LOCALAPPDATA%\MyOSProj\S11\x64-debug-verified-qemu64-01`, `x64-debug-verified-qemu64-02`, `x64-debug-verified-max-01`, and `x64-debug-verified-max-02`.
- Historical I02 failures and both diagnostic-only failures are retained and described above; they are not counted as passes. The later full 10+10 current-source set passes after the peer-snapshot and bounded finish-rendezvous corrections. Existing D9025 (`/sdl` overridden by `/GS-`) and LNK4210 (`.CRT` section) warnings are non-fatal; both builds succeeded.

### Supplemental user-provided runtime observations

- The supplied x64 console output reports PASS for the x87/SSE asynchronous-switch diagnostic, AVX YMM asynchronous-switch diagnostic, and x64 kernel diagnostic suite. It includes one invariant-TSC SKIP because HPET provided the reliable clock source. The run ID, CPU profile, and source hash were not supplied, so this observation is supplemental and is not counted toward the recorded 10 `qemu64` plus 10 `max` captures.
- The supplied ARM64 console output selected the GICv3 backend and reports PASS for the ARM64 kernel diagnostic suite, timer preemption, and exception-frame state preservation; no KTEST SKIP or FAIL is shown. GOP mode-query and ATA PIO unsupported notices are platform/device messages, not KTEST failures. The run ID and build provenance were not supplied; this is supplemental evidence only and does not change ARM64's `NOT_REQUIRED_FOR_TASK` status for S11.

## Architecture limits and stop rules

- x87, SSE, XSAVE and AVX are x64-specific mechanisms; AVX is enabled only when validated CPU/OS state support permits it. The qemu64 profile may legitimately use the FXSAVE path and skip AVX.
- Runtime is QEMU TCG/single-CPU unless later evidence explicitly covers other environments. Do not claim physical-hardware or SMP validation.
- ARM64's native exception/context preservation is audited for invalid ordinary-ABI assumptions but is outside the required implementation/runtime scope unless shared behavior changes.
- Do not implement S05, SMP, CPU inventory, user-mode execution, kernel work queues or syscall services. Stop at S11.
