# S09 — Independent wall clock service

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** S02

**Wave:** 5 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and source anchors
KernelClock.*, firmware/RTC platform facilities.

## Implementation steps (in order)
1. Add a separate wall-clock interface returning timestamp, validity/source and explicit unavailable status. Validate firmware/RTC fields and conversion overflow.
2. Never use adjustable wall time for capability expiry, scheduler deadlines or timeout. Do not claim synchronized SMP time.
3. Add injected clock tests for forward/backward adjustment and unavailable source.

## Acceptance tests
- [ ] Monotonic deadlines unaffected by wall-clock changes; malformed RTC rejected.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Design Driver Interface/03-OTHER-ROADMAP-WORK.md W13
