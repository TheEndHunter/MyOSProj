# T01 — Portable event identifiers and ABI contracts

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T00  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
InterruptStatus and vector-indexed registry already exist. SyscallContext and SyscallAbi already exist. There is no common portable event contract in the inspected public headers.

## Source anchors and likely edit scope
LibKernel/System/Interrupts/; LibKernel/System/Processes/; proposed LibCommon/KernelABI/EventTypes.h and SyscallIds.h; project files

## Implementation steps
1. Add fixed-width public enums for exception class, IRQ source class, IPI operation, deferred work and lifecycle event; use the catalogue in 02-CATALOGUE.md as input. Never make hardware vectors portable event IDs.
2. Define versioned, sized event header and bounded architecture-specific detail record; include architecture, source ID, originating CPU, origin privilege, access kind, validity flags and optional fault address. Distinguish raw cause from portable classification.
3. Define separate ExceptionDisposition, IrqDisposition and ServiceStatus types with explicit valid outcomes. No shared generic completion that allows IRQ code to resume user threads.
4. Reserve 32-bit syscall namespace using category/service/operation layout and reserve zero/unknown values; keep Linux and Windows numbers in separate ABI tables. Publish only IDs implemented or marked reserved.
5. Use explicit integer sizes, no native pointers, C++ bool, compiler packing assumptions or kernel object layouts in cross-boundary records. Add layout assertions and document little-endian version 1.
6. Keep existing status enums and interfaces working; adapters belong in later tasks.

## Acceptance tests / definition of done
- [ ] Compile layout tests on x64/Win32/ARM64 where tools exist.
- [ ] Unknown version, invalid enum, invalid size and reserved syscall ID are rejected by validators.
- [ ] Existing interrupt and syscall safety diagnostics remain unchanged and passing.

## Out of scope / safety boundary
Do not enable syscalls, register modules or rewrite native trap frames.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
