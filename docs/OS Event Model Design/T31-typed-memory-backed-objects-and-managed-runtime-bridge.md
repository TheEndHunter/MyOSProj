# T31 — Typed memory-backed objects and managed runtime bridge

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T22, T29, T30  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
Project design calls for designated-size memory blocks and limited type awareness, not universal managed object layout. No inspected object/runtime provider implementation.

## Source anchors and likely edit scope
proposed System/Objects/; System/Runtime/; System/Events/; ProcessManager.*; ThreadManager.*

## Implementation steps
1. Separate object storage (memory block at specified size/alignment) from protected kernel descriptor (type ID, size, owner, access, references/interests and mapping state). Do not require object-body generation or embedded kernel header.
2. Define versioned type registry for explicitly supported types: thread/task descriptors and marshaled .NET/Java object representations. Type schemas describe allowed fields/offsets and validation/copy callbacks; kernel does not dereference arbitrary managed pointers or assume CLR/JVM object layout.
3. Implement ObjectCreate/Open/Close/Query, interest registration, owner transfer, map/read/write via T29. Ownership transfer must be atomic, reject incompatible active writers or revoke mappings safely; old owner loses rights when policy says so.
4. Implement RuntimeRegister/Query, service invocation and marshaling of bounded buffers with explicit copy or transfer ownership. R2 owns GC, language object construction and exception translation. Integrate T11/T22 fault tickets and T23 notifications when available.
5. Define task descriptor and basic submit/cancel/wait as runtime service only if scheduler lifecycle supports it; do not conflate managed task with CPU thread.

## Acceptance tests / definition of done
- [ ] Type/version/size mismatch rejected; kernel cannot access object beyond declared layout.
- [ ] Ownership transfer and stale handle/interest cleanup tested; old owner cannot access revoked buffer.
- [ ] Synthetic runtime receives marshaled bytes and exception event, without raw trap frame or GC pointer.

## Out of scope / safety boundary
No actual CLR/JVM port, moving GC integration, universal Object class layout or mandatory shared memory.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
