# I04 — Interrupt module lifetime and deferred dispatch

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** I01, I08, S04

**Wave:** 13 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: InterruptDispatcher, driver interface consumers. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Keep entry, vector ownership, frame validation and EOI core-owned
2. register typed handlers with context constraints and in-flight lifetime
3. permit deferred work only via bounded queue
4. make unregister mask/detach then drain outside IRQ, reject self-unregister
5. do not demand-load arbitrary modules in IRQ


## Acceptance tests and evidence

- [ ] Concurrent dispatch/unregister model test, reserved vectors rejected, no callback after drain.
- [ ] IRQ path allocation-free.
- [ ] self-unregister fails explicitly.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Consolidated requirements / baseline-specific correction
Defer work out of hard IRQ; bounded preallocated queue, in-flight references, mask/ack source and safe cancellation; do not wait under IRQ lock. I08 owns IRQ registration and PCI routing, D06 owns module service publication.
These corrections take precedence over older overlapping steps above; do not expand scope into named sibling tasks.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#I04
- Design Driver Interface/Tasks/T26-interrupt-ownership-deferred-work-and-fault-routing.md
- OS Event Model Design/T08-deferred-work-and-asynchronous-interrupt-completion.md
