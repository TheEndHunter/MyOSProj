# D12 — Driver registry and execution references

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** D07, D09, D10, O02

**Wave:** 10 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and boundaries

Implement bounded kernel-owned driver package/module/instance records with safe reference admission and closing.

## Source anchors and owned changes

`LibKernel/System/Drivers/` new `DriverRegistry.*`; read `ThreadManager.cpp`, `IrqSpinLock.h` for lock and lifetime patterns.

New paths are proposals. Inspect existing project files and preserve conventions; do not change files owned by another active task except coordinated build/test registration.

## Implementation instructions (in order)

1. Define fixed-capacity registry (initial 64 instances; explicit CapacityExceeded), nonzero monotonic opaque IDs, separate module and instance records, owner principal, ring, trust, states and reference counters. No public pointers to records.
2. Implement create/query, transition validation, acquire execution reference, close admission, release and final remove; serialize close/acquire under same lock. Ref count overflow and handle exhaustion fail closed; never reuse stale handle IDs.
3. Return copied snapshots with size/version; separate driver-private native context from kernel metadata. No arbitrary caller can change state.
4. Track registration/resource cleanup journal entries with owner and release operation; reserve before publication; no callback under registry lock. Use explicit retry-safe teardown when cleanup cannot finish.
5. Test fake instances without loader or security grants; expose private kernel internal creation path only.

## Acceptance criteria

- [ ] Stale and invalid handles, duplicate module identities, capacity and overflow rejected.
- [ ] No ref acquisition after closing; removing active record returns Busy; release then remove succeeds.
- [ ] Concurrent/interleaved admission-close tests with deterministic harness.
- [ ] Driver code not invoked under registry lock.

## Stop condition / exclusions

No lifecycle callbacks yet; D02 uses this registry. No dynamic allocation unbounded by capacity.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Design Driver Interface/Tasks/T08-driver-registry-and-execution-references.md
