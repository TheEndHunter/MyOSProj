# T17 — ARM64 boot and cooperative runtime validation

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T00  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
ARM64 cooperative context and initial 48-bit/4 KiB TTBR0 VMM compile-oriented; runtime not validated; EFI linker incompatibility noted.

## Source anchors and likely edit scope
Bootloader and Kernel ARM64 project configurations; QemuRunner; System/Architecture/CpuContextARM64.asm; CpuArchitecture.cpp; VirtualMemoryManagerARM64.cpp

## Implementation steps
1. Reproduce ARM64 native MSBuild/MARMASM and EFI link errors with exact flags; correct target-specific toolchain/project settings, not by excluding required objects.
2. Create reproducible QEMU virt/AArch64 firmware and serial launch path; confirm EL, memory regime, ACPI or DT availability and early console.
3. Run existing VMM and cooperative context diagnostics where applicable; add ARM64-specific SP/X19-X30/Q0-Q31/FPCR/FPSR/DAIF preservation test and architectural counter monotonicity.
4. Reject unsupported TTBR/TCR/MAIR or enabled SVE/SME configurations as existing policy requires. Document failure behavior and no silent fallback to runnable user mode.

## Acceptance tests / definition of done
- [ ] ARM64 boot reaches serial checkpoint; context round-trip and VMM tests pass, or explicit environment blocker recorded.
- [ ] Native build and runtime evidence clearly separated; x64 regression unaffected.

## Out of scope / safety boundary
No ARM64 interrupt entry, GIC, asynchronous scheduling or EL0 transition.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
