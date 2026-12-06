# D18 — On-demand service activation

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** D03, D04, D06, U05

**Wave:** 15 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Current implementation / gap
No eligible on-demand provider discovery/load; critical entry paths must remain resident.

## Source anchors and likely edit scope
System/Modules/; System/Processes/SyscallDispatcher.*; FileSystem/VirtualFileSystem.*; System/IPC/

## Implementation steps
1. Create trusted service-to-provider manifest index; validate reserved namespace and unique provider mapping before accepting. Support residency Core/Boot/Device/OnDemand/Transient.
2. Dispatcher authorizes caller before activation, verifies passive context and no held incompatible locks, pins request and queues activation worker. IRQ/NMI/fault/scheduler paths never call loader; return defined unavailable or use resident fallback.
3. Coalesce concurrent activation of same provider with bounded wait; detect dependency cycles and recursion (loader/VFS/security itself must be resident). Revalidate caller grant after waiting, then dispatch via registry.
4. Add timeout, failure cache/backoff and cancellation; no arbitrary path selected from user ID. Idle unload uses D04 and only when no active consumers or resources.
5. Integrate one simple optional service and query diagnostics.

## Acceptance tests / definition of done
- [ ] First authorized request loads provider once; concurrent requests share activation; denied request does not load.
- [ ] Fault/IRQ context rejects activation; missing provider or cycle returns bounded failure.
- [ ] Provider crash/unload and next activation handled without stale reference.

## Out of scope / safety boundary
No on-demand paging of critical handlers or automatic unsigned driver install.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- OS Event Model Design/T26-on-demand-service-activation.md
