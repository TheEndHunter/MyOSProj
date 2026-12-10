# Objects, handles and security

9 tasks; 0 verified. Canonical task specifications linked within each card.

| Task | Status | Wave | Required ISA | Unverified prerequisites |
|---|---|---:|---|---|
| [O01 — Common kernel status and compact ABI definitions](tasks/O01-common-kernel-status-and-compact-abi-definitions.md) | VERIFICATION_REQUIRED | 2 | x64, ARM64 | — |
| [O02 — Kernel object and handle manager](tasks/O02-kernel-object-and-handle-manager.md) | VERIFICATION_REQUIRED | 7 | x64, ARM64 | O01, S06 |
| [O03 — Wrap native threads, events and processes as typed objects](tasks/O03-wrap-native-threads-events-and-processes-as-typed-objects.md) | VERIFICATION_REQUIRED | 8 | x64, ARM64 | O02, S08 |
| [O04 — Asynchronous operation objects and completion queues](tasks/O04-asynchronous-operation-objects-and-completion-queues.md) | VERIFICATION_REQUIRED | 8 | x64, ARM64 | O02, S03, S04 |
| [O05 — Capability enforcement for resource objects](tasks/O05-capability-enforcement-for-resource-objects.md) | VERIFICATION_REQUIRED | 8 | x64, ARM64 | O02 |
| [O06 — Capability delegation and revocation audit](tasks/O06-capability-delegation-and-revocation-audit.md) | VERIFICATION_REQUIRED | 10 | x64, ARM64 | D09, O05 |
| [O09 — Threat model and gate stronger privileged-driver isolation](tasks/O09-threat-model-and-gate-stronger-privileged-driver-isolation.md) | VERIFICATION_REQUIRED | 14 | x64, ARM64 | D10, F12, D16 |
| [O07 — Trusted permission broker request protocol](tasks/O07-trusted-permission-broker-request-protocol.md) | VERIFICATION_REQUIRED | 16 | x64, ARM64 | O06, D05 |
| [O08 — Persistent permission policy storage](tasks/O08-persistent-permission-policy-storage.md) | VERIFICATION_REQUIRED | 17 | x64, ARM64 | O07, F13 |
