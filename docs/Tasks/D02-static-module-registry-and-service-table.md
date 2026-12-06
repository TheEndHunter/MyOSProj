# D02 — Static module registry and service table

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** D01, O02, D12, D13

**Wave:** 12 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and boundaries

Implement common lifecycle for trusted built-ins, with fake drivers before migrating hardware. Dynamic images use same manager later.

## Source anchors and owned changes

`LibKernel/System/Drivers/DriverManager.*`, `DriverLifecycle.*`; coordinator-owned `Kernel/Kernel.cpp` registration hook.

New paths are proposals. Inspect existing project files and preserve conventions; do not change files owned by another active task except coordinated build/test registration.

## Implementation instructions (in order)

1. Implement kernel-only RegisterBuiltin with core provenance, ABI negotiation and validated mandatory callback presence; copy native table. Built-in test driver callbacks count invocations and inject errors.
2. Implement Initialize/Start/Stop/Unload with state graph from contract. Stage resources and interfaces privately until Start succeeds; mark Quiescing before closing new operations. Do not allow direct driver state changes.
3. On Initialize/Start failure rollback resources in reverse order using cleanup journal; partial cleanup leaves Failed/Quarantined with code pinned. Call Unload only when allowed, after refs and worker/IRQ/device ownership drained. Reject self-unload or defer to manager worker.
4. Support Query of core snapshot without calling driver. Optional operations return NotSupported until D04; no advertised feature without implementation.
5. Expose manager operation authorization through D09 and log state transitions. Never hold manager lock while invoking callbacks; preserve interrupt/preemption context.

## Acceptance criteria

- [ ] Happy path exact callback order and state snapshots; illegal transitions rejected.
- [ ] Injected failure at each stage cleans resources or leaves explicit pinned quarantine; no dangling callbacks.
- [ ] Active execution reference blocks unload; successful retry after drain; unsupported unload honored.
- [ ] Built-in KTest fixture runs without dynamic loading.

## Stop condition / exclusions

Do not migrate AHCI yet or enable dynamic entry. D13 adds dependency/interface lifetime; D16 does real driver migration.

## Consolidated requirements / baseline-specific correction
D12 owns registry/ref storage, D13 owns dependency/interface broker. Here implement lifecycle transitions and rollback for static built-ins atop D12; do not build a duplicate table or graph. Query and static load/unload only; suspend/configure/update belong to D04.
These corrections take precedence over older overlapping steps above; do not expand scope into named sibling tasks.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#D02
- Design Driver Interface/Tasks/T09-static-driver-lifecycle-manager.md
