# D10 — Reserve kernel core resources

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** D08, I07

**Wave:** 6 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and boundaries

Make GDT, page tables, syscall tables and additional critical state core-private; add safe high-level interfaces rather than driver-writable structures.

## Source anchors and owned changes

`MemoryManagement/GDT/`, `InterruptArchitecture.*`, `VirtualMemoryManager.*`, `PageAllocator.*`, `CpuArchitecture.*`, `SyscallDispatcher.*` under `LibKernel/System/`; own proposed `Drivers/CoreResourcePolicy.*`.

New paths are proposals. Inspect existing project files and preserve conventions; do not change files owned by another active task except coordinated build/test registration.

## Implementation instructions (in order)

1. Inventory writable exports, raw physical mapping, MMIO/DMA, descriptor, vector and CPU control paths. Record protected physical intervals and owner types (including dynamically allocated page tables, TSS and kernel stack metadata).
2. Keep boot-time and architectural functions internal. Register reserved ranges atomically at allocation, remove only after teardown; reject overlapping mappings, DMA and aliases through public APIs with checked range arithmetic.
3. Add allowlisted descriptor, mapping/protection, CPU-query and interrupt-registration requests as needed; return opaque handles, never table pointer or arbitrary CR/MSR/TTBR/satp writes. Validate privilege-affecting descriptor attributes; no general call that writes arbitrary bytes.
4. Ensure all public memory/resource APIs invoke D09 authorization. Existing internal VMM/page allocator still available only to trusted core paths; preserve existing rollback behavior.
5. Document import allowlist and shared supervisor limitation; report no hard sandbox. Keep page metadata private on all supported architecture backends.

## Acceptance criteria

- [ ] Requests overlapping reserved ranges (including partial overlap/alias/overflow) denied at all driver rings.
- [ ] Authorized normal mapped resource still works; existing VMM W^X and page ownership tests pass.
- [ ] No public writable table or unrestricted CPU control export.
- [ ] Unimplemented architecture operations return NotSupported.

## Stop condition / exclusions

Do not promise containment of hostile CPL0 code. Actual DMA translation and advanced isolation are later tasks.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Design Driver Interface/Tasks/T06-reserve-kernel-core-resources.md
