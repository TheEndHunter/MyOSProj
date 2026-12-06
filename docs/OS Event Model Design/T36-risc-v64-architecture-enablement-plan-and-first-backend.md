# T36 — RISC-V64 architecture enablement plan and first backend

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T01, T06, T17  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
RISC-V64 future target; local IRQ state unsupported. No validated runtime.

## Source anchors and likely edit scope
System/Architecture/; System/Interrupts/; project/toolchain/QemuRunner; proposed RISC-V64 files

## Implementation steps
1. Establish toolchain and firmware/SBI/QEMU virt boot contract in separate branch; record executable format and ABI, required compiler/runtime helpers and S-mode delegation assumptions.
2. Implement local interrupt save/restore (SIE only, preserve prior state), halt/wait and monotonic time with validated platform frequency; no success stub. Add actual stvec/scause/stval/sepc/sstatus trap entry and portable classification, save all required GPRs.
3. Select supported interrupt controller (PLIC or AIA based on platform) and SBI timer/IPI facilities; implement one validated backend before adding variants. Preserve firmware-owned traps.
4. Keep page tables, context switch, U-mode ECALL, SMP and dynamic module execution as gated follow-ons until first backend and boot validated; document Sv39/Sv48 and extension policy.
5. Use explicit architecture checks and avoid introducing RISC-V toolchain dependencies into normal MSVC builds.

## Acceptance tests / definition of done
- [ ] Build/boot serial evidence and controlled trap/timer/IRQ state tests, or clearly documented blocker.
- [ ] Other architectures build unchanged; unsupported operations fail explicitly.

## Out of scope / safety boundary
Future architecture work, not required for current x64/ARM64 milestone.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
