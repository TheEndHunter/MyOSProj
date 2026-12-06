# L03 — ELF32 and ELF64 image validation

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** L01

**Wave:** 3 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and scope

Implement only the behavior specified below. Inspect these source areas first: Existing ELF parsers, LibCommon. Paths marked proposed may not exist. Do not implement dependent work packages, unrelated refactors or architecture backends that are not within this scope. Preserve existing behavior outside the requested change.

## Implementation steps (in order)

1. Validate EI_CLASS/data/machine, ELF/program headers, PT_LOAD file/memory bounds, alignment, entry, overlaps
2. do not require section table
3. preserve BinaryReader validity propagation
4. reject unsupported dynamic or relocation features explicitly


## Acceptance tests and evidence

- [ ] Valid stripped ELF parses, malformed/truncated/overflow images fail.
- [ ] both widths tested.
- [ ] no kernel mapping during parse.

- [ ] Existing applicable regression tests still pass; report exact commands and unavailable configurations.
- [ ] Update relevant roadmap with implemented scope, actual evidence and remaining limitations; use completion report in agent contract.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#L03
- Design Driver Interface/Tasks/T17-elf-executable-plan-and-manifest-discovery.md
