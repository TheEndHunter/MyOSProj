# SER02 — x64 polling serial reception

**Baseline:** `c13670b06995bd59139f265214627e36dda03f87`

**Prerequisites:** SER01  
**Wave:** 6 | **Status:** VERIFIED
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
- ARM64 backend parity is tracked independently by SER03; this task does not close the shared `serial_phase1` gate.

## Current evidence and remaining limits

- The bounded 16550 LSR polling helper reports overrun, parity, framing, break and FIFO state without enabling UART interrupts. The shared debug diagnostic tests every raw LSR bit, decoded error flags and hardware-error counter accounting.
- Native Visual Studio MSBuild 18.14.0-1.26580.1 `Rebuild` passed for x64 Debug/Release and ARM64 Debug/Release. x64 `Kernel.bin` SHA-256: Debug `B1284F7234298FBFBA085716A963EF41A74D0052C4F10503DDBA5570FE03A023`; Release `CD6F9C8A2ADB105387E0C78D4CF0B9C9A8D145F5750AD37E5C225DF4261F55D5`. ARM64 build hashes are recorded in SER03. The regression harness self-test passed.
- Current-source x64 QEMU TCG captures passed with suite and persistent-worker markers, all mandatory diagnostics, zero unexpected skips and zero failures: `max` 147 PASS/1 expected unsupported SKIP/0 FAIL (`20261214-210350-754-max-a3b31447`) and `qemu64` 143/5/0 (`20261214-210406-073-qemu64-1303e64f`).
- Scripted QemuRunner Stdio input passed on x64 (`serial-input-x64-20261214-210447-697-3e4498fd`): the `SER05-PING` payload and exact guest response were observed, with concurrent serial logging and owned-process stop verified (148 PASS/1 expected unsupported SKIP/0 FAIL). This validates actual bidirectional byte transport in QEMU TCG.
- Synthetic register tests cover hardware error decoding and statistics; physical UART error injection, physical hardware and SMP remain unvalidated. ARM64 PL011 implementation and its runtime evidence are recorded in SER03; the shared `serial_phase1` gate remains open pending SER06.
