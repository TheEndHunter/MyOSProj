# Managed runtime and GC integration

Read [Agent contract](AGENT-CONTRACT.md) and [Baseline](BASELINE.md). Assign one task per agent; prerequisites must be completed and validated before integration.

| ID | Task | Prerequisites | Wave |
|---|---|---|---:|
| R01 | [Runtime registry and trusted process attributes](tasks/R01-runtime-registry-and-trusted-process-attributes.md) | O05, C04, T01 | 11 |
| R02 | [Managed heap region registry](tasks/R02-managed-heap-region-registry.md) | R01, M02 | 12 |
| R03 | [Heap telemetry and memory budgets](tasks/R03-heap-telemetry-and-memory-budgets.md) | R02, C04 | 13 |
| R04 | [Memory pressure protocol](tasks/R04-memory-pressure-protocol.md) | R03, S04, C04 | 14 |
| R05 | [Managed shared-memory lifecycle adapter contract](tasks/R05-managed-shared-memory-lifecycle-adapter-contract.md) | R01, H02, H05, C04 | 14 |
| R06 | [System GC coordinator worker](tasks/R06-system-gc-coordinator-worker.md) | R04, S03, S04 | 15 |
| R07 | [GC-aware scheduler service classes](tasks/R07-gc-aware-scheduler-service-classes.md) | R06, P05 | 16 |
| R08 | [Adaptive collection policy and benchmarks](tasks/R08-adaptive-collection-policy-and-benchmarks.md) | R06, R07 | 17 |
| R09 | [Minimal .NET port feasibility and native host](tasks/R09-minimal-net-port-feasibility-and-native-host.md) | R01, T06, T08, U06, C04, M06, L07, F10 | 16 |
| R10 | [.NET runtime integration and managed API bindings](tasks/R10-net-runtime-integration-and-managed-api-bindings.md) | R09, R02, R05 | 17 |
| R11 | [Minimal JVM port feasibility and native host](tasks/R11-minimal-jvm-port-feasibility-and-native-host.md) | R01, T06, T08, U06, C04, M06, L07, F10 | 16 |
| R12 | [JVM runtime integration and managed API bindings](tasks/R12-jvm-runtime-integration-and-managed-api-bindings.md) | R11, R02, R05 | 17 |
| R13 | [Cross-runtime interoperability end-to-end](tasks/R13-cross-runtime-interoperability-end-to-end.md) | R10, R12, T07, T05, H06 | 18 |
| R14 | [Managed R2 driver pilot](tasks/R14-managed-r2-driver-pilot.md) | D05, R13 | 19 |

## Implementation checklist

- [ ] [R01 — Runtime registry and trusted process attributes](tasks/R01-runtime-registry-and-trusted-process-attributes.md)
- [ ] [R02 — Managed heap region registry](tasks/R02-managed-heap-region-registry.md)
- [ ] [R03 — Heap telemetry and memory budgets](tasks/R03-heap-telemetry-and-memory-budgets.md)
- [ ] [R04 — Memory pressure protocol](tasks/R04-memory-pressure-protocol.md)
- [ ] [R05 — Managed shared-memory lifecycle adapter contract](tasks/R05-managed-shared-memory-lifecycle-adapter-contract.md)
- [ ] [R06 — System GC coordinator worker](tasks/R06-system-gc-coordinator-worker.md)
- [ ] [R07 — GC-aware scheduler service classes](tasks/R07-gc-aware-scheduler-service-classes.md)
- [ ] [R08 — Adaptive collection policy and benchmarks](tasks/R08-adaptive-collection-policy-and-benchmarks.md)
- [ ] [R09 — Minimal .NET port feasibility and native host](tasks/R09-minimal-net-port-feasibility-and-native-host.md)
- [ ] [R10 — .NET runtime integration and managed API bindings](tasks/R10-net-runtime-integration-and-managed-api-bindings.md)
- [ ] [R11 — Minimal JVM port feasibility and native host](tasks/R11-minimal-jvm-port-feasibility-and-native-host.md)
- [ ] [R12 — JVM runtime integration and managed API bindings](tasks/R12-jvm-runtime-integration-and-managed-api-bindings.md)
- [ ] [R13 — Cross-runtime interoperability end-to-end](tasks/R13-cross-runtime-interoperability-end-to-end.md)
- [ ] [R14 — Managed R2 driver pilot](tasks/R14-managed-r2-driver-pilot.md)
