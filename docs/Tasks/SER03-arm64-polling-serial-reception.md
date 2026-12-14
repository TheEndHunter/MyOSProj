# SER03 — ARM64 polling serial reception

**Baseline:** `c13670b06995bd59139f265214627e36dda03f87`

**Prerequisites:** SER01  
**Wave:** 6 | **Status:** VERIFIED
**Architecture scope:** `paired_backend` (ARM64)

## Objective and scope

Implement bounded polling receive through the firmware-discovered PL011 UART, retaining device-tree discovery and ACPI SPCR fallback. Do not add a hard-coded UART address or enable UART interrupts.

## Implementation steps

1. Extend the existing PL011 backend and preserve early output and firmware-established line settings.
2. Validate every accessed register against the discovered region, arithmetic, alignment, address translation and device-memory mapping attributes.
3. Read FIFO availability and receive error state with architecture-appropriate MMIO ordering.
4. Report missing, invalid or unmapped UARTs explicitly; update architecture-specific diagnostics.

## Acceptance criteria

- Ordered polling reception, empty FIFO, full-duplex output and error reporting match SER02 semantics.
- Missing/invalid device descriptions fail safely; no universal address is assumed.
- ARM64 Debug/Release builds and applicable GICv2/GICv3 QemuRunner regressions pass.
- x64 backend parity is tracked independently by SER02; this task does not close the shared `serial_phase1` gate.

## Current implementation and validation evidence

- The PL011 polling backend uses device-tree discovery with ACPI SPCR fallback, validates the complete register region through UARTIMSC, checks register translations and inherited Device memory attributes, and rejects overflowed or misaligned regions. It preserves firmware line settings, masks UART interrupts, enables RX without disabling TX, and performs bounded FIFO polling with DR/RSR error reporting and DSB ordering. Debug diagnostics exercise each DR/RSR error bit, counter accounting, and rejection of missing/wrong-architecture/malformed device descriptions without MMIO access.
- Native Visual Studio MSBuild 18.14.0-1.26580.1 `Rebuild` passed for ARM64 Debug/Release and x64 Debug/Release. ARM64 `Kernel.bin` SHA-256: Debug `71427B398F18A1F6DBBDDBBEB20982F65EA6D2ADC156062FF44CB7AAB44FABC6`; Release `296CFAB07C49C051903063C65C2A0F25416C0EEC299CE7739483B43DFDC5A876`. The regression harness self-test passed.
- Current-source Visual Studio QemuRunner/TCG regressions passed with suite and persistent-worker markers, all mandatory diagnostics, zero skips and zero failures. GICv2 baseline/no-framebuffer: 107/0/0 (`arm64-baseline-gicv2-20261214-210424-391-c860f1ce`) and 106/0/0 (`arm64-no-framebuffer-gicv2-20261214-210429-492-963e3f4c`). GICv3 baseline/no-framebuffer: 107/0/0 (`arm64-baseline-gicv3-20261214-210435-758-8a50550c`) and 106/0/0 (`arm64-no-framebuffer-gicv3-20261214-210440-193-de821333`).
- Scripted QemuRunner Stdio input passed on ARM64 (`serial-input-ARM64-20261214-210508-928-41045789`): the `SER05-PING` payload and exact guest response were observed, with concurrent serial logging and owned-process stop verified (108 PASS/0 SKIP/0 FAIL). This validates actual bidirectional byte transport in QEMU TCG.
- Synthetic register tests cover hardware error decoding and statistics; physical UART error injection, physical hardware and SMP remain unvalidated. GICv2/GICv3 differences are backend-specific; common serial contracts and diagnostic markers are shared with x64. The shared `serial_phase1` gate remains open pending SER06.
