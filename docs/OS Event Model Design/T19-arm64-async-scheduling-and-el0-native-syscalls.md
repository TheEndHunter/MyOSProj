# T19 — ARM64 async scheduling and EL0 native syscalls

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T05, T10, T11, T12, T18  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
ARM64 cooperative contexts exist; no async scheduler, user entry or ABI dispatch.

## Source anchors and likely edit scope
System/Architecture/; System/Interrupts/; System/Processes/ThreadManager.*, SyscallDispatcher.*; VirtualMemoryManagerARM64.cpp

## Implementation steps
1. Implement separate full interrupt scheduling frame with GPR/FP/SIMD, ELR/SPSR and stack ownership; schedule only after safe top-level IRQ completion.
2. Implement race-free idle/wakeup on the supported platform; validate timed waits with ARM counter. Keep SMP disabled until architecture-specific T13-T16 equivalents exist.
3. Implement core EL0 entry/ERET with validated PC/SP, EL0t SPSR, safe masks, private user mapping and kernel SP_EL1. Capture trusted current thread on SVC; define native ABI X8 number, X0-X5 args, X0 status (other result convention as contract).
4. Reuse generic user-copy, process lifecycle, exception and native service tables. Reject unknown SVC/ABI, invalid return and kernel caller; keep feature gated until tests.
5. Validate separate user/kernel context paths and architecture memory/instruction coherency.

## Acceptance tests / definition of done
- [ ] ARM64 non-yielding threads make progress; register and FP state survive timer preemption.
- [ ] EL0 test program invokes native service, bad address denied, invalid instruction terminates only process.
- [ ] ARM64 clock/timed wait and IRQ regression evidence.

## Out of scope / safety boundary
No AArch32 compatibility, GIC SMP, or Linux/Windows ABI.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
