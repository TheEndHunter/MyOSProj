# IPC and runtime transitions

Read [Agent contract](AGENT-CONTRACT.md) and [Baseline](BASELINE.md). Assign one task per agent; prerequisites must be completed and validated before integration.

| ID | Task | Prerequisites | Wave |
|---|---|---|---:|
| C01 | [IPC endpoint and bounded message queues](tasks/C01-ipc-endpoint-and-bounded-message-queues.md) | O02, O04, O05 | 9 |
| C02 | [IPC copy, borrow, share and move attachments](tasks/C02-ipc-copy-borrow-share-and-move-attachments.md) | C01, H07 | 13 |
| C03 | [Transition provenance and callback/deadlock control](tasks/C03-transition-provenance-and-callback-deadlock-control.md) | C01, H08 | 12 |
| C04 | [Runtime notification and subscription delivery](tasks/C04-runtime-notification-and-subscription-delivery.md) | C01, O04 | 10 |

## Implementation checklist

- [ ] [C01 — IPC endpoint and bounded message queues](tasks/C01-ipc-endpoint-and-bounded-message-queues.md)
- [ ] [C02 — IPC copy, borrow, share and move attachments](tasks/C02-ipc-copy-borrow-share-and-move-attachments.md)
- [ ] [C03 — Transition provenance and callback/deadlock control](tasks/C03-transition-provenance-and-callback-deadlock-control.md)
- [ ] [C04 — Runtime notification and subscription delivery](tasks/C04-runtime-notification-and-subscription-delivery.md)
