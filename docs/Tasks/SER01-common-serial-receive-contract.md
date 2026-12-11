# SER01 — Common serial receive contract

**Baseline:** `c13670b06995bd59139f265214627e36dda03f87`

**Prerequisites:** B04, I06  
**Wave:** 5 | **Status:** VERIFIED  
**Architecture scope:** `shared` (x64, ARM64)

## Objective and scope

Extend `KernelSerial` with a common, fixed-width receive API without changing existing transmit behavior or enum values. Define explicit statuses, capability and statistics structures, pointer/length validation, empty/partial/zero-length semantics, timeout and execution-context rules, and unsupported/unavailable behavior. Distinguish hardware capability from enabled state and represent unknown FIFO capacities explicitly. Do not add shell, session, authentication, or terminal concerns to the transport.

## Implementation steps

1. Inspect both existing transmit paths and preserve early boot and panic output.
2. Append status values; define receive, bulk-read, timeout, capability, statistics, interrupt-enable and flush contracts.
3. Keep architecture register layouts private and return explicit unavailable/unsupported statuses until each backend is implemented.
4. Document ownership, concurrent access, cancellation, device failure and counter semantics.

## Acceptance criteria

- Existing public functions and numeric status values remain unchanged.
- x64 and ARM64 expose identical common declarations and semantics.
- Invalid pointers, zero-length operations and uninitialized/unavailable devices have defined results.
- No unimplemented operation reports success; existing output behavior is preserved.
- Native x64 and ARM64 Debug/Release builds pass.

## Execution rules

Implement only the common contract in this task. Update the manifest, task index and both roadmaps with actual build evidence; leave receive backends to SER02/SER03.

## Verification evidence

- The common receive API, appended status values, capability/statistics structures, parameter validation and explicit unavailable-operation results are implemented identically for x64 and ARM64. Existing transmit entry points and early/panic output paths are unchanged.
- Native Visual Studio MSBuild 18.14.0 `Kernel.vcxproj` Debug and Release builds pass for x64 and ARM64. The builds used the current working tree based on `c13670b06995bd59139f265214627e36dda03f87`, preserving the pre-existing S11 working-tree changes.
- x64 Debug `Kernel.bin` SHA-256: `DEE814FCC97BA29B1837B0348873FF646E20A5D34719FA47708B93197B548019`; x64 Release: `2CC0FE85C4E20A8411EA092B22AFD790D765701F109F9DECDEF62ECA70836CB5`.
- ARM64 Debug `Kernel.bin` SHA-256: `359F8E20DCDFB888B4FBEF29A909E2105E4EAFA864951F1FF430E133F0BCACA6`; ARM64 Release: `AA31DF23AF3C6B1CDD6580ABDF52450FAC9EABE684AD53F9C6B2CB07FD05C2B8`.
- Runtime transport is not required for this API-only task and is not claimed. Receive operations remain explicitly unavailable until their architecture backends and common buffer are implemented in SER02–SER04. Builds emitted existing D9025 and LNK4210 warnings.
