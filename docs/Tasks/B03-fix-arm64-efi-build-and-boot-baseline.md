# B03 — Fix ARM64 EFI build and boot baseline

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** B01

**Wave:** 2 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: Bootloader project, LibBoot, OVMF_BIN integration, ImageBuilder. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Reproduce LNK1246/LNK1295 EFI_APPLICATION/dynamic-base conflict
2. isolate ARM64-only linker options and test a supported PE/COFF EFI toolchain if MSVC cannot emit the image
3. inspect machine, subsystem, relocations and entry before boot
4. record actual ARM64 firmware/virt machine and serial capture


## Acceptance tests and evidence

- [ ] ARM64 EFI image boots to a kernel diagnostic or task remains blocked with exact command/errors.
- [ ] x64 EFI unchanged.
- [ ] no mislabeled native executable or disabled relocation workaround.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#B03
