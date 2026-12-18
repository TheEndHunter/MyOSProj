# I14 — Portable GIC register-access seam

**Status:** NOT_STARTED  
**Prerequisites:** I10 `gic.arm64.standard_physical_interrupt_delivery` capability evidence for implementation only  
**Wave:** 10

## Objective

Introduce only the internal register-access boundary needed to exercise existing GIC policy through an injected diagnostic adapter while retaining the current ARM64 production adapter.

## Scope

- Isolate the existing GIC distributor, redistributor and CPU-interface accesses used by current policy behind a typed internal access contract.
- Preserve existing MMIO region/range validation, width and alignment constraints, overflow checks, system-register operations, barriers, capability rejection and error propagation.
- Permit an explicit diagnostic/test adapter without exposing GIC hardware access through x64 production APIs.
- Keep the ARM64 production adapter as the only production GIC backend; do not add a second production implementation.

## Source anchors

- `LibKernel/System/Interrupts/InterruptArchitecture.cpp`: `GetGicMmio32`/`GetGicMmio8`, GIC register-offset selection, controller initialization and register policy.
- `LibKernel/System/Interrupts/InterruptArchitecture.h`: internal controller operation contracts.
- `Kernel/Diagnostics/ExceptionDispatchDiagnostics.cpp`: existing fake controller operations demonstrate dispatcher-level testing only, not GIC register-policy coverage.
- `docs/GIC_SYNTHETIC_TESTING_DESIGN.md`: approved seam boundary and acceptance limits.

## Prerequisites and architecture scope

The sole prerequisite edge is I10, narrowed by its existing ARM64 standard-physical-delivery capability evidence for `interface`, `implementation`, `build`, `emulatorRuntime` and `security`. Full I10 verification, EPPI/ESPI evidence and I10 activation are not prerequisites. Scope is hardware-conditional across x64 and ARM64: both native builds are required; only ARM64 has a production GIC adapter. x64 may compile and exercise diagnostic-only portable policy but must not gain a GIC production API.

## Required evidence and acceptance

- Build x64 Debug/Release and ARM64 Debug/Release.
- Preserve existing ARM64 GICv2/v3/v4 QemuRunner profiles and live PL011 delivery.
- Source-review the production/test boundary and verify the injected adapter cannot be selected in production configurations.
- Preserve public interrupt-interface signatures and semantics.
- Reject invalid widths, alignments, region bounds and unavailable operations without access or success-shaped fallback.
- Confirm no ARM64 instruction or MMIO access is required by the diagnostic adapter contract itself.

Record interface, implementation, build, ARM64 emulator-runtime and applicable security evidence separately. No physical-hardware evidence is implied or required for this seam-only task.

## Security and activation restrictions

The seam is internal and diagnostic-only. It grants no interrupt ownership, source registration, privilege, MMIO mapping or activation authority. Production routing remains disabled unless its independent task/security gates pass.

## Out of scope

Synthetic register-model implementation (I15), conformance suites (I16-I18), cross-architecture integration (I19), a common x64 GIC API, a second production GIC backend, GICv5, LPI/ITS, virtual delivery, live EPPI/ESPI delivery, SMP, user mode and syscall activation.