# SER04 — Common serial receive ring buffer

**Baseline:** `c13670b06995bd59139f265214627e36dda03f87`

**Prerequisites:** SER01  
**Wave:** 6 | **Status:** NOT_STARTED  
**Architecture scope:** `shared` (x64, ARM64)

## Objective and scope

Add a bounded, statically allocated kernel-owned receive ring (4096 bytes initially) with common byte and bulk operations, wraparound, available/capacity queries, reset and statistics. Use existing synchronization primitives. Drop new bytes on overflow and count them; never overwrite unread data silently. Support a bounded interrupt producer without allocation or blocking, while enforcing one active hardware FIFO reader.

## Acceptance criteria

- Empty/full, wraparound, ordering, partial/bulk reads, overflow recovery and statistics are tested on both architectures.
- Producer-side operations are bounded and allocation-free; consumer synchronization is race-safe for the current single-CPU scheduler model.
- Polling and interrupt modes cannot concurrently consume the UART FIFO.
- Identical common diagnostics run in the same order on x64 and ARM64. SMP safety is not claimed before SMP validation.
