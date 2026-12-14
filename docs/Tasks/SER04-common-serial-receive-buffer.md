# SER04 — Common serial receive ring buffer

**Baseline:** `c13670b06995bd59139f265214627e36dda03f87`

**Prerequisites:** SER01  
**Wave:** 6 | **Status:** VERIFIED (2026-12-14)
**Architecture scope:** `shared` (x64, ARM64)

## Objective and scope

Add a bounded, statically allocated kernel-owned receive ring (4096 bytes initially) with common byte and bulk operations, wraparound, available/capacity queries, reset and statistics. Use existing synchronization primitives. Drop new bytes on overflow and count them; never overwrite unread data silently. Support a bounded interrupt producer without allocation or blocking, while enforcing one active hardware FIFO reader.

## Acceptance criteria

- Empty/full, wraparound, ordering, partial/bulk reads, overflow recovery and statistics are tested on both architectures.
- Producer-side operations are bounded and allocation-free; consumer synchronization is race-safe for the current single-CPU scheduler model.
- Polling and interrupt modes cannot concurrently consume the UART FIFO.
- Identical common diagnostics run in the same order on x64 and ARM64. SMP safety is not claimed before SMP validation.

## Implementation and validation evidence

- The common 4096-byte static ring provides bounded byte/bulk enqueue, partial reads, wraparound, drop-new overflow, flush, capacity/availability queries and statistics. The shared diagnostic checks empty/full behavior, ordering, partial reads, wraparound, six-byte overflow recovery, error accounting and high-water tracking on both architectures.
- Native Visual Studio MSBuild of `MyOSProj.slnx` passed for x64 Debug (11 warnings, 0 errors), x64 Release (7 warnings, 0 errors), ARM64 Debug (30 warnings, 0 errors) and ARM64 Release (5 warnings, 0 errors). The regression harness self-test passed.
- x64 QEMU TCG: max `20261214-194513-882-max-d87042d6` PASS (145 PASS, 1 unsupported SKIP, 0 FAIL); qemu64 `20261214-194529-173-qemu64-fbd8cccb` PASS (141 PASS, 5 unsupported SKIP, 0 FAIL).
- ARM64 QemuRunner TCG: GICv2 baseline `arm64-baseline-gicv2-20261214-194703-628-68f9ff14` PASS (73/0/0); GICv2 no-framebuffer `arm64-no-framebuffer-gicv2-20261214-194708-584-08fb8538` PASS (72/0/0); GICv3 baseline `arm64-baseline-gicv3-20261214-194712-749-6403c66b` PASS (73/0/0); GICv3 no-framebuffer `arm64-no-framebuffer-gicv3-20261214-194716-777-d209947b` PASS (72/0/0). Counts are PASS/SKIP/FAIL; all captures contain the ring, diagnostic-suite and persistent-worker PASS markers.
- Captures are retained under `%LOCALAPPDATA%\MyOSProj\KernelRegression\SER04-diagnose4` and `SER04-arm64`. Physical UART behavior and SMP safety are not validated. Hardware receive interrupt enabling remains unavailable; the bounded producer API is present, but no interrupt-driven receive backend is claimed.
