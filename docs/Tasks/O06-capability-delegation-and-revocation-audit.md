# O06 — Capability delegation and revocation audit

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** D09, O05

**Wave:** 10 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and source anchors
SecurityManager.*, ProcessManager.*, ObjectManager from O02.

## Implementation steps (in order)
1. List all current authorization paths; preserve requested permissions separate from granted rights. Define explicit delegation operation that attenuates scope, lifetime and rights; kernel derives original principal, not caller input.
2. Revalidate grants at acquisition and service invocation, deny unknown privileges, reject escalation and expired grants. Cancel or drain active work according to resource policy; never free a resource on revocation alone.
3. Add bounded audit records of principal, operation, resource, decision and reason; avoid logging sensitive data.

## Acceptance tests
- [ ] Forged identity, wider scope, expired grants, revoked grants and confused-deputy requests rejected.
- [ ] Active operation drains safely; audit access authorized.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- My OS Security Roadmap.md
- prompt_04.md
- Design Driver Interface/03-OTHER-ROADMAP-WORK.md W08
