# T32 — Native security, device and module administration services

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T20, T21, T25, T27, T29  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
Existing authorization covers process creation and user-page mapping; broad resource/service checks outstanding.

## Source anchors and likely edit scope
SecurityManager.*; ModuleRegistry.*; InterruptResources.*; DeviceResources.*; SyscallDispatcher.*

## Implementation steps
1. Expose CapabilityRequest/Query and privileged Grant/Revoke only through separately authorized policy identity; validate resource/mask and expiry from KernelClock. Add delegation only as subset of current grant and expiry; audit denied attempts.
2. Add module query/load/unload/configure/suspend/resume/update and driver/device query/control through T25 and T27; user input selects trusted registry identity, not arbitrary executable pointer/path. Restrict query metadata by caller rights.
3. Expose InterruptSubscribe/Wait/Complete only for assigned IRQ endpoint; raw register/configure remain native core APIs or privileged mediated operations. Add device MMIO/DMA operations only for scoped owner and isolated hardware policy.
4. Apply caller checks at each side effect and resource release; handle revocation while operation pending. Avoid holding security spinlock across blocking driver work; use a scoped authorization lease with defined revocation behavior or final locked recheck.
5. Implement structured audit records bounded and sanitized.

## Acceptance tests / definition of done
- [ ] Ordinary R2/app cannot self-grant or load privileged code; wrong device and revoked capability denied.
- [ ] Authorized scoped provider can complete only its IRQ and device operations; malformed request rejected.
- [ ] Expired grant during async wait prevents new side effects; no security lock held across IPC.

## Out of scope / safety boundary
Do not expose raw page table, GDT, vector, syscall table or arbitrary port/MMIO access.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
