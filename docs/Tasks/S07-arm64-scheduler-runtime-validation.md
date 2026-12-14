# S07 — ARM64 scheduler runtime validation

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** S02, I05

**Wave:** 5 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: ARM64 CpuArchitecture and ThreadManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. After B03/I05, run cooperative context test before enabling timer preemption
2. verify Q0-Q31, FPCR/FPSR, DAIF and stack alignment
3. implement validated idle/wakeup and timer integration, then asynchronous frame switching as distinct step within this task
4. keep SVE/SME disabled


## Acceptance tests and evidence

- [ ] ARM64 cooperative and preemptive tests each recorded separately.
- [ ] no enabled async path until preservation/deferral tests pass.
- [ ] unsupported features rejected.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Current validation checkpoint — partial, not verified (2026-12-14)

- Prerequisites S02 and I05 are `VERIFIED`. ARM64 Debug/Release Kernel builds passed in the current-source D2 build matrix; the later D4 changes touched the regression harness and documentation, not kernel sources. No S07 status promotion is made.
- Ran `Tests\run-kernel-regression.ps1 -Architecture ARM64 -GicVersion <2|3> -Arm64Profiles @('baseline','no-framebuffer') -TimeoutSeconds 180` twice per GIC version. All eight independent boots pass: each baseline is 114 PASS/1 expected SKIP/0 FAIL; each no-framebuffer profile is 113/1/0. The repeated complete ordered KTEST sequences match within every profile. All runs positively select the requested GIC and pass the cooperative thread create/yield/reap, context suspend/resume, guarded stack ownership, stack release after quiescence, CPU-bound timer preemption, and exception-frame GPR/SP/PSTATE/FP-SIMD preservation diagnostics.
- Run IDs: GICv2 baseline `arm64-baseline-gicv2-20261214-223751-526-001bbe75`, no-framebuffer `arm64-no-framebuffer-gicv2-20261214-223754-562-1dc4eb7e`; repeat baseline `arm64-baseline-gicv2-20261214-223807-803-94fd9869`, no-framebuffer `arm64-no-framebuffer-gicv2-20261214-223810-610-816ca072`. GICv3 baseline `arm64-baseline-gicv3-20261214-223759-676-4f4875cf`, no-framebuffer `arm64-no-framebuffer-gicv3-20261214-223802-706-72a991b3`; repeat baseline `arm64-baseline-gicv3-20261214-223815-265-f7e2d4cf`, no-framebuffer `arm64-no-framebuffer-gicv3-20261214-223818-259-739b426e`.
- All eight captures use source revision `3b3eaafb361f5fc4666dc44cd9298fb3d8c470a6`, source-diff SHA-256 `5B564366A7A7617DF204D6C8D53E0961F3D7F405EAC15FE84AE48785D4BC245F`, `Kernel.bin` SHA-256 `15B1AB0019391436317CE1FD62C010436DFF6D5AEF52AAA4AF52011B4F13FF00`, and `BOOTAA64.efi` SHA-256 `41853827622EE862AF32C30A4C063C2A224641D293B8151B12828A475EE09D05`. Runtime is QEMU TCG, one CPU; it is not SMP or physical-hardware validation.
- The retained earlier F02/F01 combined capture `arm64-no-framebuffer-gicv3-20261214-191512-264-4592ac87` failed the ARM64 thread-stack-quiescence and cooperative create/yield/reap diagnostics (46 PASS/0 SKIP/2 FAIL), then logged an exception with ELR `0`. The failures occurred before the F01 storage checks; the same-profile retry `arm64-no-framebuffer-gicv3-20261214-191527-377-f0a23c2a` passed. The failed run and retry have identical harness SHA-256 `9498ADEFEA2FCC9D79C1ED3DA858EB4C810BF2B92033C37B134F57A7DAD85386`, source revision/diff, `Kernel.bin` SHA-256 `3256D97B235F362E284EFF62AE1478F297D0137CB0268705EEC3963FE032DE98`, and `BOOTAA64.efi` SHA-256 `C34EAF9AB00D905E604646944AE4434DBE3B8DC6EE97A1015E330DA6BBE70F78`. Thus no changed-script fix explains the retry; the guest-side failure was non-reproducible, but its cause and resolution are not established and it remains an open reliability finding despite the eight current-source passes.
- Coverage remains incomplete: the shared `reschedule is deferred while a spinlock is held and honored after release` diagnostic currently runs only in the x64 preemption suite, not ARM64. ARM64 context-switch assembly saves/restores DAIF, FPCR, FPSR and Q0-Q31; current exception-frame tests validate full FP/SIMD and PSTATE preservation, but there is no separate runtime assertion of those values across a scheduler context-switch boundary. Context initialization aligns SP to 16 bytes and rejects unaligned incoming SP; no dedicated runtime stack-alignment marker exists. SVE/SME remain unsupported and are not enabled; runtime feature-specific SVE/SME tests are unavailable.

S07 therefore remains `VERIFICATION_REQUIRED` / `PARTIAL`. Do not start SMP or dependent user-mode execution based on these results. Close the historical reliability finding and satisfy the missing ARM64 deferral/context-state acceptance before promoting the task.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#S07
- OS Event Model Design/T17-arm64-boot-and-cooperative-runtime-validation.md
