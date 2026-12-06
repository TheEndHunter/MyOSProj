# D01 — Driver ABI and privilege domain specification

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** L08

**Wave:** 4 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and boundaries

Implement only the common definitions from the shared contract, including distinct native and wire records; freeze layouts before dependent implementations.

## Source anchors and owned changes

`LibCommon/FixedWidth.h`, `LibCommon/Executable/`, `docs/prompt_09.md`; own `LibCommon/DriverABI/DriverTypes.h`, `DriverStatus.h`, `DriverManifest.h`, `DriverInterface.h`, `DriverMessages.h` and ABI layout tests.

New paths are proposals. Inspect existing project files and preserve conventions; do not change files owned by another active task except coordinated build/test registration.

## Implementation instructions (in order)

1. Use fixed-width integer aliases and define GUID, version, opaque handle, architecture, width, calling convention, ring, type and status enumerations with explicit values; keep existing ProcessEnvironment and SyscallAbi intact.
2. Define manifest header and capability/dependency/interface/device-match records with size/version, offsets/counts; document byte encoding and field offsets. Use one byte order and no implicit padding in persistent layouts.
3. Define native DriverEntry and lifecycle table signatures. Lifecycle requests have explicit reason/version, context and bounded buffer; callback tables are native-only. Define pointer-free message headers and operation IDs for R2 lifecycle and interfaces.
4. Define feature flags separately from permission IDs and service GUIDs; unsupported features return NotSupported. Record ABI version negotiation and statuses for incompatible headers.
5. Add compile-time size and offset assertions for every wire struct and 32/64-bit test fixtures. Publish exact ABI constants and signatures in `docs/driver-work/ABI-v1.md` before merging.

## Acceptance criteria

- [ ] All fixed-width wire layouts identical across supported 32/64-bit compile configurations.
- [ ] Native table pointer widths intentionally differ; no pointer fields in wire structs.
- [ ] Unknown required flags, reserved field requirements and version policy documented.
- [ ] No kernel runtime dependencies in LibCommon.

## Stop condition / exclusions

Do not implement loader, signature verifier or manager. Any unresolved layout decision is a blocker for dependent tasks; coordinator freezes once.

## Consolidated requirements / baseline-specific correction
Use the detailed shared driver ABI contract; separate native callback tables from fixed-width pointer-free wire messages, feature IDs from grants, size/version negotiated. R0/R1 same-CPL trust, R2 mediated, R3 applications. x64 native R2 defaults to x64 only; X03 enables separately validated compatibility.
These corrections take precedence over older overlapping steps above; do not expand scope into named sibling tasks.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#D01
- Design Driver Interface/Tasks/T02-freeze-shared-driver-abi.md
