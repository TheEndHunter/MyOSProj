# U09 — Native memory, handles and shared-memory services

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** U05, O05, H03, U06

**Wave:** 14 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Current implementation / gap
UserPage move ownership and mapping checks exist; no general user-visible memory or handle table.

## Source anchors and likely edit scope
System/Memory/VirtualMemoryManager.*; System/Processes/ProcessManager.*, SecurityManager.*; proposed System/Objects/HandleTable.*

## Implementation steps
1. Implement per-process opaque handle table with nonreused ID or generation for stale-handle detection (not an object-body generation field); track type, access and reference. Close/duplicate/transfer authorized explicitly.
2. Implement MemoryAllocate/Free/Query and Map/Unmap/Protect as supported, validate ranges/alignment/overflow and W^X, roll back partial allocations, integrate capability policy and quotas. Return virtual ranges, never physical addresses.
3. Add shared memory backing object with explicit ownership/references and mappings per process; permissions restricted on duplication and mapping. Seal or transfer only when writers/maps satisfy defined rules; do not double-free UserPage-owned frames; extend VMM ownership explicitly for shared backing.
4. Add safe copy-based buffer transfer alternative; integrate P04 for SMP before reuse. Keep reserve/commit/file mapping/advanced operations reserved until implemented.
5. Publish native syscall descriptors with versioned ABI and status mapping.

## Acceptance tests / definition of done
- [ ] Stale and wrong-type handles rejected; rights cannot expand during duplicate/transfer.
- [ ] Two processes share intended range only; unmap one retains other, last release frees exactly once; failure injection rolls back.
- [ ] W+X, kernel-range and unauthorized mapping denied; SMP shootdown tests when enabled.

## Out of scope / safety boundary
No direct kernel object layout, physical memory or device mappings in ordinary user API.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- OS Event Model Design/T29-native-memory-handles-and-shared-memory-services.md
