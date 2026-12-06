# D09 — Unify capability and ring policy

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** D08, O05

**Wave:** 9 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and boundaries

Extend current security authority to support driver principals and explicit u32 capability IDs without truncating old u8 CapabilityType values.

## Source anchors and owned changes

`LibKernel/System/Processes/SecurityManager.{h,cpp}`, `ProcessManager.h`, `KernelClock.h`; own `LibKernel/System/Drivers/DriverCapabilityPolicy.*` or common security extension.

New paths are proposals. Inspect existing project files and preserve conventions; do not change files owned by another active task except coordinated build/test registration.

## Implementation instructions (in order)

1. Inventory existing request/grant records, security lock and process mapping authorization. Preserve current legacy enum values and create explicit conversion from legacy API to common policy IDs.
2. Add kernel-owned policy table: capability ID, allowed ring mask, minimum verified trust, required usage, allowed operations, scope type and flags. Non-delegable core modifications have no granting path; unknown IDs deny.
3. Require manifest request before grant; check principal, ring, signed usages, policy, resource scope and actual kernel monotonic deadline. Fail closed on clock failure, revocation, expiry, invalid scope or no installed policy.
4. Provide AcquireAuthorization/Release or equivalent lease for use across resource mutation. Define revoke semantics: close new admission under lock, drain existing authorized work when necessary; do not hold security lock over arbitrary callback or blocking IPC.
5. Add quotas, explicit denial reasons and scoped query. Ensure authorization is rechecked at use, including registration and later dispatch. Add migration tests for ProcessCreate and MemoryMap.

## Acceptance criteria

- [ ] R2 native registration allowed only with matching grant; R2 compatibility/filter denied even at highest trust; R0 core-table modification always denied by policy.
- [ ] Expiry measured with KernelClock while APIC masked; missing clock denies. Scope mismatch and revocation denied.
- [ ] No ambient grant inheritance or user-supplied identity trust; existing process tests pass.
- [ ] Race test or deterministic interleaving: revoke prevents new leases while admitted operations finish.

## Stop condition / exclusions

No claim of malicious supervisor isolation. Trust input must originate from D11; synthetic trust restricted to test fixtures until production verification exists.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Design Driver Interface/Tasks/T05-unify-capability-and-ring-policy.md
