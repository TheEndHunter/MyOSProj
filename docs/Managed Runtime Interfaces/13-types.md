# System types and interoperability

Read [Agent contract](AGENT-CONTRACT.md) and [Baseline](BASELINE.md). Assign one task per agent; prerequisites must be completed and validated before integration.

| ID | Task | Prerequisites | Wave |
|---|---|---|---:|
| T01 | [System type registry](tasks/T01-system-type-registry.md) | O01, O02 | 8 |
| T02 | [Versioned typed value and interface contract](tasks/T02-versioned-typed-value-and-interface-contract.md) | T01 | 9 |
| T03 | [Blittability and bounded conversion plans](tasks/T03-blittability-and-bounded-conversion-plans.md) | T02, M04 | 10 |
| T04 | [Typed IPC and native typed service calls](tasks/T04-typed-ipc-and-native-typed-service-calls.md) | T03, C02, C03, U06 | 14 |
| T05 | [Reusable transition stub generation and cache](tasks/T05-reusable-transition-stub-generation-and-cache.md) | T03, M06 | 11 |
| T06 | [Managed system object factory protocol](tasks/T06-managed-system-object-factory-protocol.md) | T02, O03, O04 | 10 |
| T07 | [Opaque exported object proxies](tasks/T07-opaque-exported-object-proxies.md) | T04, H08 | 15 |
| T08 | [Binding/IDL generator](tasks/T08-binding-idl-generator.md) | T02, T04 | 15 |

## Implementation checklist

- [ ] [T01 — System type registry](tasks/T01-system-type-registry.md)
- [ ] [T02 — Versioned typed value and interface contract](tasks/T02-versioned-typed-value-and-interface-contract.md)
- [ ] [T03 — Blittability and bounded conversion plans](tasks/T03-blittability-and-bounded-conversion-plans.md)
- [ ] [T04 — Typed IPC and native typed service calls](tasks/T04-typed-ipc-and-native-typed-service-calls.md)
- [ ] [T05 — Reusable transition stub generation and cache](tasks/T05-reusable-transition-stub-generation-and-cache.md)
- [ ] [T06 — Managed system object factory protocol](tasks/T06-managed-system-object-factory-protocol.md)
- [ ] [T07 — Opaque exported object proxies](tasks/T07-opaque-exported-object-proxies.md)
- [ ] [T08 — Binding/IDL generator](tasks/T08-binding-idl-generator.md)
