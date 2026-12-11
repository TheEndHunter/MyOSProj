# I02 — Source-aware IRQ acknowledgment

**Baseline:** `f5299069c9b3d3c7a3d987b0cdf84883a9715f3b`

**Prerequisites:** I01, I06, I07

**Wave:** 6 | **Status:** VERIFIED (shared x64/ARM64 scope)

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Implementation and verification

The existing source descriptors, source-to-vector registry, vector allocator, completion plan, APIC/GIC operations, and AHCI MSI integration were retained. Completion now fails closed: if a required source mask fails, it does not issue EOI; x64 stops on an unmaskable unknown APIC source rather than returning to a potential interrupt storm. AHCI unregisters its allocated handler vector if MSI message/configuration setup fails.

## Acceptance tests

- [x] Source registry diagnostics verify distinct hardware IDs and vectors, duplicate rejection, source metadata, reserved-vector rejection and allocation exhaustion/reuse without a leaked allocation.
- [x] Fake controller traces assert exact pending-read, mask and EOI counts and ordering for edge, cleared-level, uncleared-level and unknown sources. A failed mask produces no EOI. Spurious/no-delivery paths produce no mask or EOI; GIC reads IAR to identify the special spurious ID but issues no EOIR.
- [x] x64 software `INT` delivery is distinguished from APIC in-service delivery; exceptions and the reserved syscall path do not enter IRQ completion. Synthetic trap/dispatch diagnostics pass on both architectures.
- [x] x64 QEMU AHCI MSI delivery, DMA read, local timer preemption and the source-aware diagnostic pass. Timer dispatch records work under the IRQ and only invokes deferred scheduling after APIC EOI and interrupt-context exit.
- [x] ARM64 GICv2 and GICv3 selection, timer-PPI completion/preemption, core-owned PPI rejection, SPI registration and the same source-aware fake-controller diagnostic pass.
- [x] x64 `max` and `qemu64` regressions pass repeatedly. ARM64 GICv2 and GICv3 baseline/no-framebuffer captures pass. The B02/B09 harness self-test passes.

## Build and runtime evidence

- Source baseline: `f5299069c9b3d3c7a3d987b0cdf84883a9715f3b` plus the uncommitted I02 source diff. Native MSBuild 18.14.0 `Rebuild` passed for `Kernel\Kernel.vcxproj` in x64 Debug/Release and ARM64 Debug/Release with `SolutionDir=A:\Dev\Projects\MyOSProj\`. Existing D9025 and LNK4210 warnings remain. SHA-256: x64 Debug `603F6D66E936AB2C4A3A5F95D2BA16CD5E5E3098A07FBE33E89BC1E3A8D2F315`, x64 Release `6476698B4242E3DE72101FA4161092442D4B5813AAD75613FFEF1D05D2380654`, ARM64 Debug `1F79235F08F276C752BB9EA5B607068380FF955AC89DA89564F58EF1B67DB08E`, ARM64 Release `39296385918063EDAF75B0152139D26E0CC42A666453ECAD20D4C94B4AD1BAF2`.
- `Tests\run-kernel-regression.ps1 -SelfTest`: PASS for both architectures, including required markers, PASS/FAIL, missing-marker, timeout, conditional/unsupported SKIP and expected-fatal handling.
- x64 QEMU 11.1.0, TCG, one CPU, final Debug image: three `max` runs each 113 PASS / 1 expected unsupported SKIP / 0 FAIL, and three `qemu64` runs each 110 PASS / 4 expected unsupported SKIPs / 0 FAIL. All six full-suite captures pass. Run IDs: `20261211-164526-386-max-7dd888c4`, `20261211-164541-391-max-47d5af93`, `20261211-164556-296-max-4f889bc3`; `20261211-164613-593-qemu64-692c6167`, `20261211-164628-097-qemu64-d8128da3`, `20261211-164643-651-qemu64-f19a4762`.
- ARM64 QemuRunner, `virt`, one CPU: GICv2 baseline/no-framebuffer each 50/0/0 and 49/0/0; GICv3 baseline/no-framebuffer each 50/0/0 and 49/0/0. All four full-suite captures pass the source-aware policy, GIC selection and local timer diagnostics. Run IDs: `arm64-baseline-gicv2-20261211-164526-580-6ddc3be7`, `arm64-no-framebuffer-gicv2-20261211-164531-174-6c5baf26`, `arm64-baseline-gicv3-20261211-164708-107-d9334a76`, `arm64-no-framebuffer-gicv3-20261211-164712-289-e1db0c54`.
- Retained earlier failures: `20261211-101937-915-max-08633f76` (31 PASS / 3 FAIL) and `20261211-101939-588-qemu64-281a7287` (55 PASS / 2 FAIL). Their failures were the x87/SSE and extended-state diagnostics, not the source-aware IRQ marker. These captures remain preserved; the later clean repeated runs are current evidence, not proof that the earlier unrelated failure's root cause was resolved.

## Architecture limits and remaining gaps

- x64 APIC EOI is controller-global and succeeds only for an APIC in-service vector. The APIC backend cannot independently mask an unknown vector's originating device; that case is fail-stop with no EOI. Known MSI delivery and AHCI completion are exercised on QEMU.
- GICv2/v3 hardware timer PPI completion is exercised. QEMU ARM64 exposes no AHCI function (five PCI functions, zero AHCI); actual external-device SPI delivery and hardware level-triggered-source behavior were unavailable. Level/unknown/mask-failure semantics are covered by the ordered fake-controller diagnostic, not claimed as physical-device runtime tests.
- Runtime is single-CPU QEMU TCG; physical hardware and concurrent SMP scheduling are not validated. No SMP, work queues, user-mode execution or syscall services were started.

## Stop rules

I02 stops at source-aware IRQ acknowledgment. Keep the `interrupts` checkpoint closed only while I01/I05/I06/I07/I02 remain verified. P09 is a proposal only; no CPU inventory/topology implementation began. No commit or push without explicit permission.
