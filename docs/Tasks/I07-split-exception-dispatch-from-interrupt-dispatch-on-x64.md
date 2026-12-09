# I07 — Split exception dispatch from interrupt dispatch on x64

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** I01, I06, I05

**Wave:** 5 | **Status:** Verification required / not assigned

**Architecture scope:** `shared`; retain the existing x64 task identity and implement equivalent exception/interrupt dispatch separation on ARM64 after I05. Use portable source identity with native trap frames; do not duplicate I05 entry code.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Current implementation / gap
KernelInterruptDispatch calls PanicException for x64 vectors below 32 before normal registry dispatch. TrapFrameX64 is 176 bytes with offset assertions; vector 2 uses panic path. Reserved vector 0x80 is protected.

## Source anchors and likely edit scope
LibKernel/System/Interrupts/InterruptDispatcher.cpp; TrapFrameX64.h; InterruptStubsX64.asm; KernelPanic.*; proposed ExceptionDispatcher.*

## Implementation steps
1. Add x64 classifier mapping vectors, error bits and origin (CS privilege) to portable exception class. Capture CR2 immediately for #PF before nested faults can overwrite it; record validity of stack fields per actual entry shape.
2. Route CPU exceptions to ExceptionDispatcher before IRQ lookup. Distinguish NMI as emergency interrupt, not normal exception. Preserve #DF/#MC/NMI and unknown kernel faults as allocation-free fatal paths.
3. Implement explicitly allowlisted test recovery for a controlled breakpoint with known instruction semantics; never simply increment RIP for arbitrary faults. Provide user-fault delivery seam that fails closed until U02.
4. Reject registration of CPU exceptions, spurious, scheduler and syscall vectors in general IRQ registry except core-owned internal paths. Migrate any existing debug-vector tests to explicit test-only hooks.
5. Keep trap frame and async scheduling frame distinct; if assembly offsets change update assertions and all call sites together. Preserve x64 shadow space, alignment, DF and bounded extended state.

## Acceptance tests / definition of done
- [ ] Synthetic classifier tests cover #PF access bits, #GP, #UD, #BP and unknown; distinguish user/kernel origin.
- [ ] Opt-in breakpoint returns correctly; fatal paths emit serial diagnostic without locking.
- [ ] No EOI for exceptions/NMI/spurious/0x80; ordinary IRQ and timer tests still pass.
- [ ] Equivalent exception-versus-IRQ classification and dispatch tests pass on x64 and ARM64 using each architecture's native entry frame.

## Out of scope / safety boundary
No pageable handlers, demand paging, external module dispatch or arbitrary resume.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- OS Event Model Design/T04-split-exception-dispatch-from-interrupt-dispatch-on-x64.md
