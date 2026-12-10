# Type registry and interop

8 tasks; 0 verified. Canonical task specifications linked within each card.

| Task | Status | Wave | Required ISA | Unverified prerequisites |
|---|---|---:|---|---|
| [T01 — System type registry](tasks/T01-system-type-registry.md) | VERIFICATION_REQUIRED | 8 | x64, ARM64 | O01, O02 |
| [T02 — Versioned typed value and interface contract](tasks/T02-versioned-typed-value-and-interface-contract.md) | VERIFICATION_REQUIRED | 9 | x64, ARM64 | T01 |
| [T03 — Blittability and bounded conversion plans](tasks/T03-blittability-and-bounded-conversion-plans.md) | VERIFICATION_REQUIRED | 10 | x64, ARM64 | T02, M04 |
| [T06 — Managed system object factory protocol](tasks/T06-managed-system-object-factory-protocol.md) | VERIFICATION_REQUIRED | 10 | x64, ARM64 | T02, O03, O04 |
| [T05 — Reusable transition stub generation and cache](tasks/T05-reusable-transition-stub-generation-and-cache.md) | VERIFICATION_REQUIRED | 11 | x64, ARM64 | T03, M06 |
| [T04 — Typed IPC and native typed service calls](tasks/T04-typed-ipc-and-native-typed-service-calls.md) | VERIFICATION_REQUIRED | 14 | x64, ARM64 | T03, C02, C03, U06 |
| [T07 — Opaque exported object proxies](tasks/T07-opaque-exported-object-proxies.md) | VERIFICATION_REQUIRED | 15 | x64, ARM64 | T04, H08 |
| [T08 — Binding/IDL generator](tasks/T08-binding-idl-generator.md) | VERIFICATION_REQUIRED | 15 | x64, ARM64 | T02, T04 |
