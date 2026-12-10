# Scheduler and kernel workers

9 tasks; 0 verified. Canonical task specifications linked within each card.

| Task | Status | Wave | Required ISA | Unverified prerequisites |
|---|---|---:|---|---|
| [S01 — Persistent kernel idle and worker execution](tasks/S01-persistent-kernel-idle-and-worker-execution.md) | VERIFICATION_REQUIRED | 3 | x64, ARM64 | — |
| [S02 — Timed wait hardening and common time conversions](tasks/S02-timed-wait-hardening-and-common-time-conversions.md) | VERIFICATION_REQUIRED | 4 | x64, ARM64 | S01 |
| [S04 — Kernel work queues](tasks/S04-kernel-work-queues.md) | VERIFICATION_REQUIRED | 4 | x64, ARM64 | S01 |
| [S03 — Bounded deadline manager](tasks/S03-bounded-deadline-manager.md) | VERIFICATION_REQUIRED | 5 | x64, ARM64 | S02 |
| [S05 — User thread and scheduler context model](tasks/S05-user-thread-and-scheduler-context-model.md) | VERIFICATION_REQUIRED | 5 | x64, ARM64 | S02 |
| [S07 — ARM64 scheduler runtime validation](tasks/S07-arm64-scheduler-runtime-validation.md) | VERIFICATION_REQUIRED | 5 | ARM64 | S02 |
| [S09 — Independent wall clock service](tasks/S09-independent-wall-clock-service.md) | VERIFICATION_REQUIRED | 5 | x64, ARM64 | S02 |
| [S06 — Process exit and fault cleanup state machine](tasks/S06-process-exit-and-fault-cleanup-state-machine.md) | VERIFICATION_REQUIRED | 6 | x64, ARM64 | S04, S05 |
| [S08 — Scheduler scale and waitable thread joins](tasks/S08-scheduler-scale-and-waitable-thread-joins.md) | VERIFICATION_REQUIRED | 6 | x64, ARM64 | S05 |
