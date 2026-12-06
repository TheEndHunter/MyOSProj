# O07 — Trusted permission broker request protocol

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** O06, D05

**Wave:** 16 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and source anchors
SecurityManager, R2 host/IPC, trusted policy endpoint.

## Implementation steps (in order)
1. Create bounded request/reply format with trusted original principal, requested rights/scope, expiry and unique request token. Authenticate broker using kernel policy.
2. Core validates broker response against immutable request and maximum policy ceiling; reject replay, forged response or elevation. Temporary grants use monotonic clock.
3. Define cancel, timeout, broker exit and service-unavailable paths that deny by default. Record audit decision.

## Acceptance tests
- [ ] Forged/replayed/expired responses rejected; broker failure does not grant.
- [ ] Rights attenuation and revocation tested.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- My OS Security Roadmap.md
- Design Driver Interface/03-OTHER-ROADMAP-WORK.md W09
- prompt_08.md
