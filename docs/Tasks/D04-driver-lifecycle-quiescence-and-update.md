# D04 — Driver lifecycle quiescence and update

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** D02, S04, D03

**Wave:** 14 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and boundaries

Extend basic lifecycle with transactional suspend/resume/configuration and update. Implement safely on fake providers before enabling real hardware updates.

## Source anchors and owned changes

`Drivers/DriverLifecycle.*`, new `DriverConfiguration.*`, `DriverUpdate.*`; static fake drivers for tests; dynamic backend D03 optional.

New paths are proposals. Inspect existing project files and preserve conventions; do not change files owned by another active task except coordinated build/test registration.

## Implementation instructions (in order)

1. Define typed property namespace/id/type/length, schema, permissions, ranges and restart flag; validate buffers, query size, stage configuration and commit or rollback. Kernel metadata query never invokes driver.
2. Suspend: close new work, quiesce operations, drain IRQ/DMA, invoke suspend, transition only on success; resume reacquires required grants/resources and publishes after success. Timeout never implies safe forced stop.
3. Update transaction: verify candidate and ABI/dependencies, quiesce old, export versioned pointer-free state, stage candidate, import state, transfer exclusive resources only after old relinquishes them. Never run both with exclusive device ownership.
4. Atomically switch compatible broker target; old refs pin old code until drained. Rollback old provider only if state/hardware restoration proven, else leave device offline/reboot-required. Explicitly honor boot-critical/non-updateable policy.
5. Add state/operation diagnostics, failed candidate injection, cancellation and retry tests. Dynamic update enabled only after D03 verifies both images; R2 update via D05 later.

## Acceptance criteria

- [ ] Invalid property, unauthorized caller and wrong schema rejected without mutation.
- [ ] Suspend/resume transitions and blocked operations verified; failed suspend leaves explicit safe state.
- [ ] Successful fake update switches endpoint once, no double ownership; failed update rolls back or marks offline.
- [ ] Active refs prevent old image release; unsupported features truthfully reported.

## Stop condition / exclusions

No hot patching code in place. Do not enable real hardware live update without per-driver recovery tests.

## Consolidated requirements / baseline-specific correction
Implement suspend/resume/configure/update and draining, rollback replacement and quarantine failed device; retain references until IRQ/DMA/IPC work drains. Dynamic replacement only once D03 available.
These corrections take precedence over older overlapping steps above; do not expand scope into named sibling tasks.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#D04
- Design Driver Interface/Tasks/T25-suspend-configure-update-and-recovery.md
- OS Event Model Design/T25-module-lifecycle-quiescence-and-replacement.md
