# I15 — Synthetic GIC register model

**Status:** NOT_STARTED  
**Prerequisites:** I14  
**Wave:** 11

## Objective

Provide a small deterministic, test-only model for register effects exercised by the existing GIC policy through I14's access seam.

## Scope

- Model only the implemented distributor, redistributor and CPU-interface register operations under test: capabilities/limits, priority, trigger configuration, enable, pending/active state, acknowledgment tokens, completion and deactivation where supported.
- Record typed register reads/writes for assertions and provide bounded deterministic failure injection.
- Return explicit failure for unsupported register/width/offset operations without mutating model state.
- Execute without ARM64 instructions, physical MMIO, timers, threads or hosted runtime dependencies.

## Source anchors

- `docs/GIC_SYNTHETIC_TESTING_DESIGN.md`: model boundary and effects matrix.
- `LibKernel/System/Interrupts/InterruptArchitecture.cpp`: existing GIC policy and register operations to model.
- I14's internal seam task: the only production-policy injection boundary.

## Prerequisites and architecture scope

Depends strictly on I14. Shared portable model and test behavior are required in x64 and ARM64 diagnostic/test builds. It does not imply x64 GIC hardware support.

## Required evidence and acceptance

- Compile the model in both primary architecture diagnostic builds.
- Synthetic tests verify typed register selection, bounded state, supported side effects, operation recording and deterministic access/readback failure.
- Unsupported operations leave all modeled state unchanged and report failure.
- The model remains isolated from production discovery, activation and live MMIO.

Keep `synthetic` evidence separate for x64 and ARM64. Synthetic evidence is not emulator-runtime, physical-hardware or live-delivery evidence.

## Security and activation restrictions

Test-only data and failure injection cannot set production capability bits, alter hardware discovery or authorize interrupt routing. Production activation remains disabled.

## Out of scope

A complete GIC emulator, production emulation/backend, native GIC access on x64, live interrupt assertion, exception entry, timing/order fidelity, SMP, GICv5, LPI/ITS and virtual interrupt delivery.