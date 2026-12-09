# U05 — Kernel syscall service registration and ABI table

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** U04, D10, U07

**Wave:** 12 | **Status:** Verification required / not assigned

**Architecture scope:** `shared`; registration, authorization and dispatch must be tested through both native syscall entry backends, U04 (x64) and U07 (ARM64).

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and boundaries

Create a registry independent of actual architecture entry; kernel owns syscall numbers/table and drivers register logical services by key.

## Source anchors and owned changes

`LibKernel/System/Processes/SyscallDispatcher.*`; new `SyscallServiceRegistry.*` and `SyscallServiceDispatch.*`. Coordinate header changes with U08/U04.

New paths are proposals. Inspect existing project files and preserve conventions; do not change files owned by another active task except coordinated build/test registration.

## Implementation instructions (in order)

1. Implement registry key from contract, bounded 256 registrations, duplicate detection, owner and caller grants, schema ID and maximum IO sizes. Separate register-native and register-compat capability checks. Native matching is against kernel ISA/width, not provider width. Reject R2 compatibility registration at all trust levels.
2. Define reserved core operation to invoke registered service by handle or namespace/service/operation; no user-selected raw pointer. Keep core operation numbers reserved. Test dispatcher using synthetic validated U08 contexts for both native architectures before enabling CPU entry.
3. Acquire provider reference and caller authorization at dispatch, validate inputs with schema and user-copy rules, release lock before invoking native callback, validate bounded output and release references on every error.
4. Mark owner registrations closing during stop/unload, reject new requests, drain admitted requests and remove entries. Revocation invalidates admission. Reserve IPC adapter for D05 (return ProviderUnavailable until ready).
5. Do not change `InstallAbiHandler` readiness in this task. Add core Echo/test operation only behind diagnostic or explicitly enabled policy.

## Acceptance criteria

- [ ] Duplicate key/ABI collision rules tested; R2 native allowed with grant and compat denied.
- [ ] Unknown op, revoked provider/caller, invalid size and stale handle denied; core reserved key cannot be claimed.
- [ ] In-flight dispatch pins provider and unregister is retry-safe.
- [ ] Synthetic dispatch passes while actual entry remains disabled.
- [ ] Shared registration, authorization and dispatch semantics pass through both x64 and ARM64 entry backends; do not mark the shared service gate complete with only one backend.

## Stop condition / exclusions

U04 activates entry; D15 adds filters, D05 R2 transport. No unconditional syscall registration success.

## Consolidated requirements / baseline-specific correction
Use kernel-owned registry with per-service capability, ABI/version, allowed execution context and lifetime refs; no arbitrary table writes. D15 owns authorized filters/redirection; U09/U10/U11 own additional service families.
These corrections take precedence over older overlapping steps above; do not expand scope into named sibling tasks.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#U05
- Design Driver Interface/Tasks/T15-syscall-service-registry-and-safe-dispatch.md
