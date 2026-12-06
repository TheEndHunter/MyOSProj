# Kernel objects, handles and capabilities

Read [Agent contract](AGENT-CONTRACT.md) and [Baseline](BASELINE.md). Assign one task per agent; prerequisites must be completed and validated before integration.

| ID | Task | Prerequisites | Wave |
|---|---|---|---:|
| O01 | [Common kernel status and compact ABI definitions](tasks/O01-common-kernel-status-and-compact-abi-definitions.md) | B01 | 2 |
| O02 | [Kernel object and handle manager](tasks/O02-kernel-object-and-handle-manager.md) | O01, S06 | 7 |
| O03 | [Wrap native threads, events and processes as typed objects](tasks/O03-wrap-native-threads-events-and-processes-as-typed-objects.md) | O02, S08 | 8 |
| O04 | [Asynchronous operation objects and completion queues](tasks/O04-asynchronous-operation-objects-and-completion-queues.md) | O02, S03, S04 | 8 |
| O05 | [Capability enforcement for resource objects](tasks/O05-capability-enforcement-for-resource-objects.md) | O02 | 8 |

## Implementation checklist

- [ ] [O01 — Common kernel status and compact ABI definitions](tasks/O01-common-kernel-status-and-compact-abi-definitions.md)
- [ ] [O02 — Kernel object and handle manager](tasks/O02-kernel-object-and-handle-manager.md)
- [ ] [O03 — Wrap native threads, events and processes as typed objects](tasks/O03-wrap-native-threads-events-and-processes-as-typed-objects.md)
- [ ] [O04 — Asynchronous operation objects and completion queues](tasks/O04-asynchronous-operation-objects-and-completion-queues.md)
- [ ] [O05 — Capability enforcement for resource objects](tasks/O05-capability-enforcement-for-resource-objects.md)
