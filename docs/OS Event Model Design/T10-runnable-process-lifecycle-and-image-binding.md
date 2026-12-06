# T10 — Runnable process lifecycle and image binding

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T05, T09  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
Processes own address spaces and environment/ABI selections; thread references prevent destruction. Image parsing exists but runnable image binding is absent.

## Source anchors and likely edit scope
LibKernel/System/Processes/ProcessManager.*; ThreadManager.*; FileTypes/PE/; FileTypes/ELF/; FileSystem/VirtualFileSystem.*

## Implementation steps
1. Add process states Creating/Ready/Running/Exiting/Exited and user thread records with owned contexts; retain existing kernel-thread APIs.
2. Implement minimal native x64 image loader adapter using existing PE/ELF readers where safe: validate machine, bitness, bounds, entry, segment/section alignment and relocation support. Initially support one static format, reject dynamic imports/TLS/unsupported relocations explicitly.
3. Allocate zeroed pages, copy bounded file ranges, apply final W^X permissions, build user stack with explicit initial ABI, and commit only after all validation. On failure unwind pages, threads, references and file handles.
4. Choose ABI/environment from trusted launch policy, not claimed image tags. Respect custom PE/ELF tags as classification metadata only; do not grant privilege from headers.
5. Extend scheduler to distinguish user vs kernel contexts and save/restore root and extended state. Process exit cancels threads, waits for references, then destroys address space; no freeing active root.
6. Keep boot test launch gated; verify one minimal user program and controlled termination.

## Acceptance tests / definition of done
- [ ] Malformed/wrong architecture/overlapping/W+X image rejected; forced allocation failure rolls back.
- [ ] Two processes run with separate address spaces; neither can read other's private page.
- [ ] Exit and failure leave no live references; existing kernel thread tests pass.

## Out of scope / safety boundary
No general dynamic linker, managed runtime or SMP yet.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
