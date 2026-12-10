# Current baseline — MyOSProj

Reviewed revision: [`deedcfe96bd7508e6f178dcd3c72f38d84635527`](https://github.com/TheEndHunter/MyOSProj/commit/deedcfe96bd7508e6f178dcd3c72f38d84635527), 10 December 2026, 18:54:48 UTC. Original planning baseline remains `91232f6cdc160c54bfc637d217c10fdc7fe4d409` for provenance. Current authoritative [repository roadmap](https://github.com/TheEndHunter/MyOSProj/blob/deedcfe96bd7508e6f178dcd3c72f38d84635527/docs/ARCHITECTURE_ROADMAP.md), [execution roadmap](https://github.com/TheEndHunter/MyOSProj/blob/deedcfe96bd7508e6f178dcd3c72f38d84635527/docs/KERNEL_EXECUTION_ROADMAP.md), [manifest](https://github.com/TheEndHunter/MyOSProj/blob/deedcfe96bd7508e6f178dcd3c72f38d84635527/docs/task-manifest.json).

## Change summary

- 6 Dec: guarded x64 stack ownership, CPU inventory, BSP-local state/per-CPU descriptor groundwork; AP startup disabled. Consolidated roadmap expanded tasks from 111 to 162 before B09.
- 7–8 Dec: ARM64 VMM 40-bit VA support, kernel ranges/guarded stacks, EFI link/boot fixes, bounded handoff, SYS identity, optional font/LIBS, serial diagnostics.
- 9 Dec: ARM64 GICv3, exception entry, PL011/COM1 shared serial, virtual timer and preemption; schema-v2 x64/ARM64 parity policy and B09 added. Commit ee34755b noted a possible ImageBuilder regression (valid configurations no longer added to output list); verify in F01/B08 rather than assume fixed.
- 10 Dec e3017653: reservation, commit/decommit/protection, page queries, both-ISA thread-stack ownership and rollback diagnostics.
- 10 Dec 5ec838ec: B09 ARM64 baseline/no-framebuffer harness; strict results/provenance.
- 10 Dec deedcfe9: GICv2 and GICv3 validated controller selection, guarded BSP exception stacks, full supported ARM64 trap-frame/SVC resume, expected-fatal guard test, current I05 verified.

## Latest reported results (not independently rerun)

| Profile | PASS | SKIP | FAIL | Note |
|---|---:|---:|---:|---|
| x64 Debug max | 103 | 1 | 0 | suite PASS |
| x64 Debug qemu64, initial attempt | 94 | 3 | 1 | timer-preemption failure; do not discard |
| x64 Debug qemu64, isolated repeat | 100 | 4 | 0 | suite PASS; investigate intermittent failure |
| ARM64 Debug GICv2 | 41 | 0 | 0 | ACPI MADT selection, suite PASS |
| ARM64 Debug GICv3 | 41 | 0 | 0 | ACPI MADT selection, suite PASS |
| ARM64 B09 GICv3 baseline (earlier) | 38 | 0 | 0 | e3017653 |
| ARM64 B09 no framebuffer (earlier) | 37 | 0 | 0 | e3017653 |

Native VS 2026 MSBuild 18.14.0/MSVC 19.53.37019 x64/ARM64 Debug and Release Kernel builds reported PASS; D9025 and LNK4210 warnings remain. I05 evidence uses base 5ec838ec and tested working-tree diff hash, not an independently verified clean HEAD run. FDT path exists but latest runtime selected ACPI. Runtime tests are QEMU single CPU, not physical hardware or SMP. Exact commands, artifact hashes and provenance: [I05](https://github.com/TheEndHunter/MyOSProj/blob/deedcfe96bd7508e6f178dcd3c72f38d84635527/docs/Tasks/I05-arm64-exception-entry-and-gic.md), [M03](https://github.com/TheEndHunter/MyOSProj/blob/deedcfe96bd7508e6f178dcd3c72f38d84635527/docs/Tasks/M03-guarded-kernel-stacks.md), [B09](https://github.com/TheEndHunter/MyOSProj/blob/deedcfe96bd7508e6f178dcd3c72f38d84635527/docs/Tasks/B09-automate-arm64-kernel-regression-captures.md).

## Open boundaries

- M08 is verification required even if x64 BSP integration exists; M09 ARM64 scheduler-stack parity outstanding. M03/I05 do not close guarded-stack gate.
- I06/I07/I02 dispatch/context/acknowledgement remain open; external NMI and FDT-selected runtime evidence are not inferred from other tests.
- ARM64 timer preemption now demonstrated but S07 full scheduler parity remains pending.
- SMP AP/secondary startup, remote TLB shootdown and concurrent scheduling not enabled.
- User-mode execution, syscall entry/services and general R2/R3 isolation still gated.
- Native object/handle, IPC, shared-memory recovery, typed interop and GC coordinator remain later tasks, not claimed implemented.
- Full storage/driver/runtime support, writable filesystems and compatibility subsystems remain scoped in manifest.

## Verified task records

- **B01** — Restore reproducible build matrix: x64 historical build/baseline runtime; ARM64 Debug/Release build matrix recorded, runtime scoped to B03/B04.
- **B02** — Automate kernel regression captures: x64 automated max/qemu64 capture verified historically; B09 resolved ARM64 automation gap.
- **B03** — Fix ARM64 EFI build and boot baseline: ARM64 normal boot, VMM and applicable diagnostic suite recorded; no claim for every board or Release runtime.
- **B04** — Audit boot handoff and optional resources: ARM64 normal and no-framebuffer boots prove post-EBS entry/handoff/VMM/suite. x64 optional-font, no-LIBS and stale-map-key retry evidence recorded. Font and LIBS optional.
- **B05** — Freestanding CRT and dependency audit: 8506c1d4: x64 max 90 PASS/1 SKIP/0 FAIL; qemu64 87/4/0; ARM64 GICv3 25/0/0; CRT exactly-once and context diagnostics.
- **M01** — Virtual address range reservation: 8506c1d4 + recorded working-tree changes: x64 max 95/1/0; qemu64 92/4/0; ARM64 28/0/0. Native Debug/Release builds; reservation, mapped-release, boundary, older-clone tests.
- **B09** — Automate ARM64 kernel regression captures: e3017653: ARM64 QEMU 11.1.0 virt GICv3 cortex-a710 TCG 1 CPU baseline 38/0/0, no-framebuffer 37/0/0. Isolated QemuRunner staging, strict markers/SKIP rules, provenance; no AHCI exposed. x64 max 103/1/0, qemu64 100/4/0.
- **I01** — Exception and interrupt source catalogue: Historical x64 catalogue and normal-suite verification; unhandled-vector fatal fixture not run; retain scoped acceptance.
- **M02** — Commit, decommit and protection changes: 8506c1d4 + recorded M02 changes: x64 max 100/1/0, qemu64 97/4/0; ARM64 33/0/0. Both build matrices PASS; commit/decommit/protect/rollback tested.
- **M03** — Guarded kernel stacks: Both ISAs guarded thread-stack ownership, supervisor RW/NX, unmapped guards, non-alias, rollback and quiescent release. Latest x64 max 103/1/0; isolated qemu64 100/4/0; ARM64 GICv3 41/0/0. Isolated x64 vector 14 guard fault; ARM64 vector 4 FAR equals trigger under I05. Wider gate M08/M09 open.
- **I05** — ARM64 exception entry and GIC: 5ec838ec + final source diff 4E86A07B4B7C46FCC49F35F4B2A806EC20F8D1F0450543D5E2A1C8CC0F4E0EC3, now committed in deedcfe9. Native x64/ARM64 Debug/Release Kernel builds PASS. QEMU ARM64 GICv2 and GICv3 ACPI each 41 PASS/0 SKIP/0 FAIL; GPR/SP/PSTATE/FP-SIMD, SVC frame resume, BSP guard and timer IRQ/preemption. Isolated lower guard vector 4, FAR 0x0000007F80400000. x64 max 103/1/0; qemu64 initially 94/3/1 timer-preemption failure, isolated repeat 100/4/0. FDT selection not runtime-tested; one CPU, not EL0/SMP/hardware.
