# T35 — x86 legacy trap and native compatibility groundwork

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T01, T04, T06  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
x86 has legacy shared stubs, no supported VMM/context scheduling in latest roadmap; Win32 build blocked by environment at latest checkpoint.

## Source anchors and likely edit scope
System/Interrupts/InterruptStubsX86.asm; InterruptArchitecture.*; System/Architecture/; System/MemoryManagement/GDT/X86/; VirtualMemoryManager.*

## Implementation steps
1. Replace shared x86 stubs with unique vector/error-normalized entries and 32-bit trap frame layout assertions; preserve calling convention and segment handling. Keep unsupported features explicit.
2. Integrate source-aware controller abstraction for legacy PIC/APIC as actually present. Add spurious and EOI handling, safe fatal diagnostics and controlled breakpoint test.
3. Document requirements for x86 paging, context switching, user entry and INT/SYSENTER; implement each as separate follow-on only after chosen paging mode validated. Do not install DPL3 gate until full trusted entry/return exists.
4. Build Win32 LibKernel via T00; run actual x86 target if boot path available. Keep native 32-bit module rules but no dynamic support until core execution ready.

## Acceptance tests / definition of done
- [ ] Compile and runtime evidence distinguished; unique vectors and error-code shape tested if boot available.
- [ ] Unsupported VMM/syscall/scheduler return explicit failure; no false success placeholders.

## Out of scope / safety boundary
Do not block x64/ARM64 phase on full legacy support.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
