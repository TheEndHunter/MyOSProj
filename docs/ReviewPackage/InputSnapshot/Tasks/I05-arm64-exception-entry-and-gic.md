# I05 — ARM64 exception entry and GIC

**Repository checkpoint:** `deedcfe96bd7508e6f178dcd3c72f38d84635527` (2026-12-10 18:54:48 UTC)

**Status:** VERIFIED  
**Prerequisites:** B03, I01, M03  
**Unverified prerequisites:** None  
**Wave:** 4  
**Architecture scope:** `paired_backend` — ARM64  
**Parity tracking links (not dependencies):** I01, I07, M08  
**Canonical task:** [`docs/Tasks/I05-arm64-exception-entry-and-gic.md`](https://github.com/TheEndHunter/MyOSProj/blob/deedcfe96bd7508e6f178dcd3c72f38d84635527/docs/Tasks/I05-arm64-exception-entry-and-gic.md)

Read [agent contract](../AGENT-CONTRACT.md) and the matching entry of the repository `docs/task-manifest.json` first. The repository task and schema-v2 parity scope override this dispatch copy.

## Scope supplement

ARM64 GICv2/v3 and BSP exception stack acceptance verified; no x64 TSS emulation.

## Recorded evidence

5ec838ec + final source diff 4E86A07B4B7C46FCC49F35F4B2A806EC20F8D1F0450543D5E2A1C8CC0F4E0EC3, now committed in deedcfe9. Native x64/ARM64 Debug/Release Kernel builds PASS. QEMU ARM64 GICv2 and GICv3 ACPI each 41 PASS/0 SKIP/0 FAIL; GPR/SP/PSTATE/FP-SIMD, SVC frame resume, BSP guard and timer IRQ/preemption. Isolated lower guard vector 4, FAR 0x0000007F80400000. x64 max 103/1/0; qemu64 initially 94/3/1 timer-preemption failure, isolated repeat 100/4/0. FDT selection not runtime-tested; one CPU, not EL0/SMP/hardware.

## Action

Do not reimplement this task or mark it pending. Preserve the scoped acceptance record and run applicable regressions when dependent work changes it. Exact commands, source diffs and artifact hashes are in the canonical task. A historical PASS is not a fresh run.
