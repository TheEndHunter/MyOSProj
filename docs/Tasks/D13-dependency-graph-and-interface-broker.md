# D13 — Dependency graph and interface broker

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** D12

**Wave:** 11 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and boundaries

Resolve versioned dependencies and provide kernel-owned handles to offered service interfaces.

## Source anchors and owned changes

`LibKernel/System/Drivers/DriverDependencies.*`, `DriverInterfaceBroker.*`; existing VFS and BlockDevice headers as consumers, no changes to them yet.

New paths are proposals. Inspect existing project files and preserve conventions; do not change files owned by another active task except coordinated build/test registration.

## Implementation instructions (in order)

1. Normalize dependency GUID/interface-major/minor constraints; validate duplicate/cycle/self dependencies before initialization. Topologically order required dependencies; optional missing dependencies do not block load unless declared required.
2. Register interface descriptor only for owner with grant and compatible manifest offer; provisional until Start commits. Enforce unique service key or explicit multi-instance selection. Validate native function table range/size; R2 endpoint placeholder may only be registered after D05.
3. Implement AcquireInterface, Invoke/ReleaseInterface and provider lifetime pin. Authorize caller at acquisition and operation, never return raw native pointer across isolation boundary.
4. Close provider admission on stop; dependencies prevent unloading required provider until dependents stop or release. Reject unload with unresolved refs and provide query reason.
5. Use deterministic graph and failure cleanup tests; document lock order across registry/broker.

## Acceptance criteria

- [ ] Missing/incompatible dependency and cycles rejected with no partial publication.
- [ ] Authorized matching version acquires interface; unauthorized or stale handle denied.
- [ ] Provider unload blocked while dependent reference held; release enables safe cleanup.
- [ ] Failure in provider Start never leaves visible service.

## Stop condition / exclusions

No general IPC or live replacement here. Native broker can be tested with built-ins.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Design Driver Interface/Tasks/T10-dependency-graph-and-interface-broker.md
