# T38 — Integration gates and roadmap reconciliation

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T07, T11, T12, T16, T19, T25, T26, T28, T29, T30, T32, T33  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
Phase 4 remains open. Existing KTest suite covers many foundations; latest build and runtime limitations must be preserved.

## Source anchors and likely edit scope
Kernel/Kernel.cpp; docs/KERNEL_EXECUTION_ROADMAP.md; docs/ARCHITECTURE_ROADMAP.md; build/test scripts

## Implementation steps
1. Run clean builds and serial matrix from T00; single CPU max/qemu64 plus x64 SMP 2/4, ARM64 supported configuration, and optional Win32 compile. Separate destructive fault/NMI/panic tests from normal suite.
2. Run integrated real user binary, syscall invalid context/pointers, exception delivery, timer preemption, IRQ/device completion, module load/unload/update/autoload, capability revoke and IPC provider death tests. Include contention and allocation failure injection.
3. Verify external NMI delivery independently of software INT 2: use QMP/HMP and trace actual hardware vector entry; if emulator cannot inject, report unverified rather than passing software test as NMI.
4. Audit new public ABI IDs, manifest schemas and architecture support table; ensure core-owned entry, no unauthorized callback registration, no load-on-fault, and no stale module code or page references.
5. Update both roadmaps with exact commit, toolchain, commands/log filenames and pass/fail/skipped status. Mark Phase 4 complete only if required x64/ARM64 execution and security/SMP gates genuinely met, or explicitly agree on revised gate; Phase 5 remains separate.

## Acceptance tests / definition of done
- [ ] No regressions across required matrix; blocked tests explicit.
- [ ] All accepted tasks have evidence, no silent placeholders, no known critical lifecycle/privilege violations.
- [ ] Roadmap links exact evidence and lists remaining optional tasks (compatibility, legacy x86, RISC-V, subsystem breadth).

## Out of scope / safety boundary
Do not claim entire OS complete; do not close tasks with only compilation when runtime is required.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
