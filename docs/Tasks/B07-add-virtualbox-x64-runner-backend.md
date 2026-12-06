# B07 — Add VirtualBox x64 runner backend

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** B06

**Wave:** 4 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and source anchors
Runner abstraction from B06; ImageBuilder output; VBoxManage CLI.

## Implementation steps (in order)
1. Detect installed VBoxManage and version; select only capabilities confirmed available, initially x64 EFI, configured RAM/vCPUs and SATA disk. Do not assume ARM64 or QEMU-specific CPU models.
2. Use a uniquely named disposable VM and owned disk copy. Convert raw image to a supported VirtualBox disk format if needed; verify partition contents/hash of the source. Configure EFI and serial capture to a unique file or supported pipe.
3. Start headless, consume serial markers, classify timeout/failure, and stop only the VM created by this run. Cleanup must never delete a user-owned VM/disk.
4. Expose a debug mode that preserves the created VM and log on request; record exact command line and version.

## Acceptance tests
- [ ] Missing VirtualBox reports blocked; dry-run validates arguments.
- [ ] Real x64 EFI boot with deterministic fixture and serial KTest evidence, if installed.
- [ ] QEMU remains unchanged; failure paths clean up only owned assets.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Project conversation: VirtualBox QEMU Support (6 Dec 2026); proposed new work
