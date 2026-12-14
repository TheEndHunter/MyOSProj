# S04 — Kernel work queues

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** S01

**Wave:** 4 | **Status:** Verification required / implementation in progress

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: proposed System/Synchronization/WorkQueue, ThreadManager. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Implement preallocated bounded work records, enqueue/signal, worker drain with small worker pool
2. separate IRQ-safe submission from normal allocation
3. define cancellation, owner lifetime and shutdown
4. reserve critical recovery capacity

## Current implementation candidate

- The common queue uses 32 preallocated records, two persistent workers and four recovery-reserved records. Normal and recovery work are bounded; recovery work is selected before normal pending work while preserving FIFO order within each priority.
- Normal submission is limited to allocation-capable passive/syscall contexts. Interrupt submission is allocation-free, requires validated maskable-interrupt context, and only signals deferred worker execution.
- Owner-scoped handles support query, completion wait, pending cancellation, owner cancellation and release. Owners must retain callback/context state until work is terminal and its handle is released.
- Shutdown rejects new work, cancels pending work, allows running callbacks to finish, signals idle workers, waits for quiescence, and joins/releases workers during finalization.
- Common diagnostics are invoked through the thread-manager diagnostic suite and are required by the x64/ARM64 regression harness. The interrupt-context diagnostic is synthetic; it does not establish hardware interrupt delivery.
- The regression harness self-test passed after adding the S04 required markers. The Kernel project build passed for the x64 Debug image. Current x64 QEMU captures passed with all required common queue markers: `max` 162 PASS / 2 expected SKIP / 0 FAIL (`20261214-230913-273-max-4a3d9bee`) and `qemu64` 158 PASS / 6 expected SKIP / 0 FAIL (`20261214-230927-194-qemu64-eb8cd084`). Both included one optional F01 fixture SKIP; `max` also skipped invariant TSC, while `qemu64` had five supported-feature SKIPs. Image SHA-256: `6B4D77E28EA845A717C8FEF04F41EB71D637001F87A6A2217ED64ED1DF1C45F0`; `KernelWorkQueue.cpp`: `1727F6D5065E49AE62676255FAF3BE6DD9F16EB0DD3CAE69C2C70393E0924EDD`; `KernelWorkQueue.h`: `C3080EA1FEB4E57473CBAEDF28B459C4F2DBAE003B7C54E1F50FE117B684879D`.
- The user supplied an ARM64 exception report (vector `0x4`, ESR `0x8600000F`) from an earlier run and later reported that all was working. No post-fix ARM64 build or matching capture/provenance is present in the workspace, so ARM64 runtime remains `PARTIAL` and is not promoted from that report. x64 Release and ARM64 Debug/Release builds and current-source ARM64 GICv2/GICv3 runtime remain outstanding. Keep all acceptance checkboxes open and S04 `VERIFICATION_REQUIRED`.


## Acceptance tests and evidence

- [ ] Fixed-capacity admission, recovery reserve and queue-full behavior are tested; the worker count remains bounded independently of job count.
- [ ] Normal and interrupt submission context rules are tested; interrupt-originated callbacks run later in passive worker context.
- [ ] Owner isolation, cancellation, terminal results, handle release, exactly-once execution, priority and FIFO behavior are tested.
- [ ] Callback execution is outside the queue lock; idle enqueue/reset races do not lose wakeups.
- [ ] Worker starvation remains bounded while both workers are occupied.
- [ ] Shutdown cancels pending work, completes running callbacks, reaches quiescence and releases worker threads.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] x64 Debug/Release and ARM64 Debug/Release builds pass; both architecture runtime suites pass with identical common queue diagnostics.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#S04
