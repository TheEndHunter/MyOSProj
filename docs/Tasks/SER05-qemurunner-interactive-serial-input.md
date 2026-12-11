# SER05 — QemuRunner interactive serial input

**Baseline:** `c13670b06995bd59139f265214627e36dda03f87`

**Prerequisites:** B02, B09  
**Wave:** 6 | **Status:** NOT_STARTED  
**Architecture scope:** `platform_scoped` (Windows QemuRunner; x64 and ARM64 guests)

## Objective and scope

Preserve the existing redirected-stdin-to-QEMU-stdio forwarding and extend it only as needed for deterministic host input, concurrent serial logging and clean cancellation. Reuse the Visual Studio QemuRunner path for ARM64 and existing x64 capture infrastructure. Do not expose a network serial endpoint or replace file capture for ordinary regressions.

## Acceptance criteria

- Interactive and scripted bytes reach both guest architectures through `SerialTarget=Stdio`; output remains capturable concurrently.
- Automated tests wait for readiness, inject a known sequence, verify the exact guest response, enforce a bounded timeout and retain isolated logs/results.
- Only the QEMU/QemuRunner process started by the test is stopped. Normal regressions remain non-interactive.
- Existing profiles and older settings files remain compatible; host terminal state is restored on normal and failure exits if changed.
