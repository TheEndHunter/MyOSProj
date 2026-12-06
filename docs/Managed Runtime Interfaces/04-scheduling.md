# Scheduler, lifecycle and worker services

Read [Agent contract](AGENT-CONTRACT.md) and [Baseline](BASELINE.md). Assign one task per agent; prerequisites must be completed and validated before integration.

| ID | Task | Prerequisites | Wave |
|---|---|---|---:|
| S01 | [Persistent kernel idle and worker execution](tasks/S01-persistent-kernel-idle-and-worker-execution.md) | B02 | 3 |
| S02 | [Timed wait hardening and common time conversions](tasks/S02-timed-wait-hardening-and-common-time-conversions.md) | S01 | 4 |
| S03 | [Bounded deadline manager](tasks/S03-bounded-deadline-manager.md) | S02 | 5 |
| S04 | [Kernel work queues](tasks/S04-kernel-work-queues.md) | S01 | 4 |
| S05 | [User thread and scheduler context model](tasks/S05-user-thread-and-scheduler-context-model.md) | M03, S02 | 5 |
| S06 | [Process exit and fault cleanup state machine](tasks/S06-process-exit-and-fault-cleanup-state-machine.md) | S04, S05 | 6 |
| S07 | [ARM64 scheduler runtime validation](tasks/S07-arm64-scheduler-runtime-validation.md) | S02, I05 | 5 |
| S08 | [Scheduler scale and waitable thread joins](tasks/S08-scheduler-scale-and-waitable-thread-joins.md) | S05 | 6 |

## Implementation checklist

- [ ] [S01 — Persistent kernel idle and worker execution](tasks/S01-persistent-kernel-idle-and-worker-execution.md)
- [ ] [S02 — Timed wait hardening and common time conversions](tasks/S02-timed-wait-hardening-and-common-time-conversions.md)
- [ ] [S03 — Bounded deadline manager](tasks/S03-bounded-deadline-manager.md)
- [ ] [S04 — Kernel work queues](tasks/S04-kernel-work-queues.md)
- [ ] [S05 — User thread and scheduler context model](tasks/S05-user-thread-and-scheduler-context-model.md)
- [ ] [S06 — Process exit and fault cleanup state machine](tasks/S06-process-exit-and-fault-cleanup-state-machine.md)
- [ ] [S07 — ARM64 scheduler runtime validation](tasks/S07-arm64-scheduler-runtime-validation.md)
- [ ] [S08 — Scheduler scale and waitable thread joins](tasks/S08-scheduler-scale-and-waitable-thread-joins.md)
