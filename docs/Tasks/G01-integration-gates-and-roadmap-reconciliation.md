# G01 — Integration gates and roadmap reconciliation

**Baseline:** `91232f6cdc160c54bfc637d217c10fdc7fe4d409` ([GitHub commit](https://github.com/TheEndHunter/MyOSProj/commit/91232f6cdc160c54bfc637d217c10fdc7fe4d409))

**Prerequisites:** B02, P05, U06, U07, U09, U10, U11, F10, D16, D17, D18, D15, O06, M09, B08, B09

**Wave:** 16 | **Status:** Verification required / not assigned

**Architecture scope:** `shared`; verify both regression capture systems and every applicable parity checkpoint. Per-architecture backend PASS is not sufficient to close a shared feature or integration gate.

Agent contract: [AGENT_CONTRACT.md](../AGENT_CONTRACT.md).

## Current implementation / gap
Phase 4 remains open. Existing KTest suite covers many foundations; latest build and runtime limitations must be preserved.

## Source anchors and likely edit scope
Kernel/Kernel.cpp; docs/KERNEL_EXECUTION_ROADMAP.md; docs/ARCHITECTURE_ROADMAP.md; build/test scripts

## Implementation steps
1. Run clean builds and serial matrix from B02 and B09; single-CPU x64 max/qemu64 plus x64 SMP 2/4, ARM64 supported configurations, and optional Win32 compile. Separate destructive fault/NMI/panic tests from normal suite.
2. Run integrated real user binary, syscall invalid context/pointers, exception delivery, timer preemption, IRQ/device completion, module load/unload/update/autoload, capability revoke and IPC provider death tests. Include contention and allocation failure injection.
3. Verify external NMI delivery independently of software INT 2: use QMP/HMP and trace actual hardware vector entry; if emulator cannot inject, report unverified rather than passing software test as NMI.
4. Audit new public ABI IDs, manifest schemas and architecture support table; ensure core-owned entry, no unauthorized callback registration, no load-on-fault, and no stale module code or page references.
5. Update both roadmaps with exact commit, toolchain, commands/log filenames and pass/fail/skipped status. Mark Phase 4 complete only if required x64/ARM64 execution and security/SMP gates genuinely met, or explicitly agree on revised gate; Phase 5 remains separate.

## Acceptance tests / definition of done
- [ ] No regressions across required matrix; blocked tests explicit.
- [ ] All accepted tasks have evidence, no silent placeholders, no known critical lifecycle/privilege violations.
- [ ] Roadmap links exact evidence and lists remaining optional tasks (compatibility, legacy x86, RISC-V, subsystem breadth).

## Out of scope / safety boundary
Do not claim entire OS complete; do not close tasks with only compilation when runtime is required.

## Execution and stop rules
- Check HEAD and prerequisite evidence first. If the code is already present, verify rather than rewrite. If prerequisites are absent, report the missing ID and stop.
- Follow the numbered steps; use existing APIs, add focused tests, preserve all unrelated code and existing diagnostics. Never weaken security, fabricate success or claim an untested architecture.
- Report exact changed paths, test commands/results, remaining limitations and base/final commit. No push without approval.

## Provenance (historical, not required agent reading)
- OS Event Model Design/T38-integration-gates-and-roadmap-reconciliation.md
- Design Driver Interface/Tasks/T35-integration-security-and-lifecycle-test-gate.md
