# P08 — IPI transport and core cross-CPU operations

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** P02, I02

**Wave:** 9 | **Status:** Verification required / not assigned

**Architecture scope:** `paired_backend`; x64 IPI transport only. P06 implements the ARM64 SGI/native transport against the common operation contract; P05 gates shared SMP parity.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Current implementation / gap
No interprocessor interrupt API. x64 APIC backend and local timer exist.

## Source anchors and likely edit scope
LibKernel/System/Interrupts/InterruptArchitecture.*; proposed IpiManager.*; System/Architecture/; Synchronization/Preemption.h

## Implementation steps
1. Reserve kernel IPI vectors centrally and implement xAPIC send with destination validation and bounded delivery timeout. Include self and broadcast only via safe explicit target sets.
2. Implement per-CPU pending bits for coalescible requests and preallocated request slots with sequence/ack for noncoalescible operations. Publish payload with release/acquire ordering before sending IPI.
3. Implement core Reschedule, WorkAvailable, Rendezvous, Stop/Panic and TlbInvalidate message transport; P04 owns actual TLB protocol. Stop/panic path must not wait on ordinary locks or allocate.
4. Receive only through permanent core handlers; acknowledge controller per I02. Request scheduling via existing pending flag and safe boundary, not direct context switch from arbitrary IPI.
5. Validate target online state; timeout marks operation failed and never treats missing acknowledgement as success. No R2 raw IPI service.

## Acceptance tests / definition of done
- [ ] Two/four CPUs ping/ack, coalesced requests, payload ordering, invalid/offline target and timeout tests.
- [ ] IPI vectors cannot be allocated to devices; EOI exactly once when appropriate.
- [ ] Stop test in isolated run; no deadlock if target has preemption disabled.

## Out of scope / safety boundary
No scheduler migration or page reclamation based solely on IPI send success.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- OS Event Model Design/T14-ipi-transport-and-core-cross-cpu-operations.md
