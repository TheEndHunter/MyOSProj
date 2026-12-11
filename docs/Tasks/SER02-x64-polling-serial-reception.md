# SER02 — x64 polling serial reception

**Baseline:** `c13670b06995bd59139f265214627e36dda03f87`

**Prerequisites:** SER01  
**Wave:** 6 | **Status:** VERIFICATION_REQUIRED  
**Architecture scope:** `paired_backend` (x64)

## Objective and scope

Implement bounded, polling receive for the existing COM1 16550-compatible backend. Keep the public contract common and report UART absence and hardware receive errors explicitly. Do not enable UART interrupts or create another hardware FIFO reader.

## Implementation steps

1. Inspect current COM1 initialization/transmit symbols and project inputs; preserve transmit and panic output.
2. Add a bounded non-blocking read helper that reports data-ready, overrun, parity, framing, break and FIFO error state.
3. Reject an absent/floating UART safely, preserve configuration where possible, and expose polling capability.
4. Move serial assembly to a dedicated source only if it avoids coupling to interrupt stubs; update all x64 project configurations if moved.

## Acceptance criteria

- Empty, single-byte, ordered, full-duplex and hardware-error cases are covered.
- No receive path performs unbounded polling or enables UART interrupts.
- x64 Debug and Release builds pass; current-source x64 regression captures pass.
- ARM64 backend parity remains tracked by SER03; x64 completion alone does not close the Phase 1 gate.

## Current evidence and remaining validation

- COM1 initialization now detects a floating/unavailable UART without changing the existing successful initialization and transmit contract. The 16550 LSR polling helper is bounded, reports overrun/parity/framing/break/FIFO errors, and remains in `KernelSerialX64.inc`, included by the existing x64 assembly input. UART interrupts remain disabled.
- Native Visual Studio MSBuild 18.14.0 x64 Debug/Release and ARM64 Debug/Release builds pass. The x64 Debug `Kernel.bin` SHA-256 is `43897E5B044542FBFBD69531DDBC2182B39F5A028411B21F0EF766E9B9368A8E`; x64 Release is `0D355EC49504C99145A740614E3825BAC17AC82CE75C7E17487DC38C8A27C52D`. ARM64 Debug/Release hashes are `755D2E70407F8944150B6A561DE07A6B77AF8644203649581A65F7486F4A63B1` and `676E6DA3D62C3FF59C66932A709F31311FBBD3008DA0C82AF0110E7AD798AF13`.
- Current-source QEMU TCG captures pass on `max` (127 PASS / 1 expected unsupported SKIP / 0 FAIL; run `20261211-193106-194-max-84a081c6`) and `qemu64` (123 PASS / 5 expected unsupported SKIPs / 0 FAIL; run `20261211-193121-421-qemu64-1c1f63ba`). Both reached the suite and persistent-worker markers and passed the COM1 supported/empty-read, zero-length, invalid-parameter and polling-capability diagnostic. The regression harness self-test also passes.
- `GetAvailableBytes`, `FlushReceiveBuffer` and `GetStatistics` remain explicitly `ReceiveUnavailable` until SER04 supplies synchronized buffer/accounting semantics. Runtime evidence is limited to empty receive state and API validation. Host-injected byte ordering, receive while transmitting, and hardware error injection have not been tested; keep the task `VERIFICATION_REQUIRED` until SER05/SER06 can exercise actual bytes. Physical UART and SMP behavior are not claimed.
