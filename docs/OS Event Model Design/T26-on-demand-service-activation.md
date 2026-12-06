# T26 — On-demand service activation

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T12, T21, T24, T25  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
No eligible on-demand provider discovery/load; critical entry paths must remain resident.

## Source anchors and likely edit scope
System/Modules/; System/Processes/SyscallDispatcher.*; FileSystem/VirtualFileSystem.*; System/IPC/

## Implementation steps
1. Create trusted service-to-provider manifest index; validate reserved namespace and unique provider mapping before accepting. Support residency Core/Boot/Device/OnDemand/Transient.
2. Dispatcher authorizes caller before activation, verifies passive context and no held incompatible locks, pins request and queues activation worker. IRQ/NMI/fault/scheduler paths never call loader; return defined unavailable or use resident fallback.
3. Coalesce concurrent activation of same provider with bounded wait; detect dependency cycles and recursion (loader/VFS/security itself must be resident). Revalidate caller grant after waiting, then dispatch via registry.
4. Add timeout, failure cache/backoff and cancellation; no arbitrary path selected from user ID. Idle unload uses T25 and only when no active consumers or resources.
5. Integrate one simple optional service and query diagnostics.

## Acceptance tests / definition of done
- [ ] First authorized request loads provider once; concurrent requests share activation; denied request does not load.
- [ ] Fault/IRQ context rejects activation; missing provider or cycle returns bounded failure.
- [ ] Provider crash/unload and next activation handled without stale reference.

## Out of scope / safety boundary
No on-demand paging of critical handlers or automatic unsigned driver install.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
