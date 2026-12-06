# B06 — Abstract virtual machine runner backend

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** B02

**Wave:** 3 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and source anchors
Existing QemuManager/QemuRunner and ImageBuilder projects; find exact solution/project names before edits.

## Implementation steps (in order)
1. Extract backend-neutral VM configuration and runner result (architecture, firmware, CPU count, RAM, disk, serial log, timeout, exit classification). Preserve current QEMU arguments and behaviour behind the first adapter.
2. Keep emulator-specific CPU models and machine types in QEMU options, not common configuration. Add capability query and explicit Unsupported status.
3. Add a fake runner for host-side command validation and process timeout handling. Do not implement VirtualBox yet.

## Acceptance tests
- [ ] Existing QEMU max/qemu64 scenarios generate equivalent commands and pass.
- [ ] Fake backend tests unsupported settings, timeout, cancellation and serial capture.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Project conversation: VirtualBox QEMU Support (6 Dec 2026); proposed new work
