# T12 — Native x64 syscall entry and trusted ABI dispatch

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T02, T05, T09, T10  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
SyscallDispatcher initializes x64 scaffold only; InstallAbiHandler returns EntryDisabled. SyscallContext currently lists native RDI,RSI,RDX,R10,R8,R9 and Windows RCX,RDX,R8,R9, but is not a captured frame.

## Source anchors and likely edit scope
LibKernel/System/Processes/SyscallDispatcher.h/.cpp; ProcessManager.*; ThreadManager.*; proposed SyscallEntryX64.asm; GDT core APIs

## Implementation steps
1. Specify native ABI v1: RAX number/result status, six existing native argument registers, documented result convention (use validated output buffer or separate result register); RCX/R11 clobbered by SYSCALL. Keep Microsoft x64 C++ call ABI distinct from user syscall ABI.
2. Implement core-owned EFER.SCE/STAR/LSTAR/FMASK setup after GDT/TSS and per-thread kernel stack are ready. Reserve 0x80; do not enable legacy INT gate in this task.
3. Entry starts on user RSP: use trusted per-CPU entry storage, switch to known kernel stack before any push/call, preserve user RSP and all required registers, clear unsafe flags and protect GS transition against nested NMI/entry races. If safe NMI handling cannot be proven, keep disabled.
4. Build complete trusted context from current scheduled user thread/process and kernel-owned ABI/environment; verify privilege, origin, canonical return context and process lifetime. No caller-supplied identity.
5. Initially return through validated IRETQ, not SYSRET. Only permit blocking after frame is owned, IRQ/preemption accounting allows it and current-thread lifetime pinned. Update outdated header comment deliberately.
6. Add ABI registry with core-approved handlers and immutable entries; enable only NativeMyOS initially, Linux/Windows explicitly unsupported. Publish readiness flag only after all checks succeed; failure retains EntryDisabled.
7. Add simple SystemQueryVersion and SchedulerYield test operations or reserved internal equivalents; dispatch unknown number to explicit NotSupported.

## Acceptance tests / definition of done
- [ ] Before readiness InstallAbiHandler remains EntryDisabled; after readiness only approved registration works.
- [ ] Real CPL3 syscall validates register arguments and returns status; invalid number/pointer/caller denied.
- [ ] Bad return context does not cause ring0 #GP; test interrupted syscall and nested entry safety; no 0x80 ordinary registration.
- [ ] All existing syscall-safety diagnostics updated to distinguish disabled and enabled opt-in paths.

## Out of scope / safety boundary
Do not enable entry merely to make tests pass; no Windows stack decoding or compatibility ABI.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
