# T14 — IPI transport and core cross-CPU operations

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))  
**Prerequisites:** T06, T13  
**Scope:** one independently reviewable work package; dependencies must be merged or available first.

## Current implementation / gap
No interprocessor interrupt API. x64 APIC backend and local timer exist.

## Source anchors and likely edit scope
LibKernel/System/Interrupts/InterruptArchitecture.*; proposed IpiManager.*; System/Architecture/; Synchronization/Preemption.h

## Implementation steps
1. Reserve kernel IPI vectors centrally and implement xAPIC send with destination validation and bounded delivery timeout. Include self and broadcast only via safe explicit target sets.
2. Implement per-CPU pending bits for coalescible requests and preallocated request slots with sequence/ack for noncoalescible operations. Publish payload with release/acquire ordering before sending IPI.
3. Implement core Reschedule, WorkAvailable, Rendezvous, Stop/Panic and TlbInvalidate message transport; T15 owns actual TLB protocol. Stop/panic path must not wait on ordinary locks or allocate.
4. Receive only through permanent core handlers; acknowledge controller per T06. Request scheduling via existing pending flag and safe boundary, not direct context switch from arbitrary IPI.
5. Validate target online state; timeout marks operation failed and never treats missing acknowledgement as success. No R2 raw IPI service.

## Acceptance tests / definition of done
- [ ] Two/four CPUs ping/ack, coalesced requests, payload ordering, invalid/offline target and timeout tests.
- [ ] IPI vectors cannot be allocated to devices; EOI exactly once when appropriate.
- [ ] Stop test in isolated run; no deadlock if target has preemption disabled.

## Out of scope / safety boundary
No scheduler migration or page reclamation based solely on IPI send success.

## Agent execution rules
- Start from the stated baseline or a descendant containing every listed prerequisite. Read `00-START-HERE.md` and `02-CATALOGUE.md`; verify actual paths before editing. If another agent already implemented part, preserve it and test the remaining gap.
- Use existing freestanding C++/assembly, status conventions, allocator and security managers; no hosted runtime or unrelated refactors. New paths in this ticket are proposals, not existing files. Add new sources to the relevant `.vcxproj` and filters if present; architecture-condition assembly inputs.
- Keep changes limited to this ticket. If a prerequisite interface is missing, stop and report the blocker instead of inventing a competing implementation. An explicitly unsupported operation must fail closed. No fake success stubs.
- Extend the existing Debug KTest approach in `Kernel/Kernel.cpp` or a dedicated test unit wired into it. Do not weaken existing assertions; destructive tests opt-in. Follow T00 build/run procedure. Distinguish runtime, compile-only, skipped and blocked evidence.
- Never publish a module/IRQ/service before initialization is complete; never free a resource while a callback, CPU, device or IPC request can still reference it. Preserve existing security and W^X rules.
- Deliver a small commit or patch, list exact changed files and tests/commands/results, remaining limitations and any prerequisite/API mismatch. Do not claim done without acceptance evidence. Do not push/merge other agents' branches unless requested.
