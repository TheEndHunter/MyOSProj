# L08 — MyOS ABI metadata and toolchain probes

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** L01

**Wave:** 3 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: LibCommon executable format definitions, project/toolchain docs. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Document proposed PE subsystem categories 0x4D01/02/03 and ELF EI_OSABI 0xE1/E2/E3
2. test whether MSVC/linker and LLVM accept or require post-link metadata/manifest
3. keep runtime, architecture and requested privilege independent
4. loader policy, not header, grants trust
5. sign final bytes after metadata modifications


## Acceptance tests and evidence

- [ ] Reproducible fixture generation or documented toolchain blocker.
- [ ] parsing recognizes declared values without granting privilege.
- [ ] ordinary EFI boot unaffected.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Consolidated requirements / baseline-specific correction
Preserve planned PE subsystems 0x4D01/0x4D02/0x4D03 and ELF EI_OSABI 0xE1/0xE2/0xE3 as proposed image categories; test MSVC/LLVM tooling and ImageTool output; image identity does not grant privilege. Do not claim stock toolchain supports arbitrary values without test.
These corrections take precedence over older overlapping steps above; do not expand scope into named sibling tasks.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#L08
