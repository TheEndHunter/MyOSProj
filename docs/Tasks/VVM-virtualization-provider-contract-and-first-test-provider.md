# VVM — Virtualization provider contract and first test provider

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** D19

**Wave:** 17 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.


## Operations
VMCreate/Destroy/Run/MapMemory/InjectInterrupt

## Implementation steps
1. Use D19 registry and versioned IPC wire conventions. Assign explicit operation IDs in the allocated namespace with I01 integration owner; no collisions or direct table modification.
2. Define VM/vCPU handle, guest memory scope and bounded exit record; validate hardware virtualization support and core ownership of control state, interrupt injection scope and guest mapping lifetime. Contract and mock backend first; do not enable VMX/SVM/EL2 without separate audited architecture work.
3. Define typed handles/rights, bounded input/output size, deadline and cancellation behavior. Resolve trusted caller identity, enforce capability and quotas at side effects; copy data via established IPC/user copy.
4. Build a deterministic test provider with no dependency on unimplemented hardware. Keep it opt-in, register real production availability only after real backend validated. Return NotSupported for unimplemented operations.
5. Add tests and update provider documentation with exact supported subset, statuses and resource lifecycle.

## Acceptance
- [ ] Valid minimal operation succeeds through authorized IPC and typed handle.
- [ ] Invalid version/size/handle, wrong owner and quota excess denied; timeout and provider death release refs.
- [ ] Family-specific behavior above tested; no production feature claim based on mock.
- [ ] Existing KTests pass; exact build/runtime evidence recorded.

## Out of scope
Complete hardware driver, full subsystem stack or compatibility API. Create separate implementation tickets if prerequisites not yet present.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- OS Event Model Design/T37-VM.md
