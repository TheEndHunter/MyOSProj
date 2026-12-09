# U04 — Secure native x64 syscall entry

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** U03, M04, U08

**Wave:** 11 | **Status:** Verification required / not assigned

**Architecture scope:** `paired_backend`; x64 syscall-entry backend only. U07 supplies the ARM64 entry backend; U05 is the shared service-registration gate and must validate both entry paths.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and boundaries

Enable a minimal native syscall path only after trusted CPL3 entry, full capture and validated dispatcher exist. This is the sole task allowed to activate syscall entry.

## Source anchors and owned changes

`LibKernel/System/Processes/SyscallDispatcher.*`, `Interrupts/InterruptStubsX64.asm`, `TrapFrameX64.h`, `MemoryManagement/GDT/`; new x64 syscall entry assembly.

New paths are proposals. Inspect existing project files and preserve conventions; do not change files owned by another active task except coordinated build/test registration.

## Implementation instructions (in order)

1. Choose SYSCALL plus validated IRETQ return initially (or a deliberately documented DPL3 gate if coordinator approves); preserve existing reserved 0x80 protection unless explicit design changes. Set up per-CPU trusted stack/current-thread state and architecture MSRs only in core. Never load a kernel stack from user-controlled data; capture user RSP before switching, account for RCX/R11 clobbers and establish safe GS handling.
2. Capture recoverable GPRs, flags, IP/SP and per-thread extended state before C++ calls; static assert assembly offsets, shadow space and alignment. Separate immutable original, working and return context; identify current process and ABI from scheduler-owned state, not registers claiming identity.
3. Call U08 decoder and U05 dispatcher. Allow blocking only at validated sleepable boundary with active syscall state owned by thread. Handle nested interrupts and cancellation without reusing an active frame. Core-only safe return checks canonical user addresses, selectors, flags and permitted clobbers.
4. Keep readiness flag false until all initialization succeeds, then expose only approved native operation(s). On failed initialization disable entry again and return explicit status. Debug diagnostics must never silently re-enable old scaffold.
5. Add opt-in user program invoking echo/invalid operation; test register and SIMD preservation, malicious return flags, nested interrupt and blocking wait.

## Acceptance criteria

- [ ] QEMU native CPL3 syscall enters on trusted stack, returns correctly and exposes no privileged transition.
- [ ] Invalid service, forged pointer/identity and malformed return state denied; no R2 user raw callback.
- [ ] Kernel thread preemption and XSAVE/FXSAVE regression suite pass on both CPU models.
- [ ] Entry remains disabled on all unsupported architectures and failed readiness checks.

## Stop condition / exclusions

Do not enable Linux/Windows or compatibility ABIs. If blocking cannot be made safe, keep that operation disabled and mark corresponding activation gate blocked.

## Consolidated requirements / baseline-specific correction
Baseline vector 0x80 reserved and DPL3 gate removed; InstallAbiHandler returns EntryDisabled. Do not enable until U08 decoder and real user transition validated. Use architecture-owned original and return contexts, safe IRET fallback and trusted caller identity; never trust user RSP as kernel stack.
These corrections take precedence over older overlapping steps above; do not expand scope into named sibling tasks.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Managed Runtime Interfaces/ALL-TASKS.md#U04
- Design Driver Interface/Tasks/T14-trusted-x64-syscall-entry-and-return.md
- OS Event Model Design/T12-native-x64-syscall-entry-and-trusted-abi-dispatch.md
