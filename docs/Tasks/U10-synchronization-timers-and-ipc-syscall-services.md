# U10 — Synchronization, timers and IPC syscall services

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** U05, C02, U09, O04

**Wave:** 15 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Current implementation / gap
KernelEvent manual reset and timed wait are implemented; no user-visible handles for synchronization.

## Source anchors and likely edit scope
System/Processes/ThreadManager.*; System/IPC/; System/Time/; proposed System/Synchronization/WaitObjects.*

## Implementation steps
1. Wrap manual-reset events in typed refcounted handles. Implement EventCreate/Signal/Reset/Wait and WaitSingle with access checks and deadlines. Define wait object lifetime and close cancellation; never free live waiters.
2. Implement mutex ownership, nonrecursive default, abandoned-owner result and semaphore bounded count with overflow rejection. WaitMultiple and WaitAddress/WakeAddress may be separate future work; do not emulate unsafe semantics.
3. Implement timer objects with monotonic deadlines, cancellation and one-shot/periodic policy, coalescing and bounded queue. Avoid callback from hard IRQ; signal deferred worker.
4. Expose ChannelCreate/Connect/Accept/Close and MessageSend/Receive/Reply/Cancel over D05, with bounded copied payloads, rights and quota. Add completion queue if asynchronous request provider exists.
5. Integrate syscall table with blocking context and safe teardown; test both kernel and CPL3 callers.

## Acceptance tests / definition of done
- [ ] Lost-wake, timeout versus signal, close while waiting, mutex owner death and semaphore overflow tests.
- [ ] IPC wrong handle, duplicate reply and cancellation tests; no leaked refs.
- [ ] Timer cancellation race and monotonic deadlines validated on supported CPU.

## Out of scope / safety boundary
No busy-wait implementation of blocking calls or unbounded wait queues.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- OS Event Model Design/T30-synchronization-timers-and-ipc-syscall-services.md
