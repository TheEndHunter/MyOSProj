# SER03 — ARM64 polling serial reception

**Baseline:** `c13670b06995bd59139f265214627e36dda03f87`

**Prerequisites:** SER01  
**Wave:** 6 | **Status:** VERIFICATION_REQUIRED  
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
- x64 backend parity remains tracked by SER02; ARM64 completion alone does not close the Phase 1 gate.

## Current implementation and validation evidence

- The PL011 polling backend now uses device-tree discovery with ACPI SPCR fallback, validates the complete register region through UARTIMSC, checks register translations and inherited Device memory attributes, and rejects overflowed or misaligned regions. It preserves the firmware line configuration, masks UART interrupts, enables RX without disabling TX, and performs a single bounded FIFO poll with PL011 DR/RSR error reporting and DSB ordering.
- The common serial KTest now runs on x64 and ARM64 in the same position in each suite. The regression harness requires its marker on both architectures and classifies an unavailable PL011 as an explicit capability skip. `Tests/run-kernel-regression.ps1 -SelfTest` passes, including required-diagnostic and skip classification checks.
- Current-source x64 QEMU regressions pass after the shared diagnostic refactor: `max` 127 PASS/1 expected unsupported SKIP/0 FAIL (`20261211-194053-672-max-2c3bc3c8`) and `qemu64` 123/5/0 (`20261211-194111-505-qemu64-3dc4ccff`). Both passed the serial receive diagnostic; this is x64-only regression evidence, not ARM64 validation.
- Visual Studio's `run_build` reported success for `Kernel.vcxproj`, but did not report the selected platform/configuration. The ARM64 Debug image still has its earlier hash (`755D2E70407F8944150B6A561DE07A6B77AF8644203649581A65F7486F4A63B1`), so that build result is not counted as current-source ARM64 validation. The command environment has no native `MSBuild.exe`; `dotnet msbuild` cannot import `Microsoft.Cpp.Default.props`. ARM64 Debug/Release builds and GICv2/GICv3 runtime captures remain unverified.
- No host-injected byte ordering, receive-while-transmit, or hardware-error injection is claimed. The Phase 1 gate still requires demonstrated bidirectional host/guest transport on both architectures.
