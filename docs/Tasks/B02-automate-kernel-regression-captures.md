# B02 — Automate kernel regression captures

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** B01

**Wave:** 2 | **Status:** VERIFIED (2026-12-06)

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: Kernel/Kernel.cpp KTest, existing QEMU runner, proposed tests/run scripts. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Create repeatable headless q35/OVMF runs with max and qemu64, independent disk copies and timeouts
2. parse KTest PASS/FAIL/SKIP and overall completion marker, reject silent hangs
3. preserve serial logs and command lines outside tracked build artifacts
4. support expected-fatal diagnostic cases separately


## Acceptance tests and evidence

- [x] A synthetic FAIL, missing overall marker and timeout fail the harness.
- [x] Both baseline runs captured.
- [x] Unsupported AVX/TSC skips distinguished from passes.

- [x] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [x] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#B02
- OS Event Model Design/T00-restore-reproducible-build-and-runtime-evidence.md
