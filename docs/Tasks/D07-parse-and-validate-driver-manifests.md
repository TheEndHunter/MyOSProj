# D07 — Parse and validate driver manifests

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** D01

**Wave:** 5 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and boundaries

Parse immutable manifest bytes without executing image code. Return validated views or bounded copies with explicit errors.

## Source anchors and owned changes

`LibCommon/BinaryReader.h`, `CheckedArithmetic.h`, common executable headers; own `LibCommon/DriverABI/ManifestReader.*` and parser tests.

New paths are proposals. Inspect existing project files and preserve conventions; do not change files owned by another active task except coordinated build/test registration.

## Implementation instructions (in order)

1. Read fixed prefix using BinaryReader exact reads; validate magic, major/minor, header and total lengths and configured caps before allocating.
2. Check count×stride and offset+length with checked arithmetic; reject out-of-range, overlapping, misaligned tables, nonzero reserved fields, invalid strings and duplicate IDs. Require nonzero identity and valid ring/ISA/width combinations.
3. Validate required versus optional flags and capability/dependency version ranges; reject unsupported required fields. Never grant trust or privileges here.
4. Expose a parser taking a BinaryReader plus manifest offset/length; retain backing ownership or copy normalized data. No writable pointer into untrusted input.
5. Build byte fixtures for every negative branch, including truncated reads and integer wraparound; fuzz bounded random bytes with deterministic seed.

## Acceptance criteria

- [ ] Valid manifest yields identical normalized records across 32/64 builds.
- [ ] Reject huge lengths, duplicate capabilities, malformed UTF-8, overlapping records and offset overflow.
- [ ] Unknown optional fields safely skipped under defined ABI policy; required fields rejected.
- [ ] No code execution or unbounded allocation.

## Stop condition / exclusions

Manifest location in PE/ELF is L02/L03 responsibility; cryptographic verification is D11.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Design Driver Interface/Tasks/T03-parse-and-validate-driver-manifests.md
- OS Event Model Design/T20-core-module-manifest-trust-and-registration-policy.md
