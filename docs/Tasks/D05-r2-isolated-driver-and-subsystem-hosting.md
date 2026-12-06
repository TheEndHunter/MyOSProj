# D05 — R2 isolated driver and subsystem hosting

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** D03, D04, U06, C02, L05, D13

**Wave:** 15 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and boundaries

Deliver R2 lifecycle, interfaces, native logical syscall requests and later events over bounded authenticated IPC.

## Source anchors and owned changes

`LibKernel/System/IPC/` new `DriverTransport.*`, `Drivers/UserDriverHost.*`, `DriverInterfaceBroker.*`; U05 provider dispatch integration.

New paths are proposals. Inspect existing project files and preserve conventions; do not change files owned by another active task except coordinated build/test registration.

## Implementation instructions (in order)

1. Implement per-process endpoint and request table, monotonic request IDs, fixed-width D01 message validation, max payload, per-endpoint quota and backpressure. Authenticate sender via current process/principal; reject forged handle, endpoint, request ID or unexpected reply operation.
2. Copy request data using M04 or vetted shared pages with explicit ownership. Never pass raw user/kernel pointers or original trap frames. Validate reply schema and size, correlate outstanding request, handle duplicate/late responses.
3. Implement worker/host receive/send/complete operations through core syscalls, cancellation and timeout using existing timed waits and monotonic clock. Do not block while holding registry/security locks; reject recursive dependency cycles. Never wait on hard IRQ.
4. Map DSI lifecycle requests to transport; host returns structured status; manager owns state. Register R2 endpoint only after authenticated handshake. U05 native service adapter calls IPC, preserving original caller identity for authorization, and copies only validated output back.
5. On host exit close endpoint, cancel/wake all outstanding requests, remove services, release refs; hardware remains quarantined if active. Add fake and real user host tests.

## Acceptance criteria

- [ ] R2 host receives Initialize/Start/Query/Stop/Unload messages in order and cannot spoof state.
- [ ] Native syscall service called from authorized R3 test process returns validated reply; unauthorized scope denied.
- [ ] Queue exhaustion, timeout, process death, forged reply, duplicate reply and cancellation tested.
- [ ] No blocking hard IRQ or raw frame exposure; provider teardown safe.

## Stop condition / exclusions

Compatibility transport is pointer-free already but 32-bit execution is X03. Do not claim R2 available if U04 is blocked.

## Consolidated requirements / baseline-specific correction
R2 process host uses native image launch L05 and C02 authenticated IPC; lifecycle proxy uses bounded timeout/cancel and validates original principal. Never pass kernel function pointers or raw trap frames.
These corrections take precedence over older overlapping steps above; do not expand scope into named sibling tasks.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#D05
- Design Driver Interface/Tasks/T21-r2-authenticated-ipc-and-lifecycle-proxy.md
- OS Event Model Design/T22-r2-ipc-and-mediated-event-delivery.md
