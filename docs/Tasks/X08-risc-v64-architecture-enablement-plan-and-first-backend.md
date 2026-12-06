# X08 — RISC-V64 architecture enablement plan and first backend

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** X05, I02

**Wave:** 14 | **Status:** Verification required / not assigned

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md). Read only the applicable interface section in [ARCHITECTURE_CONTRACTS.md](../ARCHITECTURE_CONTRACTS.md) if required; no other task files unless a prerequisite contract is unclear.

## Current implementation / gap
RISC-V64 future target; local IRQ state unsupported. No validated runtime.

## Source anchors and likely edit scope
System/Architecture/; System/Interrupts/; project/toolchain/QemuRunner; proposed RISC-V64 files

## Implementation steps
1. Establish toolchain and firmware/SBI/QEMU virt boot contract in separate branch; record executable format and ABI, required compiler/runtime helpers and S-mode delegation assumptions.
2. Implement local interrupt save/restore (SIE only, preserve prior state), halt/wait and monotonic time with validated platform frequency; no success stub. Add actual stvec/scause/stval/sepc/sstatus trap entry and portable classification, save all required GPRs.
3. Select supported interrupt controller (PLIC or AIA based on platform) and SBI timer/IPI facilities; implement one validated backend before adding variants. Preserve firmware-owned traps.
4. Keep page tables, context switch, U-mode ECALL, SMP and dynamic module execution as gated follow-ons until first backend and boot validated; document Sv39/Sv48 and extension policy.
5. Use explicit architecture checks and avoid introducing RISC-V toolchain dependencies into normal MSVC builds.

## Acceptance tests / definition of done
- [ ] Build/boot serial evidence and controlled trap/timer/IRQ state tests, or clearly documented blocker.
- [ ] Other architectures build unchanged; unsupported operations fail explicitly.

## Out of scope / safety boundary
Future architecture work, not required for current x64/ARM64 milestone.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- OS Event Model Design/T36-risc-v64-architecture-enablement-plan-and-first-backend.md
