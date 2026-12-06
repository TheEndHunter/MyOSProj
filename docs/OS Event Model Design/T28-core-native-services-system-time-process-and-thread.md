# T28 — Core native services: system, time, process and thread

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T12, T20  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
Core managers expose kernel-only APIs; current syscall entry disabled at baseline.

## Source anchors and likely edit scope
System/Processes/SyscallDispatcher.*, ProcessManager.*, ThreadManager.*, SecurityManager.*; System/Time/KernelClock.*

## Implementation steps
1. Add native service descriptors for SystemQueryVersion/Features/Architecture/ABI, TimeQueryMonotonic, ThreadExit, SchedulerYield/Sleep and ProcessExit/Query. Use fixed-width input/output structures and T05 copies; no pointer returns.
2. Implement ProcessCreate/Open/Wait and ThreadCreate/Open/Wait only after runnable lifecycle and handle access are available; initially return NotSupported for operations lacking provider semantics. Use trusted caller identity, resource scope and access checks.
3. Use monotonic time with explicit units, conversion overflow checks and no caller clock; distinguish wall time unsupported. For timed waits use existing scheduler APIs and permitted blocking context.
4. Map internal statuses deterministically to native status codes; validate every argument count, enum, flag and reserved field. Audit entry with capability expiry/revocation.
5. Register immutable core services from boot after T12 readiness; prevent external overwrite.

## Acceptance tests / definition of done
- [ ] CPL3 program queries version/time, yields, sleeps and exits; invalid pointers/status paths do not panic.
- [ ] Cross-process query/termination denied without grant; timed wait remains monotonic while IRQ masked.
- [ ] Unknown/reserved services return NotSupported; old diagnostics pass.

## Out of scope / safety boundary
Do not implement arbitrary process suspend/terminate/priority APIs without lifecycle and policy.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
