# B08 — Produce reusable deterministic VM disk images

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** B04, F01

**Wave:** 4 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and source anchors
ImageBuilder, partition layout, existing QEMU disk fixtures.

## Implementation steps (in order)
1. Generate a deterministic raw image with explicit GPT/partition UUIDs or record generated IDs, EFI boot files, SYS and LIBS content. Document block size, offsets, architecture and file hashes.
2. Make an immutable reference artifact and per-run writable copy. Add backend conversion as a separate host-side step; never change guest boot protocol depending on hypervisor.
3. Validate with host partition parser and compare guest LBA bytes with known fixture; expose exact disk metadata to runner.

## Acceptance tests
- [ ] Repeat builds produce identical bytes or documented nondeterministic fields.
- [ ] QEMU boots fixture; VirtualBox conversion tested with B07 when available.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- ARCHITECTURE_ROADMAP.md §4–5, §21–23
- Project conversation: VirtualBox QEMU Support
