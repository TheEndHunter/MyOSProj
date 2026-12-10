# I05 — ARM64 exception entry and GIC

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** B03, I01, M03

**Wave:** 4 | **Status:** IMPLEMENTED_UNVALIDATED (GICv3/ACPI runtime path passes; GICv2 fallback and remaining acceptance checks are pending)

**Architecture scope:** `paired_backend`; ARM64 backend only. Provide guarded BSP exception/entry stacks using M03; do not emulate x64 TSS/RSP0/IST. The interrupts and guarded-stacks checkpoint gates remain incomplete until their related shared criteria pass.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: Architecture ARM64, InterruptArchitecture/Dispatcher, platform discovery and the guarded-stack contract from M03. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or x64 architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Add vector table, aligned EL1 stacks, ESR/FAR/ELR/SPSR and register capture
2. validate controller discovery and implement minimal acknowledge/EOI with spurious handling; prefer a usable GICv3 and fall back to a validated GICv2 backend when GICv3 is absent or unsupported
3. begin with synchronous diagnostic and timer IRQ
4. leave unsupported controller variants explicit
5. use guarded ARM64 BSP exception/entry stacks; keep their ownership and protection equivalent to the shared stack contract without recreating x64 RSP0/IST machinery

GICv1 is not part of this scope unless a supported target requires it. Do not silently fall back after a discovered controller fails operational initialization; report that failure explicitly.

## Implementation record

- Added a 2-KiB-aligned ARM64 EL1 vector table and a complete GPR, ELR/SPSR/ESR/FAR, FPCR/FPSR, and Q-register trap frame. Synchronous exceptions and other non-preempting vectors use a dedicated 16-KiB, 16-byte-aligned BSP exception stack. Vector-5 timer IRQ dispatch runs on the interrupted kernel thread's stack so its continuation can be safely suspended; the captured frame remains on that stack.
- The bounded FDT parser accepts a validated `arm,gic-v3` node with distributor and redistributor regions. If the FDT address is absent or unusable, bounded ACPI RSDP/XSDT/RSDT/MADT discovery locates GICD and GICR entries; this table-discovery helper is shared with CPU inventory. Initialization checks identity mappings, verifies the GIC architecture revision, selects the BSP redistributor by MPIDR affinity, wakes it, masks inherited interrupts, and enables only the virtual-timer PPI. GIC spurious IDs are returned without EOI; unexpected non-spurious IDs and synchronous exceptions fail-stop with serial diagnostics.
- Added a controlled SVC frame/resume diagnostic and an ARM Generic Virtual Timer backend using PPI 27. The timer re-arms, notifies timed waits, and requests scheduling; the scheduler saves the interrupt continuation in the thread context.
- The initial ARM64 QemuRunner profile used QEMU's default `-machine virt`, which generated a GICv2 FDT. Both profiles now request `virt,gic-version=3`. A later boot reported no FDT address despite successful ACPI MADT CPU inventory, so validated ACPI MADT GICD/GICR discovery was added as the FDT fallback. Subsequent runs confirmed ACPI discovery and exposed incorrect vector assumptions: the SVC test runs at current EL/SPx (slot 4), and IRQ delivery uses slot 5. Corrected SVC and AArch64 IRQ vector matching, and kept IRQs masked until the timer handler is registered and the kernel explicitly enables interrupts. The latest user QemuRunner log reports exception-frame capture/resume PASS, virtual timer IRQ delivery PASS, and the ARM64 diagnostic suite PASS. The GICD_PIDR2 correction and stage diagnostics remain in place.
- Required controller policy: prefer a firmware-validated GICv3 backend and use a validated GICv2 backend when GICv3 is not available. This fallback is a follow-up implementation requirement; the current code supports GICv3 only. Keep actual controller initialization failures explicit rather than masking them with fallback.
- Validation performed: the Kernel project build passed after the vector and IRQ-enable sequencing fixes. The latest user QemuRunner log confirms ACPI GICv3 selection, exception-frame capture/resume, virtual timer IRQ delivery, and the ARM64 diagnostic suite all PASS. ARM64 timer-preemption and full-suite PASS evidence has been provided. GICv2 fallback and full ARM64 trap-frame register-preservation coverage remain unverified; this does not describe x64, whose GPR/RFLAGS/stack and x87/SSE/AVX preservation tests pass.
- Limitations: GICv2 and other unsupported controllers remain unavailable; timer preemption is single-BSP only, with no SMP routing or per-CPU exception stacks. Other unexpected interrupt sources are intentionally fail-stop.


## Acceptance tests and evidence

- [x] Latest ARM64 boot log proves exception-frame resume and virtual timer IRQ delivery.
- [x] GICv3 is selected through the validated ACPI MADT path and exercised in QEMU.
- [ ] GICv2 fallback is implemented and a GICv2-configured QEMU/platform run proves selection when GICv3 is absent.
- [ ] Full ARM64 trap-frame register preservation tested (separate x64 GPR/RFLAGS/stack and x87/SSE/AVX tests pass).
- [ ] Guarded ARM64 BSP exception/entry stack lifetime and protections meet the common stack contract; then run an isolated lower-guard write against an ARM64 guarded thread stack and capture the expected fail-stop diagnostic through this exception path.
- [ ] no fake success on x64 or unsupported GIC.

- [x] Latest ARM64 diagnostic suite passes; timer-driven CPU-bound-thread preemption PASS.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#I05
- Design Driver Interface/Tasks/T29-arm64-build-boot-and-interrupt-backend.md
- OS Event Model Design/T18-arm64-vector-entry-gic-and-timer.md
