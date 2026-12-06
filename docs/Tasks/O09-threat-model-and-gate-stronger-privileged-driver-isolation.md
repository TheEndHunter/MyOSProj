# O09 — Threat model and gate stronger privileged-driver isolation

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** D10, F12, D16

**Wave:** 14 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and source anchors
R0/R1 trust policy, memory aliases, DMA and architecture privilege control.

## Implementation steps (in order)
1. Document that same-CPL native code is trusted and can bypass software conventions. Identify direct privileged instruction, physical alias, DMA and interrupt attacks.
2. Specify a future hardware-backed compartment profile (second-stage translation and trapped register writes, call gates and IOMMU); choose one architecture for proof-of-concept only after owner approval.
3. Expose explicit capability status: no isolation claim without hardware and negative tests. Record separate follow-up tasks for selected virtualization backend.

## Acceptance tests
- [ ] Threat model covers core pages, descriptors, syscall entry, DMA and aliases; no feature advertised as sandboxed without proof.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Design Driver Interface/03-OTHER-ROADMAP-WORK.md W12
- prompt_00.md
- My OS Security Roadmap.md
