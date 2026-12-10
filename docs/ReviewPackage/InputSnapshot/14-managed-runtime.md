# Managed runtime and GC

14 tasks; 0 verified. Canonical task specifications linked within each card.

| Task | Status | Wave | Required ISA | Unverified prerequisites |
|---|---|---:|---|---|
| [R01 — Runtime registry and trusted process attributes](tasks/R01-runtime-registry-and-trusted-process-attributes.md) | VERIFICATION_REQUIRED | 15 | x64, ARM64 | O05, C04, T01 |
| [R02 — Managed heap region registry](tasks/R02-managed-heap-region-registry.md) | VERIFICATION_REQUIRED | 16 | x64, ARM64 | R01 |
| [R05 — Managed shared-memory lifecycle adapter contract](tasks/R05-managed-shared-memory-lifecycle-adapter-contract.md) | VERIFICATION_REQUIRED | 16 | x64, ARM64 | R01, H02, H05, C04 |
| [R09 — Minimal .NET port feasibility and native host](tasks/R09-minimal-net-port-feasibility-and-native-host.md) | VERIFICATION_REQUIRED | 16 | x64, ARM64 | R01, T06, T08, U06, C04, M06, L07, F10 |
| [R11 — Minimal JVM port feasibility and native host](tasks/R11-minimal-jvm-port-feasibility-and-native-host.md) | VERIFICATION_REQUIRED | 16 | x64, ARM64 | R01, T06, T08, U06, C04, M06, L07, F10 |
| [R03 — Heap telemetry and memory budgets](tasks/R03-heap-telemetry-and-memory-budgets.md) | VERIFICATION_REQUIRED | 17 | x64, ARM64 | R02, C04 |
| [R10 — .NET runtime integration and managed API bindings](tasks/R10-net-runtime-integration-and-managed-api-bindings.md) | VERIFICATION_REQUIRED | 17 | x64, ARM64 | R09, R02, R05 |
| [R12 — JVM runtime integration and managed API bindings](tasks/R12-jvm-runtime-integration-and-managed-api-bindings.md) | VERIFICATION_REQUIRED | 17 | x64, ARM64 | R11, R02, R05 |
| [R04 — Memory pressure protocol](tasks/R04-memory-pressure-protocol.md) | VERIFICATION_REQUIRED | 18 | x64, ARM64 | R03, S04, C04 |
| [R13 — Cross-runtime interoperability end-to-end](tasks/R13-cross-runtime-interoperability-end-to-end.md) | VERIFICATION_REQUIRED | 18 | x64, ARM64 | R10, R12, T07, T05, H06 |
| [R06 — System GC coordinator worker](tasks/R06-system-gc-coordinator-worker.md) | VERIFICATION_REQUIRED | 19 | x64, ARM64 | R04, S03, S04 |
| [R14 — Managed R2 driver pilot](tasks/R14-managed-r2-driver-pilot.md) | VERIFICATION_REQUIRED | 19 | x64, ARM64 | D05, R13 |
| [R07 — GC-aware scheduler service classes](tasks/R07-gc-aware-scheduler-service-classes.md) | VERIFICATION_REQUIRED | 20 | x64, ARM64 | R06, P05 |
| [R08 — Adaptive collection policy and benchmarks](tasks/R08-adaptive-collection-policy-and-benchmarks.md) | VERIFICATION_REQUIRED | 21 | x64, ARM64 | R06, R07 |
