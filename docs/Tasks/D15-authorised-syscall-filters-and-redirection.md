# D15 — Authorised syscall filters and redirection

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** U05, D09, D06, C03

**Wave:** 15 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and boundaries

Add narrowly scoped pre/post filters for approved R0/R1 principals. Kernel owns final security and register validation.

## Source anchors and owned changes

`LibKernel/System/Processes/SyscallServiceDispatch.*`; new `SyscallFilterRegistry.*`.

New paths are proposals. Inspect existing project files and preserve conventions; do not change files owned by another active task except coordinated build/test registration.

## Implementation instructions (in order)

1. Define filter registration with namespace/op/ABI scope, pre/post phase, priority, trust usage and owner reference. Reject R2 registration regardless of trust. Validate supported execution context and bounded filter count.
2. Snapshot original caller and request; invoke sorted filters outside locks with sanitized copies. Allow typed Continue/Deny/Redirect/ModifyAllowedFields only; enforce per-operation schema and permitted modification mask.
3. Re-resolve redirected operation through normal registry, limit redirection depth (initial 4), reject loops, recheck caller authorization and validate all arguments after every effective redirect. Provider identity never replaces original caller.
4. Post filters may modify only declared result fields; validate result and preserve original frame, SP/IP/flags and core security state. Denial and filter failure follow core fail-closed policy for protected operations.
5. Drain filters on unregister/owner unload; prohibit self-removal in callback or defer. Test with synthetic contexts; add end-to-end test only if U04 ready.

## Acceptance criteria

- [ ] R2 denied; R1/R0 needs specialist grant and valid scope.
- [ ] Redirect to unauthorized operation denied; loops/depth and malformed modification rejected.
- [ ] Original caller/frame unchanged; post filter cannot modify control state or bypass denial.
- [ ] Unregister while in flight prevents new calls and pins provider.

## Stop condition / exclusions

Do not add arbitrary syscall table patching, global tracing of private user buffers or foreign ABI semantics.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Design Driver Interface/Tasks/T22-authorised-syscall-filters-and-redirection.md
