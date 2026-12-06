# T37-GFX — Graphics and display provider contract and first test provider

Baseline `91232f6cdc160c54bfc637d217c10fdc7fe4d409`. Prerequisites: T37, T22, T29. Scope: category 0x11 only.

## Operations
GraphicsCreateContext/DestroyContext/Submit/AllocateBuffer/MapBuffer/ShareBuffer; DisplayEnumerate/Query/SetMode/Present; WindowCreate/Destroy/Configure/Subscribe

## Implementation steps
1. Use T37 registry and versioned IPC wire conventions. Assign explicit operation IDs in the allocated namespace with T01 integration owner; no collisions or direct table modification.
2. Use bounded command and buffer descriptors; verify dimensions, stride, pixel format and checked size; display mode restricted to owner, completion fences and buffer lifetime. Test software/mock framebuffer; no GPU acceleration claim.
3. Define typed handles/rights, bounded input/output size, deadline and cancellation behavior. Resolve trusted caller identity, enforce capability and quotas at side effects; copy data via established IPC/user copy.
4. Build a deterministic test provider with no dependency on unimplemented hardware. Keep it opt-in, register real production availability only after real backend validated. Return NotSupported for unimplemented operations.
5. Add tests and update provider documentation with exact supported subset, statuses and resource lifecycle.

## Acceptance
- [ ] Valid minimal operation succeeds through authorized IPC and typed handle.
- [ ] Invalid version/size/handle, wrong owner and quota excess denied; timeout and provider death release refs.
- [ ] Family-specific behavior above tested; no production feature claim based on mock.
- [ ] Existing KTests pass; exact build/runtime evidence recorded.

## Out of scope
Complete hardware driver, full subsystem stack or compatibility API. Create separate implementation tickets if prerequisites not yet present.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
