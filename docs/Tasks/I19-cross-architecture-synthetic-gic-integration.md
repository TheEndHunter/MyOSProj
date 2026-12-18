# I19 — Cross-architecture synthetic GIC integration

**Status:** NOT_STARTED  
**Prerequisites:** I16, I17, I18  
**Wave:** 13

## Objective

Integrate and execute identical portable synthetic GIC conformance vectors in x64 and ARM64 diagnostics while keeping architecture-specific runtime evidence distinct.

## Scope

- Register all seam, model and diagnostic files in the correct project and filter configurations.
- Use common test names, ordering and result semantics for equivalent x64/ARM64 synthetic cases.
- Integrate the focused suite with existing diagnostics and the regression harness without suppressing required markers or failures.
- Preserve ARM64 native GIC runtime and live PL011 diagnostics unchanged.

## Source anchors

- `docs/GIC_SYNTHETIC_TESTING_DESIGN.md`: cross-architecture parity and evidence separation.
- `Kernel/Diagnostics/ExceptionDispatchDiagnostics.cpp`: diagnostic aggregation/invocation boundary.
- `Kernel/Kernel.vcxproj` and its filters: architecture-conditioned diagnostic build entries.
- `Tests/run-kernel-regression.ps1`: harness marker and artifact-provenance workflow.
- I16/I17/I18: integrated conformance suites.

## Prerequisites and architecture scope

Depends strictly on I16, I17 and I18. Shared x64 and ARM64 test behavior is required. The ARM64 production GIC adapter remains the only production GIC backend; x64 is a synthetic-test host only.

## Required evidence and acceptance

- Run the same synthetic vectors on x64 and ARM64 and retain separate architecture-specific logs/results.
- Run all four native Debug/Release builds and the harness self-test.
- Preserve required x64 max/qemu64 and ARM64 QemuRunner GICv2/v3/v4 diagnostics and live PL011 delivery; attribute each capture to current artifacts/source.
- Report x64 synthetic, ARM64 synthetic, ARM64 emulator-runtime, physical-hardware and security evidence separately.
- Ensure synthetic PASS never satisfies physical hardware or live extended-interrupt delivery.

## Security and activation restrictions

This is diagnostic integration only. No production GIC API is exposed on x64; no routing, driver authority, user-mode entry, syscall path or SMP activation is permitted. Production routing stays disabled.

## Out of scope

Second production GIC backend, full emulator, live EPPI/ESPI acceptance, physical hardware, SMP safety claims, GICv5, LPI/ITS and virtual interrupt delivery.