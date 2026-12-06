# T18 — ARM64 vector entry, GIC and timer

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T01, T02, T06, T17  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
ARM64 interrupt controller and exception entry absent; ARM64 timer currently unsupported.

## Source anchors and likely edit scope
LibKernel/System/Interrupts/; System/Architecture/; proposed InterruptStubsARM64.asm, TrapFrameARM64.h, GicController.*

## Implementation steps
1. Install core-owned 2 KiB-aligned VBAR_EL1 table with all 16 slots, separate current/lower EL and SP selection; save X0-X30, ELR/SPSR, ESR/FAR when valid, SP and enabled FP state. Assert assembly offsets and AAPCS64 stack alignment.
2. Classify synchronous exceptions (instruction/data abort, alignment, debug, SVC), IRQ, FIQ and SError; keep emergency paths resident. No claim of recovery for unknown EL1 faults.
3. Discover supported GIC version from validated platform description; implement one tested backend (GICv3 on QEMU virt if available), distributor/redistributor and CPU interface initialization, INTID acknowledge/EOI/deactivate rules and spurious IDs.
4. Implement architectural timer as clock-event source; use validated counter for elapsed time. Keep IRQ top halves bounded; preserve DAIF on locks; no FIQ safety claims.
5. Add architecture-specific tests and integrate existing IRQ resource abstraction. Leave GICv2/ITS or unsupported modes explicit until tested.

## Acceptance tests / definition of done
- [ ] ARM64 controlled synchronous exception diagnostic, real timer IRQ, source-aware completion and spurious handling.
- [ ] Register/FP preservation and no EOI on synchronous traps; unsupported configuration fails closed.

## Out of scope / safety boundary
No SMP/EL0 entry or SVE/SME preservation.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
