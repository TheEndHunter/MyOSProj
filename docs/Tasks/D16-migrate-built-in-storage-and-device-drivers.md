# D16 — Migrate built-in storage and device drivers

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** D02, D14, F09

**Wave:** 13 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and boundaries

Adapt existing implementations to common static lifecycle without replacing working storage/VFS algorithms. Split migration into separate commits per driver.

## Source anchors and owned changes

`LibKernel/System/IO/Drivers/{Ahci,AtaPio,PS2Keyboard}.*`, `IO/PciEcam.*`, `IO/BlockDevice.h`, `LibKernel/FileSystem/BuiltInFileSystems.cpp`, `Kernel/Kernel.cpp`.

New paths are proposals. Inspect existing project files and preserve conventions; do not change files owned by another active task except coordinated build/test registration.

## Implementation instructions (in order)

1. Start with fake/simple PS2 or virtual block fixture; build native DSI wrapper delegating to current initialization, stop and query routines. If safe stop unsupported, advertise non-unloadable rather than pretending.
2. Wrap AHCI controller instance: discover/bind assigned PCI device, acquire MMIO/IRQ/DMA leases, expose block interface through D13. Preserve existing DMA prepare/complete ownership and timeout retention; controller stop must prove quiescence before DMA release.
3. Wrap ATA PIO with scoped ports and block interface; preserve fallback behavior. Register FAT/Ext VFS adapters as built-in providers without changing filesystem formats or read-only semantics.
4. Keep boot-critical storage and filesystem built-in so dynamic loader does not depend on itself. Kernel startup calls manager registration/start and retains existing storage discovery/volN mount behavior.
5. Run identical controlled disk fixtures, compare sector data/signature, verify VFS reads, mount and existing AHCI interrupt/DMA tests. Add lifecycle tests per migrated driver; document unsupported suspend/update/unload.

## Acceptance criteria

- [ ] Existing x64 max/qemu64 KTests pass, storage mounts and read behavior unchanged.
- [ ] Driver/device identity and grants visible in registry; no untracked registrations.
- [ ] AHCI timeout/device-owned buffer never reclaimed prematurely; failed stop leaves pinned resource.
- [ ] No new native filesystem write support claimed.

## Stop condition / exclusions

Migration may be delivered per device independently after prerequisites. Do not remove proven legacy path until replacement validated; no forced boot driver unload.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Design Driver Interface/Tasks/T24-migrate-built-in-storage-and-device-drivers.md
