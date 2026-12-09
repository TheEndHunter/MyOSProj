# M08 — Migrate BSP RSP0 and IST stacks

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** M03

**Wave:** 4 | **Status:** Verification required / not assigned

**Architecture scope:** `paired_backend`; x64 BSP RSP0/IST stacks only. ARM64 BSP exception/entry stacks are owned by I05 and use the guarded-stack contract from M03; do not emulate x64 TSS/IST on ARM64.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Objective and source anchors
Kernel/Kernel.cpp; LibKernel/System/MemoryManagement/GDT; KernelStack owner from M03.

## Implementation steps (in order)
1. Check whether the Library 4E.4 changes exist locally. If so, verify them; do not reimplement.
2. Allocate and pin five separate 16 KiB guarded supervisor RW/NX stacks for BSP RSP0 and IST1–4 before altering the live TSS. Keep early static bootstrap stacks for rollback.
3. Disable maskable interrupts around the TSS update; validate every top address, restore prior interrupt state. On partial failure roll back or halt safely; do not continue with a partially installed TSS.
4. Keep references pinned for the BSP lifetime. Do not enable user-mode entry or migrate AP stacks here.

## Acceptance tests
- [ ] Five valid bounds and both guards per stack, references held; failure injection before publication leaves old TSS valid.
- [ ] Both x64 QEMU models pass full regression; no claim that ring transitions or actual emergency faults were exercised.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- ARCHITECTURE_ROADMAP.md §33–37 (Library; newer than remote, verify first)
- KERNEL_EXECUTION_ROADMAP.md
