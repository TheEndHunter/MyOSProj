# C04 — Runtime notification and subscription delivery

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** C01, O04, I04

**Wave:** 14 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Current implementation / gap
Existing KernelEvent is a synchronization primitive, not publish/subscribe system.

## Source anchors and likely edit scope
proposed System/Events/SystemEventManager.*; ProcessManager.*; ThreadManager.*; SecurityManager.*; module and device interfaces

## Implementation steps
1. Define event subscription scope and access policy, bounded queues with sequence numbers and overflow/resync markers. Separate kernel-published from module-published namespaces.
2. Implement subscribe/unsubscribe/query/poll/wait and delivery to kernel workers or R2 IPC endpoint. Copy payload; never publish mutable object pointers or sensitive data without access checks.
3. Add hooks after committed process/thread lifecycle transitions, capability grant/revoke, module/driver state and device events when those providers exist. Avoid invoking subscribers under source locks.
4. Use object/resource IDs and timestamps; capture before source object destruction if needed. Handle unsubscribe while delivery in flight and subscriber death.
5. Define low-memory/emergency notification as coalesced preallocated signal; no allocation or blocking in critical paths.

## Acceptance tests / definition of done
- [ ] Subscribers receive ordered committed events; denied scope sees no private event.
- [ ] Overflow marker allows resync, unsubscribe/death drains references; callbacks do not deadlock producer.
- [ ] Process and capability diagnostics unchanged.

## Out of scope / safety boundary
No promise of global total ordering or lossless unbounded queues.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#C04
- Design Driver Interface/Tasks/T23-kernel-event-registry-and-deferred-delivery.md
- OS Event Model Design/T23-kernel-lifecycle-notifications-and-subscriptions.md
