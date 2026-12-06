# O08 — Persistent permission policy storage

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** O07, F13

**Wave:** 17 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and source anchors
SecurityManager and trusted policy provider, selected writable VFS backend.

## Implementation steps (in order)
1. Define bounded versioned records, identity binding, signature or authenticated policy integrity, default deny on malformed input. Do not persist a monotonic tick as a wall-clock expiry.
2. Stage update, validate all entries, atomically publish and retain last known good policy where durability contract permits. Restrict policy write to authorized broker/admin.
3. Implement recovery tests with truncated, tampered and interrupted writes; no automatic grant of unknown permissions.

## Acceptance tests
- [ ] Policy persists across reboot with verified identity; corrupted storage fails closed.
- [ ] Temporary live grants not incorrectly revived; audit settings changes.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- My OS Security Roadmap.md
- Design Driver Interface/03-OTHER-ROADMAP-WORK.md W09
