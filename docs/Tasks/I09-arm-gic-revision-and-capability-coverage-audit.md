# I09 — ARM GIC revision and capability coverage audit

**Baseline:** `cf9b7fdf1d972720b37606ff4dd3be476ec403e8` | **Prerequisites:** I02, I05 | **Wave:** 8 | **Status:** VERIFIED (ARM64 design-only)
**Architecture scope:** `architecture_planning`; ARM64 controller design only.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Audit the existing ARM64 interrupt-controller discovery and backend against the GICv2, GICv3.0-3.3, GICv4.0-4.2, and future GICv5 architecture families before SER07. Separate architecture revision from capabilities actually discovered, accessible, and enabled by firmware/platform. Preserve GICv2 and the existing GICv3 physical path. This task changes documentation only; it does not claim GICv3.1 extended-ID, GICv4, GICv5, LPI/ITS, or virtual-interrupt implementation or runtime validation.

## Coverage findings

| Area | Current behavior and gap |
|---|---|
| GICv2 | Existing distributor and CPU-interface path is preserved. The single-security-state path selects Group 1 and configures `AckCtl`; the local virtual-timer PPI and GICv2 QEMU profiles are covered by I05. External SPI target routing and a per-source priority policy are not provided by the current architecture interface. |
| GICv3.0 | ACPI/FDT discovery selects the GICv3 register path. `GICD_PIDR2.ArchRev` is accepted when it reports 3; redistributor discovery matches the current CPU affinity and honors `GICR_TYPER.Last` and the advertised frame stride. Baseline timer and physical-interrupt behavior has GICv3 QEMU evidence under I05/I02. This does not establish extended-ID, ITS, or external-SPI target-routing support. |
| GICv3.1-3.3 | The current code does not discover the extended capability fields or access the EPPI/ESPI register banks. GICv3.1+ extended PPIs and SPIs must be capability-gated; later minor revisions must not be inferred from the current `ArchRev` check. |
| GICv4.0-4.2 | At the audit baseline, the backend accepted `ArchRev == 4`, and ACPI GICD version 4 was collapsed to the GICv3 backend identity; this was not separate GICv4 identification or runtime evidence. The I10 follow-up now preserves the firmware-reported version separately and has QEMU baseline/no-framebuffer evidence for the shared physical path. External-SPI delivery and virtual-interrupt behavior remain unverified. Ordinary physical interrupts must not depend on GICv4 virtualization interfaces. |
| GICv5 | Unsupported. Official Arm material describes a changed component and CPU-interface model; do not extend the current GICv3 register path or claim transparent compatibility. Track a separate backend and firmware contract in I11. |
| Firmware discovery | At the audit baseline, ACPI recognized GICD versions 2/3/4 but mapped 3/4 to the same V3 enum. I10 preserves the ACPI-reported GICv4 version while continuing to use the GICv3-compatible physical backend. FDT discovery distinguishes V2 and V3 layouts. Discovery validates mapped ranges, but does not provide a complete minor-revision and capability inventory for optional register access. |
| Redistributors and CPU interface | The current path locates the BSP redistributor within one discovered region, validates mapped ranges, and uses the system-register CPU interface. It does not expose a general multi-region inventory or a capability report for all CPU-interface features. |
| SGIs and PPIs | The timer PPI is core-owned and configured locally. There is no general SGI-send facility in this backend. GICv3.1 EPPIs are unsupported. Preserve the timer PPI and its completion path. |
| SPIs and ESPIs | The common descriptor carries `HardwareId` as `UINT32`, separate from its software vector. GICv2 extracts the 10-bit INTID and GICv3 extracts the 24-bit INTID while preserving the original acknowledge token. The normal distributor SPI range is supported for basic operations, but no GIC `IROUTER`/GICv2 target-register routing operation is present. ESPIs and their extended register banks are unsupported. |
| INTID bounds | The architectural ranges are SGI 0-15, PPI 16-31, SPI 32-1019, special/reserved 1020-1023, GICv3.1 EPPI 1056-1119, and GICv3.1 ESPI 4096-5119. LPI IDs begin at 8192 and are subject to implemented LPI limits. Current `GicInterruptCount` can be 1024, while source operations mostly check only `id < GicInterruptCount`; 1020-1023 therefore need explicit rejection. Dispatch already declines IDs >=1020 and completion does not EOI them. |
| LPIs and ITS | No LPI property tables, pending tables, ITS discovery, or LPI delivery path is present. Track separately in I12; neither ITS nor MSI translation is required for basic SPI routing. |
| Priority | The source descriptor has no priority field and there is no common per-source priority policy. Timer priority programming is core-specific. Any later priority programming must use the implemented priority width and supported source class, not assume all GICs implement identical priority bits. |
| Virtual interrupts and security | Virtual delivery is not implemented. GICv2's existing security-extension handling and the GICv3 non-secure Group 1/affinity-routing path must be preserved. Do not access secure-only or virtualization registers based solely on a revision value. Track optional virtual delivery separately in I13. |

Arm assigns the listed INTID classes and identifies EPPI/ESPI support with GICv3.1. The authoritative architecture specification, IHI 0069 Rev H, covers GICv3.0-3.3 and GICv4.0-4.2: [Arm GIC Architecture Specification](https://support.arm.com/documentation/ihi0069/h/?lang=en). See also Arm's [GIC fundamentals and INTID ranges](https://support.arm.com/documentation/198123/0302/Arm-GIC-fundamentals) and the [GICv3.1 extended-SPI register description](https://developer.arm.com/documentation/ddi0601/2022-06/External-Registers/GICD-IROUTER-n-E--Interrupt-Routing-Registers--Extended-SPI-Range-?lang=en). Arm's [GICv5 component overview](https://support.arm.com/documentation/111471/0100/GICv5-Fundamentals/GIC-components) supports treating GICv5 as a distinct backend.

## Follow-up boundaries

- **I10 — required before SER07:** capability-aware GICv3.1/GICv4 physical interrupt support, including full-width ID validation, reserved-ID rejection, checked extended-register offsets, and ordinary GICv4 physical operation without virtualization.
- **I11 — independent future backend plan:** GICv5 component, firmware-discovery, capability, and migration design. It does not block the current GICv2/GICv3-family router.
- **I12 — optional delivery extension:** LPI/ITS capability discovery and delivery. Basic SPI routing remains independent.
- **I13 — optional virtualization extension:** virtual interrupt delivery. Ordinary GICv4 physical interrupts and SER07 remain usable without it.

## Audit evidence

- [x] Inspected the current interrupt-controller enum and ARM64 discovery/configuration paths, ACPI MADT mapping, FDT mapping, dispatcher special-ID handling, and source-operation bounds.
- [x] Compared the supported architecture revisions and INTID classes against official Arm material; separated revision identity from capability availability.
- [x] Preserved the existing GICv2 implementation and scoped GICv4 physical support separately from virtualization.
- [x] Created independently bounded follow-ups and made I10 a SER07 prerequisite; optional I11-I13 work does not gate basic external SPI routing.
- [x] Recorded this as design-only. No source changes, builds, or runtime tests were performed for I09.

## Source areas reviewed

- `LibKernel/System/Interrupts/InterruptArchitecture.h/.cpp`
- `LibKernel/System/Interrupts/InterruptDispatcher.cpp`
- `LibKernel/System/Boot/AcpiMadt.cpp`
- `LibKernel/System/Boot/DeviceTree.cpp`
- `Tasks/I02-source-aware-irq-acknowledgment.md`
- `Tasks/I05-arm64-exception-entry-and-gic.md`