# I06 — Execution-context tracking and dispatch rules

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** I01

**Wave:** 4 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Current implementation / gap
Preemption::CurrentCpuState returns BootstrapCpuState; interrupt scope currently wraps hardware callbacks. Existing scheduling uses DisableDepth, InterruptNesting and pending flag.

## Source anchors and likely edit scope
LibKernel/System/Synchronization/Preemption.h; IrqSpinLock.h; SpinLock.h; LibKernel/System/Interrupts/InterruptDispatcher.cpp

## Implementation steps
1. Introduce context classification for passive thread, syscall, maskable IRQ, synchronous fault and emergency/NMI. Maintain separate nesting and original interrupt state; classify before ordinary dispatch, not only around registered callbacks.
2. Preserve existing preemption accounting and ensure scheduling occurs only after top-level eligible IRQ completion/EOI. No ordinary lock or dynamic allocation in emergency paths.
3. Expose internal CanBlock, CanAllocate and CanSchedule checks; use them at dispatcher/lifecycle boundaries. Treat synchronous kernel faults as nonblocking unless a later explicitly safe recovery path allows it.
4. Ensure accounting updates use balanced scopes and fail closed on overflow/underflow. Keep BootstrapCpuState until P02 supplies per-CPU storage.
5. Document lock ordering and distinguish privilege, execution context and priority; do not pretend software priority numbers configure hardware priorities.

## Acceptance tests / definition of done
- [ ] Test nesting and preemption-disabled scheduling; invalid transitions fail closed.
- [ ] IRQ handlers cannot enter blocking service or unload path; passive worker can.
- [ ] Existing deferred preemption and register/extended-state KTests pass.

## Out of scope / safety boundary
Do not implement SMP or change assembly frame layout.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- OS Event Model Design/T02-execution-context-tracking-and-dispatch-rules.md
