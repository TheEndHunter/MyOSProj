# SER06 — Persistent serial service and blocking reads

**Baseline:** `c13670b06995bd59139f265214627e36dda03f87`

**Prerequisites:** SER02, SER03, SER04, S01, S02  
**Wave:** 7 | **Status:** NOT_STARTED  
**Architecture scope:** `shared` (x64, ARM64)

## Objective and scope

Use the existing persistent scheduler to poll and drain a bounded number of UART bytes, update the common ring, signal receive availability and sleep when idle. Implement non-blocking and timeout reads through the common buffer. Do not busy-wait, create a second scheduler, hold a spinlock while blocking, or start shell/interactive command processing in ordinary regression boots.

## Acceptance criteria

- Read-before-data, successful blocking read, partial read, zero-timeout, timeout, wake, repeated wake, clock/timer unavailability and no-lost-wakeup boundary are tested.
- Each wait uses one monotonic deadline; event/buffer state and reset/signal protocol are synchronized.
- Only passive, blockable contexts may wait; IRQ or invalid contexts return explicit errors.
- Bounded polling keeps other workers running; actual host-to-guest and guest-to-host bytes are verified on x64 and ARM64 before the Phase 1 gate passes.
