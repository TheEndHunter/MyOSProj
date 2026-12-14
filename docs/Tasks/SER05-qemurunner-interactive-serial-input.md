# SER05 — QemuRunner interactive serial input

**Baseline:** `c13670b06995bd59139f265214627e36dda03f87`

**Prerequisites:** B02, B09  
**Wave:** 6 | **Status:** VERIFIED (2026-12-14)

**Architecture scope:** `platform_scoped` (Windows QemuRunner; x64 and ARM64 guests)

## Objective and scope

Preserve the existing redirected-stdin-to-QEMU-stdio forwarding and extend it only as needed for deterministic host input, concurrent serial logging and clean cancellation. Reuse the Visual Studio QemuRunner path for ARM64 and existing x64 capture infrastructure. Do not expose a network serial endpoint or replace file capture for ordinary regressions.

## Acceptance criteria

- Interactive and scripted bytes reach both guest architectures through `SerialTarget=Stdio`; output remains capturable concurrently.
- Automated tests wait for readiness, inject a known sequence, verify the exact guest response, enforce a bounded timeout and retain isolated logs/results.
- Only the QEMU/QemuRunner process started by the test is stopped. Normal regressions remain non-interactive.
- Existing profiles and older settings files remain compatible; host terminal state is restored on normal and failure exits if changed.

## Implementation and validation evidence

- QemuRunner preserves redirected stdin byte forwarding, polling Windows pipes with `PeekNamedPipe` so cancellation does not leave an uninterruptible read. Interactive console input uses cancellable key polling. Host input/output encodings and any changed Windows console mode are restored during cleanup.
- `Tests/run-kernel-regression.ps1 -SerialInputTest` uses isolated QemuRunner settings and per-run captures. It waits for the guest readiness marker, sends the NUL activation byte and `SER05-PING`, checks the exact `[SER05] ECHO:SER05-PING` response, concurrent serial logging, suite and persistent-worker markers, zero unexpected skips/failures, and clean stream-forwarding shutdown. The ordinary regression path remains non-interactive.
- The receive diagnostic probes for SER05 activation first, then drains and preserves pending UART bytes up to the receive-ring capacity before checking the hardware FIFO's empty status. On failure it emits a bitmask separating initialization, empty-read, zero-length, invalid-argument and capability checks.
- Native Visual Studio MSBuild passed for Kernel Debug/Release on x64 and ARM64 and QemuRunner Debug/Release on the x64 host. QemuRunner Release retains three existing nullable-analysis warnings; no build errors were reported. The regression harness self-test passed.
- x64 scripted Stdio: `serial-input-x64-20261214-203528-427-3fd34d8e` PASS (146 PASS, 1 unsupported SKIP, 0 FAIL); exact response, concurrent log and clean forwarding verified. Kernel image SHA-256: `2CF6B043640583A70D6C24DB910787C6A4B53361BDFA084C6F9384BADFE5ED3E`.
- ARM64 scripted Stdio: `serial-input-ARM64-20261214-203528-427-51b124aa` PASS (74/0/0); exact response, concurrent log and clean forwarding verified. Kernel image SHA-256: `34C02BD8888FCA5E36EEBCA7C55AEDFAEC6AAABC7CB9E9E792B8C67FBBB2AF5F`.
- Current-source non-interactive regressions also passed: x64 max `20261214-203558-157-max-e6d71af6` (145/1/0), qemu64 `20261214-203614-016-qemu64-a8a43daf` (141/5/0); ARM64 GICv3 baseline `arm64-baseline-gicv3-20261214-203558-335-f3117345` (73/0/0) and no-framebuffer `arm64-no-framebuffer-gicv3-20261214-203602-602-31680ccf` (72/0/0). Counts are PASS/SKIP/FAIL; all skips were expected unsupported-feature cases, and all suite and persistent-worker markers passed.
- Source revision: `6e3d1fe1470556afff7c6c407b6ad9c9dbb96211`; source-diff SHA-256 recorded by both final captures: `D014B4A58E39FBF7ED9BD5526D6C6FCDEB358B5435EBB6F05DEE8396B22D0008`. Failed diagnostic reproductions are retained under `%LOCALAPPDATA%\MyOSProj\KernelRegression\SER05-DiagFix`; final passing captures are under `SER05-DiagFix-final`.
- QEMU did not exit via the Ctrl+A-X sequence with redirected Windows stdio, so the harness stopped only its identified QEMU child. `OwnedStopCompleted=true`, `RunnerProcessForceKilled=false`, and `StreamForwardingClean=true`; QemuRunner exited with code `-1` after its child stopped. Runtime evidence is QEMU TCG only; physical UART behavior is not claimed.

## D4 follow-up — host EOF and shutdown semantics — PASS (2026-12-14)

- The scripted test now closes redirected host stdin after writing `SER05-PING`, then independently requires the exact guest echo, concurrent serial-log copy, suite and persistent-worker markers, and clean forwarding. It records `HostInputEofSent`, `ExactResponseObserved`, and `SerialLogCapturedConcurrently` separately from process shutdown.
- After acceptance markers, the test gives QemuRunner a bounded exit interval, then stops only the uniquely identified QEMU child owned by that capture. `GracefulStopCompleted` is false when QemuRunner exits with `-1` after child termination; `ForcedCleanup` records that child stop, while `RunnerProcessForceKilled` distinguishes a forced runner kill. Thus a successful transport/cleanup result does not claim graceful runner termination.
- A separate regression starts QemuRunner with the normal valid guest configuration, identifies and stops its owned QEMU child, and verifies a runner-managed nonzero exit, completed stdout/stderr draining, clean forwarding cancellation, released serial log, and no remaining owned QEMU process. It passes on x64 and ARM64; both runners exit `-1` and neither runner process is force-killed.
- x64 capture `serial-input-x64-20261214-223509-700-db29127d` passes (155/2/0 PASS/SKIP/FAIL); ARM64 capture `serial-input-ARM64-20261214-223534-066-4c08bd02` passes (115/1/0). Both record host-input EOF, exact echo, concurrent log, clean forwarding, owned-child cleanup and the unexpected-child-exit regression. In the main captures, `GracefulStopCompleted=false`, `OwnedStopCompleted=true`, `ForcedCleanup=true`, and `RunnerProcessForceKilled=false`.
- `Tests\run-kernel-regression.ps1 -SelfTest` passes. Both runtime captures use source revision `3b3eaafb361f5fc4666dc44cd9298fb3d8c470a6` and source-diff SHA-256 `56C509F4430CB89DBC70A62916A0D95DCB2E06746B77A5D64438E21E886CBAB0`. Runtime remains single-CPU QEMU/QemuRunner TCG; graceful runner exit, physical UART behavior and SMP are not claimed.
