# T09 — x64 user-mode context and privilege transitions

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T03, T04, T05  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
User segment descriptors exist, but user transitions are disabled. Process-associated threads execute privileged callbacks only.

## Source anchors and likely edit scope
LibKernel/System/Architecture/CpuArchitecture.*; System/MemoryManagement/GDT/; System/Interrupts/InterruptStubsX64.asm; System/Processes/ThreadManager.*

## Implementation steps
1. Define owned UserContextX64 distinct from cooperative and async kernel contexts, with complete register/flags/stack state and extended state; assert offsets.
2. Implement core-only initial IRETQ transition with validated user CS/SS, canonical mapped executable RIP and writable stack, safe RFLAGS (clear IOPL, NT, VM, privileged bits; define IF policy), and correct RSP0 update. Use existing GDT/TSS APIs; no module writes.
3. On user-origin trap switch to kernel-safe stack, preserve registers and trusted current thread identity; do not trust user GS/base or user-provided context. Validate every return path. Prefer IRETQ initially.
4. Add minimal kernel-controlled user test image bytes mapped RX and separate RW NX stack; no filesystem loader yet. Use a dedicated opt-in controlled exit/fault path that cannot expose general syscalls.
5. Keep default feature disabled until tests pass; no ordinary application entry until T10/T11.

## Acceptance tests / definition of done
- [ ] User code runs at CPL3 and cannot access supervisor page or privileged instruction.
- [ ] Invalid RIP/RSP/flags/segments rejected before return; controlled user fault returns to scheduler without kernel corruption.
- [ ] Kernel GPR/extended-state and existing async preemption regressions pass.

## Out of scope / safety boundary
No SYSCALL MSRs or public DPL3 software interrupt gate; no Linux/Windows ABI.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
