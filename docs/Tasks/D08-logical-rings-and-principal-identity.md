# D08 — Logical rings and principal identity

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** D01, O01

**Wave:** 5 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and boundaries

Represent an authenticated execution principal separately from process environment, syscall personality and image format. Preserve existing process APIs and privileged callback behavior.

## Source anchors and owned changes

`LibKernel/System/Processes/ProcessManager.{h,cpp}`, `ThreadManager.{h,cpp}`, `SecurityManager.h`; own `LibKernel/System/Drivers/DriverPrincipal.*` plus narrow process identity integration.

New paths are proposals. Inspect existing project files and preserve conventions; do not change files owned by another active task except coordinated build/test registration.

## Implementation instructions (in order)

1. Define immutable principal kind Core/Driver/Process, ID, ring, verified image identity and architecture/width. Core identity cannot be allocated by a driver. Create driver principals only through manager-controlled construction; process ring assignment only through trusted kernel creation policy.
2. Keep legacy ProcessEnvironment values as execution-environment fields, not hardware privilege or ring; introduce separate metadata through trusted creation entry. Existing creation defaults must not gain extra privilege.
3. Add trusted current execution principal retrieval: scheduler-owned current thread/process and explicit scoped native driver callback context; nested calls restore previous context. Never authorize based solely on supplied ProcessId or DriverHandle.
4. Track principal lifetime, owner reference, invalidation and stale ID rejection. No public elevation function; a driver cannot mutate assigned ring. Add fake principal fixtures in Debug only.
5. Document initial shared supervisor R0/R1 limitations and hardware-enforced R2/R3 only when user entry exists.

## Acceptance criteria

- [ ] Forged identity, ring escalation and stale principal denied.
- [ ] Nested native dispatch restores previous principal; process-associated privileged callback does not gain that process’s capabilities automatically.
- [ ] Existing process creation/address-space/clock tests still pass.
- [ ] No new user entry or active privilege transition.

## Stop condition / exclusions

M04/U01 later establish actual user execution and trusted caller capture. No capability policy duplication here.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Design Driver Interface/Tasks/T04-logical-rings-and-principal-identity.md
