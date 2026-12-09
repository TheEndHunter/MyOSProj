# U08 — Trusted syscall context and ABI decoder

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** U03, M04, I06

**Wave:** 10 | **Status:** Verification required / not assigned

**Architecture scope:** `shared`; validate the common trusted context/decoder contract against both x64 and ARM64 native register layouts with synthetic tests before hardware user entry is enabled. U07 consumes this contract and is not a prerequisite of U08.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Objective and boundaries

Implement testable architecture-independent syscall context handling while entry remains disabled.

## Source anchors and owned changes

`LibKernel/System/Processes/SyscallDispatcher.{h,cpp}`, `ProcessManager.h`, `docs/prompt_09.md`; own `SyscallContext.*`, `SyscallAbiDecoder.*`.

New paths are proposals. Inspect existing project files and preserve conventions; do not change files owned by another active task except coordinated build/test registration.

## Implementation instructions (in order)

1. Extend existing `SyscallAbi` personality using separate caller ISA/width field, not another conflicting enum. Define immutable original snapshot, sanitized working request and kernel-owned return state; trap frame private to core.
2. Define the native MyOS x64 register mapping (RAX number/result, RDI RSI RDX R10 R8 R9 args; document RCX/R11 hardware clobber) and the ARM64 mapping from its native entry frame. Keep these layouts separate from the shared fixed-width operation contract and status/result semantics.
3. Implement decoder on synthetic trusted snapshots for both native layouts and process identity supplied only by core. Unsupported Linux/Windows/compat keys fail closed; do not treat current WindowsArguments array as a finished ABI.
4. Validate op schema, pointer lengths, handle types and output constraints using M04. Return encoder allows only declared result registers and permitted ABI clobbers; reject modification to SP/IP/flags/control state.
5. Define bounded active syscall context lifetime across blocking; no stack pointer to provider. Keep `InstallAbiHandler` returning EntryDisabled until U04/U05 readiness.

## Acceptance criteria

- [ ] Synthetic native mapping correct; invalid architecture/personality and number collision rejected.
- [ ] Synthetic x64 and ARM64 register mappings preserve the same operation semantics and reject invalid contexts.
- [ ] Original snapshot unchanged through decode/return; forged return IP/flags rejected.
- [ ] Oversized, overflowing buffers and invalid handles fail without dereference.
- [ ] No DPL3 gate/MSR enabled by this task.

## Stop condition / exclusions

No Windows/Linux semantics; decoder is independent of entry implementation.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- Design Driver Interface/Tasks/T13-syscall-context-and-abi-decoder.md
