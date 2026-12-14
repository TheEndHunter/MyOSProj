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

## D1 follow-up — receive overflow reliability — PASS

### Receive result semantics

| Result | Meaning and service policy |
|---|---|
| `ReceiveBufferEmpty` | No byte was available; normal idle result with zero bytes received. |
| `Success` | One or more bytes were queued; `bytesReceived` reports the accepted count. |
| `ReceiveError` | Recoverable UART line/FIFO error; the hardware error counters record it and polling continues. If bytes were also queued, the service returns `Success`. |
| `ReceiveOverrun` | Recoverable software-ring overflow. The existing drop-new policy remains: accepted prefix bytes stay queued, newest bytes are dropped, and `DroppedBytes` plus `SoftwareBufferOverruns` are incremented. The service returns the accepted byte count and retries on a later bounded worker iteration. |
| `DeviceError` / `DeviceNotMapped` | Device access or mapping failure; not a normal receive result. The persistent worker reports failure but does not stop the kernel loop. |
| Synchronization failure | Failed serial lock acquisition or event signaling is surfaced as `DeviceError`; the current public status enum does not distinguish its source from another device-service failure. It is not treated as recoverable data. |
| `ReceiveUnavailable` / `UnsupportedDevice` / `InterruptUnavailable` | Service or operation is unavailable on the current device/configuration; this is not a buffer-overflow result. |

The worker now uses the shared status classifier so software `ReceiveOverrun`, like empty, successful and recoverable hardware-error results, does not latch a persistent-service FAIL. Service work remains bounded to 32 polls per invocation; the existing worker cadence is unchanged (10 ms idle, 1 ms after receiving data). Cumulative receive/drop statistics remain available through `GetStatistics` and are emitted by the ring diagnostic.

### D1 verification

- The common diagnostic fills the ring, partially enqueues across wrap, applies three more overflows while full, drains and checks FIFO order, verifies successful enqueue/read after draining, and checks exact counter deltas. The diagnostic reports `0x2008` bytes, `0x9` dropped bytes, `0x4` software overruns and a `0x1000` high-water mark. The ring remains bounded at 4096 bytes; the repeated-overflow test uses a fixed three attempts.
- Native Visual Studio MSBuild 18.14.0 x64 Debug/Release and ARM64 Debug/Release rebuilds passed. `Tests/run-kernel-regression.ps1 -SelfTest` passed.
- x64 max/qemu64 and ARM64 GICv2/GICv3 baseline/no-framebuffer all passed with the persistent receive-service and ring diagnostics. Capture IDs: `20261214-222122-043-max-a4a5caae`, `20261214-222139-336-qemu64-52f5da82`, `arm64-baseline-gicv2-20261214-222156-348-90a90431`, `arm64-no-framebuffer-gicv2-20261214-222159-654-344820f2`, `arm64-baseline-gicv3-20261214-222201-757-bb8e5abb`, and `arm64-no-framebuffer-gicv3-20261214-222204-142-e0cc76af`.
- Scripted serial input and exact guest echo passed on x64 (`serial-input-x64-20261214-222215-520-d38a7068`, 155/2/0) and ARM64 (`serial-input-ARM64-20261214-222236-292-5a50fc1d`, 115/1/0). QEMU/QemuRunner TCG used one virtual CPU; no physical UART overrun injection or SMP validation is claimed. No task-manifest status changed.

## D2 follow-up — receive synchronization — PASS

### Lock and event protocol

- The observed lock-order edges are `HardwareReceiveLock -> ReceiveBufferLock` when `TryReadByte` accounts for hardware error flags, and `ReceiveBufferLock -> ThreadManager::ThreadLock` for event reset/signal. These are separate acquisition paths; no reverse edge or callback from ThreadManager into serial code while holding `ThreadLock` was found.
- `ReadWithTimeout` checks the ring and resets the manual-reset event under `ReceiveBufferLock`, then releases that lock before `WaitForEventUntil`. Enqueue takes the same buffer lock and signals before releasing it. `WaitForEventUntil`/`BlockCurrentUntil` recheck event state under `ThreadLock` while registering the waiter, and `SignalEvent` sets the event and readies all blocked consumers under that same lock. Thus an enqueue cannot fall between the empty check/reset and signal without being observable, and no blocking wait occurs under the receive-buffer spin lock.
- Multiple readers compete for bytes under the receive-buffer lock; a signal wakes all waiters, but each byte is removed once. A reader that wakes to an empty ring resets the event and waits again. A stale signal after a prior read or flush is cleared only after the next empty-ring check, under the same lock as producers. The repeated-read diagnostic verifies the stale-signal/reset/retry path.
- `ReadWithTimeout` computes one absolute monotonic deadline before its retry loop and passes that same deadline to each wait. After a timed wait expires it performs a final ring read, returning data already buffered at timeout handling rather than discarding it. The existing injected context-switch-boundary test exercises enqueue during waiter handoff.
- Added a two-reader/one-byte diagnostic: exactly one reader must receive the byte and the other must time out with zero bytes. It is included in the existing shared repeated-wake result marker, so the ordered KTEST marker sequence is unchanged.

### D2 verification

- Native Visual Studio MSBuild 18.14.0 solution builds passed for x64 Debug/Release and ARM64 Debug/Release. `Tests\run-kernel-regression.ps1 -SelfTest` passed.
- Final-source x64 max and qemu64 passed (154/2/0 and 150/6/0 PASS/SKIP/FAIL). ARM64 GICv2 and GICv3 baseline/no-framebuffer passed (114/1/0 and 113/1/0 each). The combined repeated-wake/concurrent-reader marker passed in all six captures: `20261214-222827-003-max-e61602ea`, `20261214-222844-688-qemu64-7b654846`, `arm64-baseline-gicv2-20261214-222904-209-58cd3571`, `arm64-no-framebuffer-gicv2-20261214-222908-023-cd4145c4`, `arm64-baseline-gicv3-20261214-222912-929-ac9ce4c8`, and `arm64-no-framebuffer-gicv3-20261214-222915-930-8291fbfb`.
- These are single-CPU QEMU/QemuRunner TCG results. They do not establish SMP safety or physical UART synchronization behavior. No public API/status changes or task-manifest status changes were made.

## D3 follow-up — persistent worker responsibilities and S04 integration — REVIEWED

- The current `PersistentKernelWorkerEntry` is one bounded polling loop: it services at most 32 receive operations per iteration, sleeps 10 ms when idle or 1 ms after receiving data, reports its initial serial-service result and the first later non-recoverable result if one occurs, and emits the S01 worker-completion diagnostic after two successful timer wakeups. Serial traffic therefore affects the cadence at which the one-shot S01 marker is reached; the worker's repeated serial polling remains ongoing after that marker.
- Serial reception and the S01 completion diagnostic should eventually have separate ownership and timing: S01's marker is a one-shot scheduler/idle regression check, while serial receive is a persistent I/O service. The current bounded shared worker is retained as an interim integration; D3 adds no second worker, scheduler, polling loop, or timing change.
- S04 is gated and not implemented: its manifest status is `VERIFICATION_REQUIRED`, its prerequisite S01 is verified, and its architecture scope requires both x64 and ARM64 (implementation/build/runtime currently `NOT_ASSESSED` for both). The S04 contract calls for bounded preallocated work records, IRQ-safe submission separated from allocation, deferred worker execution, ownership/completion, cancellation/quiescence and reserved recovery capacity.
- After S04 is implemented and verified on both architectures, serial service may move to a bounded/coalesced work item while the S01 diagnostic retains independent timing. Keep receive-ring ownership, the 32-operation service bound, event signaling, cancellation and quiescence explicit; do not enqueue per-byte jobs, allocate/block in interrupt context, or migrate serial processing before S04 verification. Existing polling remains the supported path until any future interrupt-driven mode has separately verified source ownership and transitions.

This is a documentation/review checkpoint only. No S04 implementation, task-manifest status change, worker migration or runtime claim was made.

## D4 follow-up — QemuRunner input and shutdown evidence — PASS

- The serial-input regression closes host stdin after the scripted payload and separately records EOF delivery, exact guest echo, concurrent serial logging, forwarding cleanup, owned-QEMU stop, graceful runner exit and forced cleanup. A passing guest-input result does not imply graceful QemuRunner termination.
- The x64 capture `serial-input-x64-20261214-223509-700-db29127d` passes (155/2/0 PASS/SKIP/FAIL); the ARM64 capture `serial-input-ARM64-20261214-223534-066-4c08bd02` passes (115/1/0). Both also pass the unexpected-child-exit/cancellation check: runner exit `-1`, stdout/stderr drained, forwarding clean, serial log released, no owned QEMU remaining, and no forced runner-process kill. Main input captures required stopping only the owned QEMU child, so `GracefulStopCompleted=false` and `ForcedCleanup=true` are recorded rather than described as graceful shutdown.
- The regression harness self-test passes. Captures used source revision `3b3eaafb361f5fc4666dc44cd9298fb3d8c470a6` and source-diff SHA-256 `56C509F4430CB89DBC70A62916A0D95DCB2E06746B77A5D64438E21E886CBAB0`. Runtime evidence is single-CPU QEMU/QemuRunner TCG only; this does not establish physical UART behavior or SMP safety.
