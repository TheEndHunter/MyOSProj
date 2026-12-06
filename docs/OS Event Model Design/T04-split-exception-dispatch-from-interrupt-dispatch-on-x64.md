# T04 — Split exception dispatch from interrupt dispatch on x64

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T01, T02  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
KernelInterruptDispatch calls PanicException for x64 vectors below 32 before normal registry dispatch. TrapFrameX64 is 176 bytes with offset assertions; vector 2 uses panic path. Reserved vector 0x80 is protected.

## Source anchors and likely edit scope
LibKernel/System/Interrupts/InterruptDispatcher.cpp; TrapFrameX64.h; InterruptStubsX64.asm; KernelPanic.*; proposed ExceptionDispatcher.*

## Implementation steps
1. Add x64 classifier mapping vectors, error bits and origin (CS privilege) to portable exception class. Capture CR2 immediately for #PF before nested faults can overwrite it; record validity of stack fields per actual entry shape.
2. Route CPU exceptions to ExceptionDispatcher before IRQ lookup. Distinguish NMI as emergency interrupt, not normal exception. Preserve #DF/#MC/NMI and unknown kernel faults as allocation-free fatal paths.
3. Implement explicitly allowlisted test recovery for a controlled breakpoint with known instruction semantics; never simply increment RIP for arbitrary faults. Provide user-fault delivery seam that fails closed until T11.
4. Reject registration of CPU exceptions, spurious, scheduler and syscall vectors in general IRQ registry except core-owned internal paths. Migrate any existing debug-vector tests to explicit test-only hooks.
5. Keep trap frame and async scheduling frame distinct; if assembly offsets change update assertions and all call sites together. Preserve x64 shadow space, alignment, DF and bounded extended state.

## Acceptance tests / definition of done
- [ ] Synthetic classifier tests cover #PF access bits, #GP, #UD, #BP and unknown; distinguish user/kernel origin.
- [ ] Opt-in breakpoint returns correctly; fatal paths emit serial diagnostic without locking.
- [ ] No EOI for exceptions/NMI/spurious/0x80; ordinary IRQ and timer tests still pass.

## Out of scope / safety boundary
No pageable handlers, demand paging, external module dispatch or arbitrary resume.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
