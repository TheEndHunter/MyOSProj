# D06 — Loadable exception, interrupt and syscall policy modules

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** D02, I04, U05, D10, D12

**Wave:** 14 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Current implementation / gap
Existing vector registry has active callback counts but no module ownership; syscall scaffold disabled until U04.

## Source anchors and likely edit scope
InterruptDispatcher.*; ExceptionDispatcher.*; SyscallDispatcher.*; proposed System/Modules/HandlerRegistry.*, ServiceRegistry.*

## Implementation steps
1. Keep separate typed dispatch paths; implement shared module reference/lifetime infrastructure. Registration descriptor uses version/size, module ID (derived from trusted caller), handler kind, logical ID/resource, ABI/architecture, allowed context, capabilities and native callback or IPC endpoint.
2. Use core-owned copied descriptors; reject unsupported disposition, ID collision, reserved core IDs and invalid executable callback range. Do not allow caller to supply arbitrary privilege/owner.
3. Add registered -> quiescing -> detached state; atomically obtain active reference before releasing registry lock; invoke outside lock; release reference on all paths. Critical handlers cannot be replaced or unloaded.
4. Support scoped IRQ registration via I08, exception policy/notification via U02 and native services via U04 when available. Until dependencies ready, reject unsupported categories rather than pretending installed.
5. Add passive query/enumerate and exact removal; self-removal returns WouldDeadlock or defers. Keep provider ID stable across update while instance token prevents stale completion reuse.

## Acceptance tests / definition of done
- [ ] Duplicate/reserved registration denied; callback holds module reference while active.
- [ ] Unregister races dispatch, timeout, reentrant registration, wrong owner and stale token tests.
- [ ] Existing IRQ and syscall gates continue correct.

## Out of scope / safety boundary
No dynamic loader or R2 IPC transport; do not introduce a second raw vector registry.

## Consolidated requirements / baseline-specific correction
Register handler/service ownership through D12 and existing I04/U05; kernel core resources reserved by D10. R2 receives sanitized deferred events only; D15 handles interception, D18 handles on-demand activation.
These corrections take precedence over older overlapping steps above; do not expand scope into named sibling tasks.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#D06
- OS Event Model Design/T21-module-owned-handler-and-service-registries.md
