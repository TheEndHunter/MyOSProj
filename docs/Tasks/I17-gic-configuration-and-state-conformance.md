# I17 — GIC configuration and state conformance

**Status:** NOT_STARTED  
**Prerequisites:** I14, I15  
**Wave:** 12

## Objective

Verify that existing production GIC configuration and state policy modifies only the intended source and rolls back safely on failure.

## Scope

Exercise priority masking and reserved-bit preservation, trigger mode, enable/disable, neighbor-source preservation, readback, exact rollback, pending/active transitions, edge/level behavior, re-pending, masked pending sources, register failures, configuration failures and rollback failures.

## Source anchors

- `docs/GIC_SYNTHETIC_TESTING_DESIGN.md`: configuration, state and rollback matrix.
- `LibKernel/System/Interrupts/InterruptArchitecture.cpp`: source register selection, configure/mask/unmask/query policy and state restoration.
- I14/I15: access seam and deterministic model.

## Prerequisites and architecture scope

Depends on I14 and I15. Run identical shared policy cases in x64 and ARM64 diagnostic builds. Keep independent reference expectations and assert both operation traces and final model state.

## Required evidence and acceptance

- Verify all stated configuration and state transitions, including masked-pending and re-pending cases.
- Inject configuration/readback/access/rollback failures; confirm exact rollback where possible and explicit failure with no unrelated-source mutation.
- Prove probing cannot change neighbor or core-owned sources.
- Record per-architecture synthetic evidence; do not claim live delivery, hardware ordering or physical isolation.

## Security and activation restrictions

No live hardware registers are touched. Core-owned sources are protected in production; the test model cannot grant ownership or activation. Production routing remains disabled.

## Out of scope

Production policy redesign, device ownership/I08, live interrupt delivery, physical hardware, SMP, GICv5, LPI/ITS and virtual delivery.