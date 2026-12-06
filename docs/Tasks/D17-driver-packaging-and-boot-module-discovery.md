# D17 — Driver packaging and boot module discovery

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** D03, B04

**Wave:** 14 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and boundaries

Package individual boot-critical modules and discover later signed modules on SYS. Preserve direct UEFI boot and EFI/SYS/LIBS layout.

## Source anchors and owned changes

`Bootloader/Entry.cpp`, `LibCommon/BootProtocol/BootInformation.h`, `ImageBuilder/`, `QemuManager/`, `Kernel/Kernel.cpp`, `Drivers/DriverLoader.*`.

New paths are proposals. Inspect existing project files and preserve conventions; do not change files owned by another active task except coordinated build/test registration.

## Implementation instructions (in order)

1. Inspect boot protocol generic module descriptors (font already used); extend configured opaque preloads only if necessary, with bounded name/type/size, required/optional flags and reserved ownership. No driver execution in bootloader, no archive/initrd.
2. Add host packaging tool or ImageBuilder integration to emit manifest and signed package using D11 format; validate PE/ELF architecture/category before packaging. Toolchain custom PE subsystem/ELF OSABI support must be verified, not assumed; use metadata convention only after approved tooling.
3. Core enumerates preloaded modules, validates immutable package, resolves built-in dependencies, loads through D03. Keep bootstrap disk/VFS built-ins; discover remaining modules via VFS under SYS with policy allowlist; no LIBS dependency for core boot.
4. Handle missing optional module, invalid signature, required dependency failure and SYS unavailable with diagnostics/recovery; preserve module buffers until loader done and release only owned pages.
5. Create reproducible QEMU image with signed sample module, tampered sample and optional absent module. Document exact build and packaging commands.

## Acceptance criteria

- [ ] EFI bootloader never executes modules and does not require LIBS; boot protocol remains compatible.
- [ ] Verified preloaded sample starts and later SYS module loads; tampered module never executes.
- [ ] Missing optional module tolerated, required failure explicit recovery path.
- [ ] No circular loader/storage dependency; existing font and mounts retained.

## Stop condition / exclusions

Do not change volume architecture or add second-stage loader. Signing keys private; only test public roots/fixtures in repository.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Design Driver Interface/Tasks/T33-driver-packaging-and-boot-module-discovery.md
