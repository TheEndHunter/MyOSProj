# T11 — Recoverable user exceptions and debugger/runtime delivery

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T04, T05, T10  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
Baseline x64 panic handles all exceptions; no process exception path.

## Source anchors and likely edit scope
LibKernel/System/Interrupts/ExceptionDispatcher.*; System/Processes/ThreadManager.*; ProcessManager.*

## Implementation steps
1. Define user exception record with portable code, raw cause, fault access/address, PC and sanitized register subset. Kernel retains original frame; no user or R2 mutable frame pointer.
2. Classify #PF, #UD, #GP, #DE, #BP and SIMD faults; first invoke resident memory resolver if eligible, then authorized process handler/debugger endpoint seam, otherwise terminate offending thread/process according to policy.
3. Create bounded one-shot fault ticket; suspend faulting thread without blocking an IRQ/emergency path, enforce timeout and handler-death fallback. Initially local kernel test handler; IPC binding in T22.
4. Validate proposed resume/retry/terminate actions, including mapped PC/SP, safe flags and original process ownership; prevent recursive delivery to already-faulting handler and repeated same-fault loops.
5. Retain fatal treatment for critical kernel faults; no arbitrary instruction emulation. Log limited diagnostics without leaking kernel addresses to user.

## Acceptance tests / definition of done
- [ ] User invalid opcode/divide/access fault kills only test process; kernel continues.
- [ ] Valid breakpoint disposition resumes; invalid/duplicate/expired completion rejected.
- [ ] Unresolved fault cannot loop forever; nested kernel fault remains fatal.

## Out of scope / safety boundary
No .NET/Java-specific exception semantics; no demand paging unless separately implemented.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
