# F14 — First FAT32 write transaction and flush path

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** F13, F03, F11

**Wave:** 8 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and source anchors
BlockDevice, BlockCacheDevice, FAT and VFS.

## Implementation steps (in order)
1. Keep default mount read-only. On disposable fixture, implement explicit flush propagation and overwrite within existing file allocation only. Reject extend, rename, unsupported filesystem and read-only policy.
2. Serialize writes with cache invalidation; check partition arithmetic and partial completion. Return actual written bytes and flush errors.
3. Add deterministic failure injection after writes; verify remount and host filesystem checker. File allocation/extend and directory mutations are separate later tickets.

## Acceptance tests
- [ ] Write/read/flush/remount hash matches; out-of-bounds denied; failure never reports success.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Design Driver Interface/03-OTHER-ROADMAP-WORK.md W06
- ARCHITECTURE_ROADMAP.md §10
