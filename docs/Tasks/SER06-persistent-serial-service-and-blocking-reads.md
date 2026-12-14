# SER06 — Persistent serial service and blocking reads

**Baseline:** `c13670b06995bd59139f265214627e36dda03f87`

**Prerequisites:** SER02, SER03, SER04, S01, S02 | **Wave:** 7 | **Status:** VERIFIED
**Architecture scope:** `shared` (x64, ARM64)

## Objective and implementation

The existing persistent kernel worker now polls at most 32 UART bytes per service batch, enqueues them through the common receive ring, and sleeps for 10 ms while idle or 1 ms after receiving data. The worker uses the existing scheduler on both architectures; no second scheduler, busy-wait loop, or interactive command processing was added.

`KernelSerial::ReadWithTimeout` preserves zero-timeout polling and reads already-buffered data immediately. Blocking reads use one absolute monotonic deadline across event wake/retry cycles, and a real receive timeout increments the existing `ReceiveTimeoutCount` statistic. Event reset and ring-buffer inspection occur under the same receive lock used by enqueue-and-signal, and the lock is released before sleeping. Invalid execution contexts and clock/timer failures return explicit statuses.

## Acceptance and evidence

- Diagnostics cover read-before-data, zero-timeout, blocking success, partial reads, timeout, repeated wake/retry, unavailable clock/timer, invalid execution context, and the enqueue-at-block-boundary lost-wakeup race. The regression harness requires these shared markers on both architectures.
- Native Visual Studio MSBuild 18.14.0 built `Kernel.vcxproj` successfully for x64 Debug/Release and ARM64 Debug/Release. The existing CRT/LTCG linker warnings remain; there were no build errors. `Tests\run-kernel-regression.ps1 -SelfTest` passed.
- x64 QEMU TCG: `max` capture `20261214-212523-242-max-f6675a7e` PASS (154/1/0 PASS/SKIP/FAIL; one expected HPET-backed invariant-TSC SKIP); `qemu64` capture `20261214-212536-529-qemu64-66d66ab2` PASS (150/5/0; all five expected unsupported-feature SKIPs).
- ARM64 Visual Studio QemuRunner TCG: GICv2 baseline/no-framebuffer captures `arm64-baseline-gicv2-20261214-212612-456-a4169040` and `arm64-no-framebuffer-gicv2-20261214-212614-893-5b34964b` PASS (114/0/0 and 113/0/0); GICv3 baseline/no-framebuffer captures `arm64-baseline-gicv3-20261214-212619-510-a04c6832` and `arm64-no-framebuffer-gicv3-20261214-212621-892-8293a43c` PASS (114/0/0 and 113/0/0).
- Scripted bidirectional Stdio input and exact guest echo passed on x64 (`serial-input-x64-20261214-212552-331-af6f7d7a`, 155/1/0) and ARM64 (`serial-input-ARM64-20261214-212626-402-6f28e687`, 115/0/0). Both captures observed the shared receive-service/read diagnostics and concurrent serial logs; the owned QEMU process was stopped, but runner shutdown required forced cleanup.
- Captured revision: `6e3d1fe1470556afff7c6c407b6ad9c9dbb96211`; shared current-source diff fingerprint: `84047F9C6F7CCC4F652DA8FA7687E603E2E0FE3DAB58C99479014AC6AA4D3466`. Debug `Kernel.bin` SHA-256: x64 `1865896402C623BD4F1975ED6C1C4413387D978E6AC026420A7E481B4E9E2D72`; ARM64 `3117D32E24899469026FE9CB325E23A7AEDF59987159CE83D547A9F215D275E2`.
- An initial x64 serial-input attempt timed out before the activation byte was pumped into the ring. The diagnostic was corrected to pump the bounded service before the QemuRunner handshake; the failed capture `serial-input-x64-20261214-211714-511-66afe1c9` is retained, and the subsequent capture above passed.

Runtime validation is QEMU/QemuRunner TCG with one virtual CPU. Physical UART hardware/error injection and SMP are not validated. Both architecture implementations satisfy the shared task contract; no parity gap or follow-up task is open. The `serial_phase1` gate is satisfied; SER07 and later interrupt-driven serial work remain out of scope.
