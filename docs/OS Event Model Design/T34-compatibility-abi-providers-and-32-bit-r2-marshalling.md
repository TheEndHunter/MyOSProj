# T34 — Compatibility ABI providers and 32-bit R2 marshalling

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T12, T21, T22, T28, T29  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
SyscallAbi NativeMyOS/Linux/Windows defined; handlers disabled at baseline; process ABI selected by trusted policy.

## Source anchors and likely edit scope
System/Processes/SyscallDispatcher.*, ProcessManager.*; LibCommon/KernelABI/; proposed System/Compatibility/

## Implementation steps
1. Keep ABI selection immutable per process and derive from trusted current thread. Linux/Windows syscall numbers and argument conventions remain separate from native namespace. Implement one small explicitly documented compatibility subset per provider, with unsupported calls returning appropriate ABI status.
2. Do not assume Windows x64 stack arguments are available in native register snapshot; validate stack addresses and use T05 copies, implement documented per-service signatures. Linux provider uses correct architecture register mapping.
3. Define compatibility execution support separately from 32-bit wire IPC; x64 compatibility user mode requires core-owned descriptors, entry/return and pointer-width validation, not just a 32-bit module manifest. ARM64 AArch32/RISC-V32 only if hardware or emulation validated.
4. Allow 32-bit R2 providers to register IPC logical services using fixed-width structures, not native callbacks. Reject unsupported image architecture/ABI pairs.
5. Add per-ABI test binaries, unknown syscall and cross-ABI isolation tests; keep entry disabled for unvalidated modes.

## Acceptance tests / definition of done
- [ ] Native process cannot switch ABI by input; Linux/Windows numbers do not collide with native.
- [ ] 32-bit wire values are bounds checked; no pointer truncation; unsupported executable modes rejected.
- [ ] Any claimed compatibility mode has real user-mode execution and syscall test evidence.

## Out of scope / safety boundary
No promise of complete Windows/Linux compatibility, no native 32-bit R0/R1 on 64-bit kernel.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
